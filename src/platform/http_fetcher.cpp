/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "http_fetcher.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#endif

namespace platform {
namespace {

constexpr const char* kUserAgent = "avalanche-forecast/0.1 (CardputerZero)";

#if defined(_WIN32)

std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

std::string describe_winhttp_error(DWORD code) {
    switch (code) {
        case ERROR_WINHTTP_NAME_NOT_RESOLVED:
        case ERROR_WINHTTP_CANNOT_CONNECT:
            return "No internet connection";
        case ERROR_WINHTTP_TIMEOUT:
            return "Download timed out";
        case ERROR_WINHTTP_SECURE_FAILURE:
            return "Secure connection failed";
        default:
            return "Download failed (WinHTTP " + std::to_string(code) + ")";
    }
}

struct Handle {
    HINTERNET handle{nullptr};
    explicit Handle(HINTERNET h) : handle(h) {}
    ~Handle() {
        if (handle) {
            WinHttpCloseHandle(handle);
        }
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    explicit operator bool() const { return handle != nullptr; }
};

HttpResult http_get_impl(const std::string& url, const std::atomic<bool>* cancel) {
    HttpResult result;
    const std::wstring wide_url = widen(url);

    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wide_url.c_str(), 0, 0, &parts)) {
        result.error = "Invalid URL";
        return result;
    }
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.lpszExtraInfo) {
        path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    }

    Handle session(WinHttpOpen(widen(kUserAgent).c_str(),
                               WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                               WINHTTP_NO_PROXY_NAME,
                               WINHTTP_NO_PROXY_BYPASS,
                               0));
    if (!session) {
        result.error = describe_winhttp_error(GetLastError());
        return result;
    }
    WinHttpSetTimeouts(session.handle, 10000, 10000, 15000, 20000);
    DWORD decompression = WINHTTP_DECOMPRESSION_FLAG_ALL;
    WinHttpSetOption(session.handle, WINHTTP_OPTION_DECOMPRESSION, &decompression, sizeof(decompression));

    Handle connection(WinHttpConnect(session.handle, host.c_str(), parts.nPort, 0));
    if (!connection) {
        result.error = describe_winhttp_error(GetLastError());
        return result;
    }

    const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    Handle request(WinHttpOpenRequest(connection.handle,
                                      L"GET",
                                      path.c_str(),
                                      nullptr,
                                      WINHTTP_NO_REFERER,
                                      WINHTTP_DEFAULT_ACCEPT_TYPES,
                                      flags));
    if (!request) {
        result.error = describe_winhttp_error(GetLastError());
        return result;
    }

    if (!WinHttpSendRequest(request.handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.handle, nullptr)) {
        result.error = describe_winhttp_error(GetLastError());
        return result;
    }

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    WinHttpQueryHeaders(request.handle,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX,
                        &status,
                        &status_size,
                        WINHTTP_NO_HEADER_INDEX);
    result.status = static_cast<long>(status);

    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.handle, &available)) {
            result.error = describe_winhttp_error(GetLastError());
            return result;
        }
        if (available == 0) {
            break;
        }
        if (cancel && cancel->load()) {
            result.error = "Cancelled";
            return result;
        }
        const std::size_t offset = result.body.size();
        result.body.resize(offset + available);
        DWORD read = 0;
        if (!WinHttpReadData(request.handle, result.body.data() + offset, available, &read)) {
            result.error = describe_winhttp_error(GetLastError());
            return result;
        }
        result.body.resize(offset + read);
    }

    result.ok = result.status == 200;
    if (!result.ok) {
        result.error = "Server error (HTTP " + std::to_string(result.status) + ")";
    }
    return result;
}

#else

std::size_t write_body(char* data, std::size_t size, std::size_t count, void* user_data) {
    auto* body = static_cast<std::string*>(user_data);
    body->append(data, size * count);
    return size * count;
}

std::string describe_curl_error(CURLcode code, const char* detail) {
    switch (code) {
        case CURLE_COULDNT_RESOLVE_HOST:
        case CURLE_COULDNT_CONNECT:
            return "No internet connection";
        case CURLE_OPERATION_TIMEDOUT:
            return "Download timed out";
        case CURLE_PEER_FAILED_VERIFICATION:
        case CURLE_SSL_CONNECT_ERROR:
            return "Secure connection failed";
        default:
            return detail && *detail ? detail : curl_easy_strerror(code);
    }
}

int progress(void* user_data, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const auto* cancel = static_cast<const std::atomic<bool>*>(user_data);
    return cancel && cancel->load() ? 1 : 0;
}

HttpResult http_get_impl(const std::string& url, const std::atomic<bool>* cancel) {
    static const CURLcode global_init = curl_global_init(CURL_GLOBAL_DEFAULT);

    HttpResult result;
    if (global_init != CURLE_OK) {
        result.error = "Network library failed to start";
        return result;
    }
    CURL* curl = curl_easy_init();
    if (!curl) {
        result.error = "Network library failed to start";
        return result;
    }

    char error_buffer[CURL_ERROR_SIZE] = {0};
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, kUserAgent);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error_buffer);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &result.body);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progress);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, const_cast<std::atomic<bool>*>(cancel));

    const CURLcode code = curl_easy_perform(curl);
    if (code == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &result.status);
        result.ok = result.status == 200;
        if (!result.ok) {
            result.error = "Server error (HTTP " + std::to_string(result.status) + ")";
        }
    }
    else {
        result.error = describe_curl_error(code, error_buffer);
    }
    curl_easy_cleanup(curl);
    return result;
}

#endif

} // namespace

HttpResult http_get(const std::string& url, const std::atomic<bool>* cancel) {
    return http_get_impl(url, cancel);
}

HttpFetcher::HttpFetcher() : worker_([this] { run(); }) {}

HttpFetcher::~HttpFetcher() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_requested_ = true;
    }
    cancel_ = true;
    wake_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

uint32_t HttpFetcher::request(std::vector<UrlChoices> parts) {
    uint32_t id = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        id = next_id_++;
        if (next_id_ == 0) {
            next_id_ = 1;
        }
        queued_parts_ = std::move(parts);
        queued_id_ = id;
    }
    wake_.notify_all();
    return id;
}

bool HttpFetcher::busy() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return in_flight_ || queued_id_ != 0;
}

bool HttpFetcher::take_result(FetchResult& result) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!has_pending_) {
        return false;
    }
    result = std::move(pending_);
    pending_ = FetchResult{};
    has_pending_ = false;
    return true;
}

void HttpFetcher::run() {
    for (;;) {
        std::vector<UrlChoices> parts;
        uint32_t id = 0;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return stop_requested_ || queued_id_ != 0; });
            if (stop_requested_) {
                return;
            }
            parts = std::move(queued_parts_);
            id = queued_id_;
            queued_id_ = 0;
            in_flight_ = true;
        }

        FetchResult result;
        result.ok = !parts.empty();
        result.error = parts.empty() ? "Nothing to download" : "";
        for (const auto& urls : parts) {
            HttpResult part;
            part.error = "Nothing to download";
            for (const auto& url : urls) {
                part = http_get(url, &cancel_);
                part.url = url;
                if (part.status != 404 || cancel_) {
                    break;
                }
            }
            if (!part.ok) {
                result.ok = false;
                result.error = part.error;
                result.bodies.clear();
                break;
            }
            result.bodies.push_back(std::move(part.body));
        }
        result.request_id = id;

        std::lock_guard<std::mutex> lock(mutex_);
        in_flight_ = false;
        pending_ = std::move(result);
        has_pending_ = true;
    }
}

bool read_text_file(const std::string& path, std::string& content) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    content = buffer.str();
    return true;
}

bool write_text_file(const std::string& path, const std::string& content, std::string& error) {
    const std::filesystem::path target(path);
    std::error_code fs_error;
    if (target.has_parent_path()) {
        std::filesystem::create_directories(target.parent_path(), fs_error);
        if (fs_error) {
            error = "could not create directory: " + fs_error.message();
            return false;
        }
    }
    const std::string temp = path + ".tmp";
    {
        std::ofstream output(temp, std::ios::binary | std::ios::trunc);
        if (!output) {
            error = "could not open " + temp;
            return false;
        }
        output << content;
        if (!output) {
            error = "write failed";
            return false;
        }
    }
    std::filesystem::rename(temp, target, fs_error);
    if (fs_error) {
        error = "could not replace file: " + fs_error.message();
        return false;
    }
    return true;
}

} // namespace platform
