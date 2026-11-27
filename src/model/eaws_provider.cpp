/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "eaws_provider.h"

#include "json_helpers.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

namespace model {
namespace {

using namespace json_helpers;

constexpr long kDay = 24 * 3600;
constexpr const char* kBaseUrl = "https://static.avalanche.report/eaws_bulletins/";

// Days since 1970-01-01 for a civil date (proleptic Gregorian), and back.
long days_from_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long>(doe) - 719468;
}

void civil_from_days(long z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y = static_cast<int>(yoe) + static_cast<int>(era * 400) + (m <= 2);
}

std::string date_text(long days) {
    int y = 0;
    unsigned m = 0;
    unsigned d = 0;
    civil_from_days(days, y, m, d);
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%04d-%02u-%02u", y, m, d);
    return buffer;
}

// "2026-11-28" -> days since 1970, or -1.
long parse_date(const std::string& text) {
    int y = 0;
    unsigned m = 0;
    unsigned d = 0;
    if (text.size() < 10 || std::sscanf(text.c_str(), "%4d-%2u-%2u", &y, &m, &d) != 3 || m < 1 || m > 12 || d < 1 ||
        d > 31) {
        return -1;
    }
    return days_from_civil(y, m, d);
}

const char* weekday_name(long days, bool short_name) {
    static const char* const kLong[] = {"Thursday", "Friday", "Saturday", "Sunday", "Monday", "Tuesday", "Wednesday"};
    static const char* const kShort[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};
    const long index = ((days % 7) + 7) % 7; // 1970-01-01 was a Thursday
    return short_name ? kShort[index] : kLong[index];
}

// Winter UTC offset of a country, for times sent without one (Norway, Scotland).
long country_offset_seconds(const std::string& country) {
    if (country == "GB" || country == "IE" || country == "PT" || country == "IS") {
        return 0;
    }
    if (country == "FI" || country == "RO" || country == "BG" || country == "GR") {
        return 2 * 3600;
    }
    return 3600;
}

Danger parse_danger(const std::string& value, std::string& display) {
    display.clear();
    if (value == "low") return Danger::Low;
    if (value == "moderate") return Danger::Moderate;
    if (value == "considerable") return Danger::Considerable;
    if (value == "high") return Danger::High;
    if (value == "very_high") {
        display = "Very high"; // the European name for level 5
        return Danger::Extreme;
    }
    if (value == "no_snow") {
        display = "No snow";
    }
    return Danger::NoRating;
}

std::string capitalize(std::string text) {
    for (auto& c : text) {
        if (c == '_') {
            c = ' ';
        }
    }
    if (!text.empty()) {
        text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    }
    return text;
}

// An elevation bound: metres, or "treeline".
struct Bound {
    bool set{false};
    bool treeline{false};
    int metres{0};

    // For ordering bands; the tree line counts as about 2000 m.
    int value() const {
        return treeline ? 2000 : metres;
    }
    std::string text() const {
        return treeline ? std::string("TL") : std::to_string(metres) + "m";
    }
    bool operator==(const Bound& other) const {
        return set == other.set && treeline == other.treeline && metres == other.metres;
    }
};

Bound parse_bound(const json* node) {
    Bound bound;
    if (!node) {
        return bound;
    }
    std::string text;
    if (node->is_string()) {
        text = node->get<std::string>();
    }
    else if (node->is_number()) {
        text = std::to_string(node->get<int>());
    }
    if (text.empty()) {
        return bound;
    }
    bound.set = true;
    if (text == "treeline") {
        bound.treeline = true;
    }
    else {
        bound.metres = std::atoi(text.c_str());
    }
    return bound;
}

struct Elevation {
    Bound lower;
    Bound upper;

    bool operator==(const Elevation& other) const {
        return lower == other.lower && upper == other.upper;
    }
    // Higher bands first.
    int sort_key() const {
        if (lower.set) {
            return lower.value() * 2 + 1;
        }
        if (upper.set) {
            return upper.value() * 2 - 1;
        }
        return 0;
    }
    // Row label on the Danger page.
    std::string band_label() const {
        if (lower.set && upper.set) {
            if (lower.treeline || upper.treeline) {
                return lower.text() + "-" + upper.text();
            }
            return std::to_string(lower.metres) + "-" + upper.text();
        }
        if (lower.set) {
            return "Above " + lower.text();
        }
        if (upper.set) {
            return "Below " + upper.text();
        }
        return "All";
    }
    // Field value on the Problems page.
    std::string field_text() const {
        return lower.set || upper.set ? band_label() : "All elevations";
    }
};

Elevation parse_elevation(const json& item) {
    Elevation elevation;
    elevation.lower = parse_bound(find(item, {"elevation", "lowerBound"}));
    elevation.upper = parse_bound(find(item, {"elevation", "upperBound"}));
    return elevation;
}

int aspect_index(const std::string& aspect) {
    static const char* const kNames[kAspectCount] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int i = 0; i < kAspectCount; ++i) {
        if (aspect == kNames[i]) {
            return i;
        }
    }
    return -1;
}

std::string problem_name(const std::string& type) {
    struct Entry {
        const char* key;
        const char* name;
    };
    static const Entry kEntries[] = {
        {"new_snow", "New Snow"},
        {"wind_slab", "Wind Slab"},
        {"persistent_weak_layers", "Persistent Weak Layers"},
        {"wet_snow", "Wet Snow"},
        {"gliding_snow", "Gliding Snow"},
        {"cornices", "Cornices"},
        {"no_distinct_avalanche_problem", "No Distinct Problem"},
        {"favourable_situation", "Favourable Situation"},
    };
    for (const auto& entry : kEntries) {
        if (type == entry.key) {
            return entry.name;
        }
    }
    return capitalize(type);
}

std::string size_text(const json* node) {
    static const char* const kNames[] = {"", "small", "medium", "large", "very large", "extremely large"};
    const int size = static_cast<int>(number_of(node));
    if (size < 1 || size > 5) {
        return {};
    }
    return std::to_string(size) + " (" + kNames[size] + ")";
}

std::string period_suffix(const std::string& period) {
    if (period == "earlier") {
        return " (AM)";
    }
    if (period == "later") {
        return " (PM)";
    }
    return {};
}

Problem parse_problem(const json& item) {
    Problem problem;
    const std::string period = string_at(item, {"validTimePeriod"});
    problem.type = problem_name(string_at(item, {"problemType"})) + period_suffix(period);
    problem.comment = html_to_text(string_at(item, {"comment"}));
    if (problem.comment.empty()) {
        problem.comment = html_to_text(string_at(item, {"customData", "CH", "coreZoneText"}));
    }

    uint8_t aspects = 0;
    for (const auto& aspect : array_at(item, {"aspects"})) {
        if (aspect.is_string()) {
            const int i = aspect_index(aspect.get<std::string>());
            if (i >= 0) {
                aspects |= static_cast<uint8_t>(1U << i);
            }
        }
    }
    std::string aspect_text;
    if (aspects == 0xFF) {
        aspect_text = "All aspects";
    }
    else {
        static const char* const kShort[kAspectCount] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        for (int i = 0; i < kAspectCount; ++i) {
            if (aspects & (1U << i)) {
                aspect_text += aspect_text.empty() ? "" : ", ";
                aspect_text += kShort[i];
            }
        }
    }

    // Rose rings from the problem's own elevation: above a bound is the inner ring, below it the
    // outer ring, between two bounds the middle ring.
    const Elevation elevation = parse_elevation(item);
    if (elevation.lower.set && elevation.upper.set) {
        problem.ring_masks = {0, aspects, 0};
    }
    else if (elevation.lower.set) {
        problem.ring_masks = {aspects, 0};
    }
    else if (elevation.upper.set) {
        problem.ring_masks = {0, aspects};
    }
    else {
        problem.ring_masks = {aspects};
    }

    problem.fields = {
        {"Elevation", elevation.field_text()},
        {"Aspects", aspect_text},
        {"Size", size_text(find(item, {"avalancheSize"}))},
        {"Frequency", capitalize(string_at(item, {"frequency"}))},
        {"Stability", capitalize(string_at(item, {"snowpackStability"}))},
    };
    return problem;
}

// html_to_text, plus the markdown-style "* " list items some services use (Meteo France).
std::string bulletin_text(const std::string& html) {
    std::string text = html_to_text(html);
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const bool line_start = i == 0 || text[i - 1] == '\n';
        if (line_start && text.compare(i, 2, "* ") == 0) {
            out += "\xE2\x80\xA2 ";
            ++i;
            continue;
        }
        out += text[i];
    }
    return out;
}

// "highlights" and "comment" of a text block, as plain text.
std::string text_block(const json& bulletin, const char* key) {
    const json* block = find(bulletin, {key});
    if (!block || !block->is_object()) {
        return {};
    }
    std::string text = bulletin_text(string_at(*block, {"highlights"}));
    const std::string comment = bulletin_text(string_at(*block, {"comment"}));
    if (!comment.empty()) {
        text += text.empty() ? "" : "\n\n";
        text += comment;
    }
    return text;
}

bool covers_region(const json& bulletin, const std::string& region) {
    for (const auto& item : array_at(bulletin, {"regions"})) {
        if (string_at(item, {"regionID"}) == region) {
            return true;
        }
    }
    return false;
}

} // namespace

const char* EawsProvider::id() const {
    return "eaws";
}

std::vector<std::vector<std::string>> EawsProvider::requests(const Location& location, std::time_t now) const {
    // Days are counted in Central European time; the bulletins' dates are local days.
    const long today = static_cast<long>((static_cast<long long>(now) + 3600) / kDay);
    const std::string language = location.language.empty() ? "en" : location.language;
    const auto file = [&location](long day, const std::string& suffix) {
        const std::string date = date_text(day);
        return std::string(kBaseUrl) + date + "/" + date + "-" + location.service + suffix + ".json";
    };
    // The chosen language first (tomorrow, then today), then the service's own language.
    return {{
        file(today + 1, "." + language),
        file(today, "." + language),
        file(today + 1, ""),
        file(today, ""),
        file(today - 1, "." + language),
        file(today - 1, ""),
    }};
}

std::string EawsProvider::combine(std::vector<std::string> bodies, const Location& location) const {
    if (bodies.empty()) {
        return {};
    }
    // Drop every bulletin that doesn't cover the region while parsing, so a large file never
    // sits in memory as a whole JSON tree.
    const std::string& region = location.region;
    json::parser_callback_t keep = [&region](int, json::parse_event_t event, json& parsed) {
        if (event == json::parse_event_t::object_end && parsed.is_object() && parsed.contains("regions") &&
            parsed.contains("dangerRatings")) {
            return covers_region(parsed, region);
        }
        return true;
    };
    json document = json::parse(bodies.front(), keep, false);
    bodies.front().clear();
    bodies.front().shrink_to_fit();
    if (document.is_discarded() || !document.is_object()) {
        return {};
    }
    json filtered = json::object();
    filtered["bulletins"] = json::array();
    for (auto& bulletin : document["bulletins"]) {
        if (bulletin.is_object() && covers_region(bulletin, region)) {
            filtered["bulletins"].push_back(std::move(bulletin));
            break;
        }
    }
    return filtered.dump();
}

bool EawsProvider::parse(const std::string& document,
                         const Location& location,
                         Forecast& out,
                         std::string& error) const {
    const json doc = json::parse(document, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        error = "Invalid forecast data";
        return false;
    }
    const json* bulletin_ptr = nullptr;
    for (const auto& bulletin : array_at(doc, {"bulletins"})) {
        if (covers_region(bulletin, location.region)) {
            bulletin_ptr = &bulletin;
            break;
        }
    }
    if (!bulletin_ptr) {
        error = "No bulletin for this region";
        return false;
    }
    const json& bulletin = *bulletin_ptr;
    const long offset = country_offset_seconds(location.country);

    Forecast result;
    result.language = string_at(bulletin, {"lang"});
    if (result.language.empty()) {
        result.language = location.language;
    }
    for (const auto& item : array_at(bulletin, {"regions"})) {
        if (string_at(item, {"regionID"}) == location.region) {
            result.title = string_at(item, {"name"});
        }
    }
    if (result.title.empty()) {
        result.title = location.name;
    }
    result.owner = string_at(bulletin, {"source", "provider", "name"});
    result.link = string_at(bulletin, {"source", "provider", "website"});
    result.source = "EAWS bulletin (avalanches.org)";
    result.issued = parse_iso8601(string_at(bulletin, {"publicationTime"}), offset);
    result.valid_until = parse_iso8601(string_at(bulletin, {"validTime", "endTime"}), offset);

    // The day the bulletin is for.
    long day = parse_date(string_at(bulletin, {"customData", "ALBINA", "mainDate"}));
    if (day < 0 && result.valid_until != 0) {
        day = static_cast<long>((static_cast<long long>(result.valid_until) - 1 + offset) / kDay);
    }

    // Rows: the distinct elevation bands of the ratings, highest first (at most three).
    const json& ratings = array_at(bulletin, {"dangerRatings"});
    std::vector<Elevation> bands;
    bool split_day = false;
    for (const auto& rating : ratings) {
        const Elevation elevation = parse_elevation(rating);
        if (std::find(bands.begin(), bands.end(), elevation) == bands.end()) {
            bands.push_back(elevation);
        }
        const std::string period = string_at(rating, {"validTimePeriod"});
        split_day = split_day || period == "earlier" || period == "later";
    }
    std::stable_sort(bands.begin(), bands.end(), [](const Elevation& a, const Elevation& b) {
        return a.sort_key() > b.sort_key();
    });
    if (bands.size() > 3) {
        bands.resize(3);
    }
    if (bands.empty()) {
        bands.push_back({});
    }
    for (const auto& band : bands) {
        result.band_labels.push_back(band.band_label());
    }

    // Columns: the whole day, or morning and afternoon when the danger changes during the day.
    const std::vector<std::string> periods =
        split_day ? std::vector<std::string>{"earlier", "later"} : std::vector<std::string>{"all_day"};
    for (const auto& period : periods) {
        ForecastDay column;
        if (day >= 0) {
            column.date = static_cast<std::time_t>(static_cast<long long>(day) * kDay + kDay / 2 - offset);
            column.label = weekday_name(day, split_day);
        }
        else {
            column.label = "Today";
        }
        if (split_day) {
            column.label += period == "earlier" ? " AM" : " PM";
        }
        for (const auto& band : bands) {
            Rating cell;
            // A rating for this period wins over an all-day one.
            for (int pass = 0; pass < 2; ++pass) {
                for (const auto& rating : ratings) {
                    const std::string rating_period = string_at(rating, {"validTimePeriod"});
                    const bool matches = pass == 0 ? rating_period == period
                                                   : (rating_period.empty() || rating_period == "all_day");
                    if (matches && parse_elevation(rating) == band) {
                        cell.danger = parse_danger(string_at(rating, {"mainValue"}), cell.display);
                        pass = 2;
                        break;
                    }
                }
            }
            column.ratings.push_back(cell);
        }
        result.days.push_back(std::move(column));
    }

    for (const auto& item : array_at(bulletin, {"avalancheProblems"})) {
        result.problems.push_back(parse_problem(item));
    }

    const auto add = [&result](const char* title, std::string text) {
        if (!text.empty()) {
            result.sections.push_back({title, std::move(text)});
        }
    };
    add("Avalanche activity", text_block(bulletin, "avalancheActivity"));
    add("Snowpack", text_block(bulletin, "snowpackStructure"));
    add("Travel advice", text_block(bulletin, "travelAdvisory"));
    add("Weather", text_block(bulletin, "weatherForecast"));
    add("Weather review", text_block(bulletin, "weatherReview"));

    std::string tendency;
    for (const auto& item : array_at(bulletin, {"tendency"})) {
        std::string text = bulletin_text(string_at(item, {"highlights"}));
        const std::string comment = bulletin_text(string_at(item, {"comment"}));
        if (!comment.empty()) {
            text += text.empty() ? "" : "\n\n";
            text += comment;
        }
        const std::string type = string_at(item, {"tendencyType"});
        if (!type.empty()) {
            text = capitalize(type) + (text.empty() ? "" : "\n\n" + text);
        }
        if (!text.empty()) {
            tendency += tendency.empty() ? "" : "\n\n";
            tendency += text;
        }
    }
    add("Tendency", tendency);

    result.valid = true;
    out = std::move(result);
    return true;
}

} // namespace model
