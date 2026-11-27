/*
 * SPDX-License-Identifier: MIT
 */

#include "forecast.h"

#include <nlohmann/json.hpp>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace model {
namespace {

using nlohmann::json;

// Follows a chain of object keys; nullptr when any step is missing or not an object.
const json* find(const json& root, std::initializer_list<const char*> path) {
    const json* node = &root;
    for (const char* key : path) {
        if (!node->is_object()) {
            return nullptr;
        }
        const auto it = node->find(key);
        if (it == node->end()) {
            return nullptr;
        }
        node = &*it;
    }
    return node;
}

std::string string_at(const json& root, std::initializer_list<const char*> path) {
    const json* node = find(root, path);
    return node && node->is_string() ? node->get<std::string>() : std::string{};
}

const json& array_at(const json& root, std::initializer_list<const char*> path) {
    static const json kEmpty = json::array();
    const json* node = find(root, path);
    return node && node->is_array() ? *node : kEmpty;
}

// The API sends sizes as strings like "1.0".
double number_of(const json* node) {
    if (!node) {
        return 0;
    }
    if (node->is_number()) {
        return node->get<double>();
    }
    if (node->is_string()) {
        return std::atof(node->get_ref<const std::string&>().c_str());
    }
    return 0;
}

Danger parse_danger(const std::string& value) {
    if (value == "low") return Danger::Low;
    if (value == "moderate") return Danger::Moderate;
    if (value == "considerable") return Danger::Considerable;
    if (value == "high") return Danger::High;
    if (value == "extreme") return Danger::Extreme;
    return Danger::NoRating; // "norating", "earlyseason", "spring", ...
}

void parse_likelihood(const std::string& value, Problem& problem) {
    struct Entry {
        const char* key;
        const char* text;
        float lo;
        float hi;
    };
    static const Entry kEntries[] = {
        {"unlikely", "Unlikely", 1, 1},
        {"possible_unlikely", "Unlikely to possible", 1, 2},
        {"possible", "Possible", 2, 2},
        {"likely_possible", "Possible to likely", 2, 3},
        {"likely", "Likely", 3, 3},
        {"very_likely_likely", "Likely to very likely", 3, 4},
        {"very_likely", "Very likely", 4, 4},
        {"almost_certain_very_likely", "Very likely to almost certain", 4, 5},
        {"almost_certain", "Almost certain", 5, 5},
    };
    for (const auto& entry : kEntries) {
        if (value == entry.key) {
            problem.likelihood = entry.text;
            problem.likelihood_min = entry.lo;
            problem.likelihood_max = entry.hi;
            return;
        }
    }
    std::string text = value;
    for (auto& c : text) {
        if (c == '_') {
            c = ' ';
        }
    }
    if (!text.empty()) {
        text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    }
    problem.likelihood = text;
}

int aspect_index(const std::string& aspect) {
    static const char* const kNames[kAspectCount] = {"n", "ne", "e", "se", "s", "sw", "w", "nw"};
    for (int i = 0; i < kAspectCount; ++i) {
        if (aspect == kNames[i]) {
            return i;
        }
    }
    return -1;
}

int band_index(const std::string& band) {
    if (band == "alp") return kAlpine;
    if (band == "tln") return kTreeline;
    if (band == "btl") return kBelowTreeline;
    return -1;
}

std::string format_size(double min, double max) {
    if (min <= 0 && max <= 0) {
        return {};
    }
    char buffer[32];
    if (min == max || min <= 0) {
        std::snprintf(buffer, sizeof buffer, "%g", max);
    }
    else {
        std::snprintf(buffer, sizeof buffer, "%g - %g", min, max);
    }
    return buffer;
}

// Days since 1970-01-01 for a civil date (Howard Hinnant's algorithm).
int64_t days_from_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

// "2026-11-25T23:00:00.000Z" -> UTC epoch seconds, or 0.
std::time_t parse_iso_utc(const std::string& text) {
    int y = 0;
    int mo = 0;
    int d = 0;
    int h = 0;
    int mi = 0;
    int s = 0;
    if (std::sscanf(text.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &s) < 3) {
        return 0;
    }
    return static_cast<std::time_t>(days_from_civil(y, static_cast<unsigned>(mo), static_cast<unsigned>(d)) * 86400 +
                                    h * 3600 + mi * 60 + s);
}

bool local_tm(std::time_t t, std::tm& out) {
#if defined(_WIN32)
    return localtime_s(&out, &t) == 0;
#else
    return localtime_r(&t, &out) != nullptr;
#endif
}

// Maps a few common Unicode characters to ASCII, since the fallback fonts only cover ASCII plus
// the degree sign and bullet.
void append_utf8(std::string& out, const char*& p) {
    const auto* u = reinterpret_cast<const unsigned char*>(p);
    if (u[0] == 0xE2 && u[1] == 0x80) {
        switch (u[2]) {
            case 0x98:
            case 0x99:
                out += '\'';
                p += 3;
                return;
            case 0x9C:
            case 0x9D:
                out += '"';
                p += 3;
                return;
            case 0x93:
            case 0x94:
                out += '-';
                p += 3;
                return;
            case 0xA6:
                out += "...";
                p += 3;
                return;
            case 0xA2:
                out += "\xE2\x80\xA2";
                p += 3;
                return;
            default:
                break;
        }
    }
    if (u[0] == 0xC2 && u[1] == 0xA0) {
        out += ' ';
        p += 2;
        return;
    }
    if (u[0] == 0xC2 && u[1] == 0xB0) {
        out += "\xC2\xB0";
        p += 2;
        return;
    }
    if (u[0] == 0xC3 && u[1] >= 0x80 && u[1] <= 0xBF) {
        static const char kMap[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
        out += kMap[u[1] - 0x80];
        p += 2;
        return;
    }
    // Anything else multi-byte: skip the whole sequence rather than emit a broken glyph.
    if (u[0] >= 0xC0) {
        int length = u[0] >= 0xF0 ? 4 : u[0] >= 0xE0 ? 3 : 2;
        while (length-- > 0 && *p) {
            ++p;
        }
        return;
    }
    ++p;
}

void append_entity(std::string& out, const char*& p) {
    struct Entity {
        const char* name;
        const char* text;
    };
    static const Entity kEntities[] = {
        {"&amp;", "&"},     {"&lt;", "<"},       {"&gt;", ">"},      {"&quot;", "\""},
        {"&#39;", "'"},     {"&apos;", "'"},     {"&nbsp;", " "},    {"&deg;", "\xC2\xB0"},
        {"&ndash;", "-"},   {"&mdash;", "-"},    {"&rsquo;", "'"},   {"&lsquo;", "'"},
        {"&ldquo;", "\""},  {"&rdquo;", "\""},   {"&hellip;", "..."},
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

bool parse_forecast(const std::string& text, Forecast& out, std::string& error) {
    json doc = json::parse(text, nullptr, false);
    if (doc.is_discarded()) {
        error = "Invalid forecast data";
        return false;
    }
    // Points outside every region still get a "report", just with empty fields and no ratings.
    const json* report = find(doc, {"report"});
    const json* ratings = report ? find(*report, {"dangerRatings"}) : nullptr;
    if (!report || !report->is_object() || !ratings || !ratings->is_array() || ratings->empty()) {
        error = "No forecast for this location";
        return false;
    }

    Forecast result;
    result.title = string_at(*report, {"title"});
    result.owner = string_at(doc, {"owner", "display"});
    result.issued = parse_iso_utc(string_at(*report, {"dateIssued"}));
    result.valid_until = parse_iso_utc(string_at(*report, {"validUntil"}));
    result.highlights = html_to_text(string_at(*report, {"highlights"}));

    for (const auto& advice : array_at(*report, {"terrainAndTravelAdvice"})) {
        if (advice.is_string()) {
            result.travel_advice.push_back(html_to_text(advice.get<std::string>()));
        }
    }

    result.confidence = string_at(*report, {"confidence", "rating", "display"});
    for (const auto& statement : array_at(*report, {"confidence", "statements"})) {
        if (statement.is_string()) {
            if (!result.confidence.empty()) {
                result.confidence += "\n";
            }
            result.confidence += "\xE2\x80\xA2 " + html_to_text(statement.get<std::string>());
        }
    }

    for (const auto& summary : array_at(*report, {"summaries"})) {
        const std::string type = string_at(summary, {"type", "value"});
        std::string content = html_to_text(string_at(summary, {"content"}));
        if (type == "avalanche-summary") {
            result.avalanche_summary = std::move(content);
        }
        else if (type == "snowpack-summary") {
            result.snowpack_summary = std::move(content);
        }
        else if (type == "weather-summary") {
            result.weather_summary = std::move(content);
        }
    }

    std::size_t day = 0;
    static const char* const kBandKeys[kBandCount] = {"alp", "tln", "btl"};
    for (const auto& rating : array_at(*report, {"dangerRatings"})) {
        if (day >= kForecastDays) {
            break;
        }
        auto& target = result.days[day++];
        target.label = string_at(rating, {"date", "display"});
        target.date = parse_iso_utc(string_at(rating, {"date", "value"}));
        for (int band = 0; band < kBandCount; ++band) {
            auto& band_rating = target.bands[band];
            band_rating.danger = parse_danger(string_at(rating, {"ratings", kBandKeys[band], "rating", "value"}));
            band_rating.display = string_at(rating, {"ratings", kBandKeys[band], "rating", "display"});
        }
    }

    for (const auto& item : array_at(*report, {"problems"})) {
        Problem problem;
        problem.type = string_at(item, {"type", "display"});
        problem.comment = html_to_text(string_at(item, {"comment"}));

        const json empty = json::object();
        const json* data_ptr = find(item, {"data"});
        const json& data = data_ptr && data_ptr->is_object() ? *data_ptr : empty;

        for (const auto& elevation : array_at(data, {"elevations"})) {
            if (!problem.elevations.empty()) {
                problem.elevations += ", ";
            }
            problem.elevations += string_at(elevation, {"display"});
        }

        const json& aspects = array_at(data, {"aspects"});
        if (aspects.size() >= kAspectCount) {
            problem.aspects = "All aspects";
        }
        else {
            for (const auto& aspect : aspects) {
                std::string value = string_at(aspect, {"value"});
                for (auto& c : value) {
                    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                }
                if (!problem.aspects.empty()) {
                    problem.aspects += ", ";
                }
                problem.aspects += value;
            }
        }

        parse_likelihood(string_at(data, {"likelihood", "value"}), problem);
        const double size_min = number_of(find(data, {"expectedSize", "min"}));
        const double size_max = number_of(find(data, {"expectedSize", "max"}));
        problem.size = format_size(size_min, size_max);
        problem.size_min = static_cast<float>(size_min > 0 ? size_min : size_max);
        problem.size_max = static_cast<float>(size_max);

        // Affected aspect/elevation cells, e.g. "nw_alp". Fall back to every combination of the
        // listed aspects and elevations when they are absent.
        for (const auto& cell : array_at(data, {"aspectElevations"})) {
            if (!cell.is_string()) {
                continue;
            }
            const std::string value = cell.get<std::string>();
            const auto separator = value.find('_');
            if (separator == std::string::npos) {
                continue;
            }
            const int a = aspect_index(value.substr(0, separator));
            const int b = band_index(value.substr(separator + 1));
            if (a >= 0 && b >= 0) {
                problem.aspect_mask[b] |= static_cast<uint8_t>(1U << a);
            }
        }
        if (!problem.aspect_mask[0] && !problem.aspect_mask[1] && !problem.aspect_mask[2]) {
            uint8_t aspect_bits = 0;
            for (const auto& aspect : aspects) {
                const int i = aspect_index(string_at(aspect, {"value"}));
                if (i >= 0) {
                    aspect_bits |= static_cast<uint8_t>(1U << i);
                }
            }
            for (const auto& elevation : array_at(data, {"elevations"})) {
                const int b = band_index(string_at(elevation, {"value"}));
                if (b >= 0) {
                    problem.aspect_mask[b] = aspect_bits;
                }
            }
        }
        result.problems.push_back(std::move(problem));
    }

    result.valid = true;
    out = std::move(result);
    return true;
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
