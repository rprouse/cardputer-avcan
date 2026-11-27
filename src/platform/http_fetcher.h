/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace platform {

struct HttpResult {
    uint32_t request_id{0};
    bool ok{false};
    long status{0};
    // The URL that produced this result (the last one tried).
    std::string url;
    std::string body;
    std::string error;
};

// The answers to one HttpFetcher request.
struct FetchResult {
    uint32_t request_id{0};
    // True when every part succeeded.
    bool ok{false};
    // One body per part, in request order (when ok).
    std::vector<std::string> bodies;
    // Why the first failing part failed.
    std::string error;
};

// Alternative URLs for one part of a request, tried in order.
using UrlChoices = std::vector<std::string>;

// Blocking HTTPS GET. Windows uses WinHTTP; Linux and macOS use libcurl. Setting `cancel` aborts
// the transfer early (promptly with libcurl, between reads with WinHTTP).
HttpResult http_get(const std::string& url, const std::atomic<bool>* cancel = nullptr);

// Runs HTTP GETs on a worker thread so the LVGL loop never blocks. Only the newest request is
// kept: asking again while one is queued replaces it. A request has one or more parts, fetched in
// order; each part is a list of URLs tried in order: a 404 moves on to the next one, any other
// answer (or a network error) ends that part. The first failing part ends the request.
class HttpFetcher {
public:
    HttpFetcher();
    ~HttpFetcher();

    HttpFetcher(const HttpFetcher&) = delete;
    HttpFetcher& operator=(const HttpFetcher&) = delete;

    // Queues a request and returns its id (never 0).
    uint32_t request(std::vector<UrlChoices> parts);
    bool busy() const;
    // Moves the newest unread result into `result`. Returns false when nothing new arrived.
    bool take_result(FetchResult& result);

private:
    void run();

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::vector<UrlChoices> queued_parts_;
    uint32_t queued_id_{0};
    uint32_t next_id_{1};
    bool in_flight_{false};
    FetchResult pending_;
    bool has_pending_{false};
    bool stop_requested_{false};
    std::atomic<bool> cancel_{false};
    // Declared last so it starts only after the members above are constructed.
    std::thread worker_;
};

// Small file helpers for the forecast cache.
bool read_text_file(const std::string& path, std::string& content);
// Writes to <path>.tmp and renames it over the old file, so a crash keeps the previous copy.
bool write_text_file(const std::string& path, const std::string& content, std::string& error);

} // namespace platform
