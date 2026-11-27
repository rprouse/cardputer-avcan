/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "forecast.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace model {
namespace {

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
int64_t days_from_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

bool local_tm(std::time_t t, std::tm& out) {
#if defined(_WIN32)
    return localtime_s(&out, &t) == 0;
#else
    return localtime_r(&t, &out) != nullptr;
#endif
}

// Copies one UTF-8 character. A no-break space becomes a plain space so text can wrap there;
// broken sequences are dropped rather than shown as a garbage glyph.
void append_utf8(std::string& out, const char*& p) {
    const auto* u = reinterpret_cast<const unsigned char*>(p);
    if (u[0] == 0xC2 && u[1] == 0xA0) {
        out += ' ';
        p += 2;
        return;
    }
    const int length = u[0] >= 0xF0 ? 4 : u[0] >= 0xE0 ? 3 : u[0] >= 0xC0 ? 2 : 1;
    bool valid = length > 1;
    for (int i = 1; valid && i < length; ++i) {
        valid = (u[i] & 0xC0) == 0x80;
    }
    if (valid) {
        out.append(p, static_cast<std::size_t>(length));
        p += length;
    }
    else {
        ++p;
    }
}

void append_entity(std::string& out, const char*& p) {
    struct Entity {
        const char* name;
        const char* text;
    };
    static const Entity kEntities[] = {
        {"&amp;", "&"},
        {"&lt;", "<"},
        {"&gt;", ">"},
        {"&quot;", "\""},
        {"&#39;", "'"},
        {"&apos;", "'"},
        {"&nbsp;", " "},
        {"&deg;", "\xC2\xB0"},
        {"&ndash;", "\xE2\x80\x93"},
        {"&mdash;", "\xE2\x80\x94"},
        {"&rsquo;", "\xE2\x80\x99"},
        {"&lsquo;", "\xE2\x80\x98"},
        {"&ldquo;", "\xE2\x80\x9C"},
        {"&rdquo;", "\xE2\x80\x9D"},
        {"&hellip;", "\xE2\x80\xA6"},
    };
    for (const auto& entity : kEntities) {
        const std::size_t length = std::strlen(entity.name);
        if (std::strncmp(p, entity.name, length) == 0) {
            out += entity.text;
            p += length;
            return;
        }
    }
    out += *p++;
}

std::string lowercase(std::string text) {
    for (auto& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

bool starts_with(const std::string& text, const char* prefix) {
    return text.rfind(prefix, 0) == 0;
}

} // namespace

std::string html_to_text(const std::string& html) {
    std::string out;
    out.reserve(html.size());
    const char* p = html.c_str();
    while (*p) {
        if (*p == '<') {
            const char* end = std::strchr(p, '>');
            if (!end) {
                break;
            }
            std::string tag = lowercase(std::string(p + 1, end));
            while (!tag.empty() && std::isspace(static_cast<unsigned char>(tag.back()))) {
                tag.pop_back();
            }
            if (tag == "/p" || tag == "/ul" || tag == "/ol" || starts_with(tag, "/h")) {
                out += "\n\n";
            }
            else if (starts_with(tag, "br")) {
                out += "\n";
            }
            else if (tag == "li" || starts_with(tag, "li ")) {
                out += "\n\xE2\x80\xA2 ";
            }
            p = end + 1;
        }
        else if (*p == '&') {
            append_entity(out, p);
        }
        else if (*p == '\r' || *p == '\t') {
            out += ' ';
            ++p;
        }
        else if (static_cast<unsigned char>(*p) >= 0x80) {
            append_utf8(out, p);
        }
        else {
            out += *p++;
        }
    }

    // Tidy whitespace: drop spaces around newlines, collapse runs, at most one blank line.
    std::string clean;
    clean.reserve(out.size());
    int newlines = 0;
    bool pending_space = false;
    for (const char c : out) {
        if (c == '\n') {
            pending_space = false;
            if (!clean.empty() && newlines < 2) {
                clean += '\n';
            }
            ++newlines;
        }
        else if (c == ' ') {
            pending_space = !clean.empty() && newlines == 0;
        }
        else {
            if (pending_space) {
                clean += ' ';
            }
            pending_space = false;
            newlines = 0;
            clean += c;
        }
    }
    while (!clean.empty() && (clean.back() == '\n' || clean.back() == ' ')) {
        clean.pop_back();
    }
    return clean;
}

std::time_t parse_iso8601(const std::string& text, long default_offset_seconds) {
    int y = 0;
    int mo = 0;
    int d = 0;
    int h = 0;
    int mi = 0;
    int s = 0;
    if (std::sscanf(text.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) < 3) {
        return 0;
    }
    long offset = default_offset_seconds;
    // The zone designator follows the time: "Z", "+hh:mm", "-hh:mm" or "+hhmm".
    const auto t = text.find('T');
    if (t != std::string::npos) {
        const auto zone = text.find_first_of("Z+-", t);
        if (zone != std::string::npos) {
            if (text[zone] == 'Z') {
                offset = 0;
            }
            else {
                int oh = 0;
                int om = 0;
                if (std::sscanf(text.c_str() + zone + 1, "%2d:%2d", &oh, &om) >= 1 ||
                    std::sscanf(text.c_str() + zone + 1, "%2d%2d", &oh, &om) >= 1) {
                    offset = (oh * 3600L + om * 60L) * (text[zone] == '-' ? -1 : 1);
                }
            }
        }
    }
    const int64_t local = days_from_civil(y, static_cast<unsigned>(mo), static_cast<unsigned>(d)) * 86400 +
                          h * 3600 + mi * 60 + s;
    return static_cast<std::time_t>(local - offset);
}

const char* danger_name(Danger danger) {
    switch (danger) {
        case Danger::Low:
            return "Low";
        case Danger::Moderate:
            return "Moderate";
        case Danger::Considerable:
            return "Considerable";
        case Danger::High:
            return "High";
        case Danger::Extreme:
            return "Extreme";
        case Danger::NoRating:
        default:
            return "";
    }
}

uint32_t danger_color(Danger danger) {
    switch (danger) {
        case Danger::Low:
            return 0x50B848;
        case Danger::Moderate:
            return 0xFFF200;
        case Danger::Considerable:
            return 0xF7941E;
        case Danger::High:
            return 0xED1C24;
        case Danger::Extreme:
            return 0x231F20;
        case Danger::NoRating:
        default:
            return 0x9E9E9E;
    }
}

uint32_t danger_text_color(Danger danger) {
    return (danger == Danger::High || danger == Danger::Extreme) ? 0xFFFFFF : 0x000000;
}

std::string format_local_time(std::time_t t, const char* format) {
    if (t == 0) {
        return {};
    }
    std::tm tm{};
    if (!local_tm(t, tm)) {
        return {};
    }
    char buffer[64];
    const std::size_t length = std::strftime(buffer, sizeof buffer, format, &tm);
    return std::string(buffer, length);
}

long local_day_number(std::time_t t) {
    std::tm tm{};
    if (!local_tm(t, tm)) {
        return 0;
    }
    return static_cast<long>(days_from_civil(tm.tm_year + 1900,
                                             static_cast<unsigned>(tm.tm_mon + 1),
                                             static_cast<unsigned>(tm.tm_mday)));
}

Freshness forecast_freshness(const Forecast& forecast, std::time_t now) {
    // Before 2020 means the clock was never set (no network time yet).
    constexpr std::time_t kClockSane = 1577836800;
    if (now < kClockSane || forecast.valid_until == 0) {
        return Freshness::Unknown;
    }
    if (now < forecast.valid_until + 2 * 3600) {
        return Freshness::Fresh;
    }
    if (now < forecast.valid_until + 24 * 3600) {
        return Freshness::Overdue;
    }
    return Freshness::Expired;
}

} // namespace model
