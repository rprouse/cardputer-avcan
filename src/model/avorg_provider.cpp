/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "avorg_provider.h"

#include "json_helpers.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

namespace model {
namespace {

using namespace json_helpers;

constexpr int kBands = 3;
constexpr const char* kBandKeys[kBands] = {"upper", "middle", "lower"};
constexpr const char* kBandNames[kBands] = {"Upper", "Middle", "Lower"};
constexpr long kDay = 24 * 3600;

// Danger levels are 1..5; 0, -1 or null mean no rating.
Danger danger_from_level(const json* node) {
    const int level = static_cast<int>(number_of(node));
    return level >= 1 && level <= 5 ? static_cast<Danger>(level) : Danger::NoRating;
}

// Standard-time UTC offset of a zone's time zone. Only used to name the forecast's days, so
// daylight saving time doesn't matter.
long zone_offset_seconds(const std::string& timezone) {
    struct Entry {
        const char* name;
        int hours;
    };
    static const Entry kEntries[] = {
        {"America/New_York", -5},    {"America/Chicago", -6}, {"America/Denver", -7},
        {"America/Boise", -7},       {"America/Phoenix", -7}, {"America/Los_Angeles", -8},
        {"America/Anchorage", -9},   {"America/Juneau", -9},  {"America/Sitka", -9},
        {"America/Nome", -9},        {"Pacific/Honolulu", -10},
    };
    for (const auto& entry : kEntries) {
        if (timezone == entry.name) {
            return entry.hours * 3600L;
        }
    }
    return -7 * 3600L;
}

// Noon (as a UTC instant) of the zone's calendar day containing `t`.
std::time_t zone_noon(std::time_t t, long offset) {
    const long long local = static_cast<long long>(t) + offset;
    const long long day_start = (local >= 0 ? local / kDay : (local - kDay + 1) / kDay) * kDay;
    return static_cast<std::time_t>(day_start + kDay / 2 - offset);
}

std::string weekday_name(std::time_t noon, long offset) {
    static const char* const kNames[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    const long long local_days = (static_cast<long long>(noon) + offset) / kDay;
    // 1970-01-01 was a Thursday.
    return kNames[((local_days % 7) + 7 + 4) % 7];
}

// The day a forecast is for: the middle of its validity, or (for long-lived products) half a
// day after it was published, since many centers publish the evening before.
std::time_t forecast_day(std::time_t start, std::time_t end, long offset) {
    if (start == 0) {
        return 0;
    }
    const std::time_t middle = end > start && end - start <= 2 * kDay ? start + (end - start) / 2 : start + kDay / 2;
    return zone_noon(middle, offset);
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

int aspect_index(const std::string& aspect) {
    static const char* const kNames[kAspectCount] = {
        "north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
    for (int i = 0; i < kAspectCount; ++i) {
        if (aspect == kNames[i]) {
            return i;
        }
    }
    return -1;
}

int band_index(const std::string& band) {
    for (int i = 0; i < kBands; ++i) {
        if (band == kBandKeys[i]) {
            return i;
        }
    }
    return -1;
}

std::string format_size(const json& sizes) {
    double low = 0;
    double high = 0;
    if (sizes.is_array() && !sizes.empty()) {
        low = number_of(&sizes.front());
        high = number_of(&sizes.back());
    }
    if (low <= 0 && high <= 0) {
        return {};
    }
    char buffer[32];
    if (low == high || low <= 0) {
        std::snprintf(buffer, sizeof buffer, "%g", high > 0 ? high : low);
    }
    else {
        std::snprintf(buffer, sizeof buffer, "%g - %g", low, high);
    }
    return buffer;
}

Problem parse_problem(const json& item) {
    Problem problem;
    problem.type = string_at(item, {"name"});
    problem.comment = html_to_text(string_at(item, {"discussion"}));
    if (problem.comment.empty()) {
        problem.comment = string_at(item, {"problem_description"});
    }
    problem.ring_masks.assign(kBands, 0);

    // Locations are "<aspect> <band>", e.g. "northwest upper".
    for (const auto& cell : array_at(item, {"location"})) {
        if (!cell.is_string()) {
            continue;
        }
        const std::string value = cell.get<std::string>();
        const auto separator = value.find(' ');
        if (separator == std::string::npos) {
            continue;
        }
        const int a = aspect_index(value.substr(0, separator));
        const int b = band_index(value.substr(separator + 1));
        if (a >= 0 && b >= 0) {
            problem.ring_masks[b] |= static_cast<uint8_t>(1U << a);
        }
    }

    std::string elevations;
    uint8_t aspects = 0;
    for (int b = 0; b < kBands; ++b) {
        if (problem.ring_masks[b]) {
            elevations += elevations.empty() ? "" : ", ";
            elevations += kBandNames[b];
            aspects |= problem.ring_masks[b];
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

    const json* size = find(item, {"size"});
    problem.fields = {
        {"Elevation", elevations},
        {"Aspects", aspect_text},
        {"Likelihood", capitalize(string_at(item, {"likelihood"}))},
        {"Size", size ? format_size(*size) : std::string{}},
    };
    return problem;
}

} // namespace

const char* AvalancheOrgProvider::id() const {
    return "avorg";
}

std::vector<std::vector<std::string>> AvalancheOrgProvider::requests(const Location& location, std::time_t) const {
    const std::string product = "https://api.avalanche.org/v2/public/product?type=forecast&center_id=" +
                                location.service + "&zone_id=" + location.region;
    const std::string map = "https://api.avalanche.org/v2/public/products/map-layer/" + location.service;
    return {{product}, {map}};
}

std::string AvalancheOrgProvider::combine(std::vector<std::string> bodies, const Location& location) const {
    json document = json::object();
    document["product"] = nullptr;
    document["zone"] = nullptr;
    // Zones covered by the product. CAIC maps groups of zones: the map feature's id is one of
    // the product's zones, not necessarily the one asked for.
    const long zone_id = std::strtol(location.region.c_str(), nullptr, 10);
    std::vector<long> product_zones{zone_id};
    if (!bodies.empty()) {
        json product = json::parse(bodies[0], nullptr, false);
        if (product.is_object()) {
            for (const auto& zone : array_at(product, {"forecast_zone"})) {
                product_zones.push_back(static_cast<long>(number_of(find(zone, {"id"}))));
            }
            document["product"] = std::move(product);
        }
    }
    if (bodies.size() > 1) {
        // Keep only this zone's feature; the center's other zones aren't needed.
        const json map = json::parse(bodies[1], nullptr, false);
        const json* match = nullptr;
        std::size_t match_rank = product_zones.size();
        for (const auto& feature : array_at(map, {"features"})) {
            const json* properties = find(feature, {"properties"});
            if (!properties || !properties->is_object()) {
                continue;
            }
            const long id = static_cast<long>(number_of(find(feature, {"id"})));
            for (std::size_t rank = 0; rank < match_rank; ++rank) {
                if (product_zones[rank] == id) {
                    match = properties;
                    match_rank = rank;
                    break;
                }
            }
        }
        if (match) {
            document["zone"] = *match;
        }
    }
    return document.dump();
}

bool AvalancheOrgProvider::parse(const std::string& document,
                                 const Location& location,
                                 Forecast& out,
                                 std::string& error) const {
    const json doc = json::parse(document, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        error = "Invalid forecast data";
        return false;
    }
    static const json kEmpty = json::object();
    const json* product_ptr = find(doc, {"product"});
    const json* zone_ptr = find(doc, {"zone"});
    const json& product = product_ptr && product_ptr->is_object() ? *product_ptr : kEmpty;
    const json& zone = zone_ptr && zone_ptr->is_object() ? *zone_ptr : kEmpty;
    // An unknown zone gets an object with every field null.
    const json* product_id = find(product, {"id"});
    const bool has_product = product_id && !product_id->is_null();
    if (!has_product && zone.empty()) {
        error = "No forecast for this zone";
        return false;
    }

    const long offset = zone_offset_seconds(string_at(zone, {"timezone"}));
    // The product's entry for this zone (a CAIC product covers many).
    const json& zones = array_at(product, {"forecast_zone"});
    const json* product_zone_ptr = zones.empty() ? &kEmpty : &zones.front();
    const long zone_id = std::strtol(location.region.c_str(), nullptr, 10);
    for (const auto& zone_entry : zones) {
        if (static_cast<long>(number_of(find(zone_entry, {"id"}))) == zone_id) {
            product_zone_ptr = &zone_entry;
            break;
        }
    }
    const json& product_zone = *product_zone_ptr;

    Forecast result;
    result.language = "en";
    result.title = string_at(product_zone, {"name"});
    if (result.title.empty()) {
        result.title = string_at(zone, {"name"});
    }
    if (result.title.empty()) {
        result.title = location.name;
    }
    result.owner = string_at(product, {"avalanche_center", "name"});
    if (result.owner.empty()) {
        result.owner = string_at(zone, {"center"});
    }
    result.source = "avalanche.org";
    result.link = string_at(zone, {"link"});
    if (result.link.empty()) {
        result.link = string_at(product_zone, {"url"});
    }
    result.issued = parse_iso8601(string_at(product, {"published_time"}));
    result.valid_until = parse_iso8601(string_at(product, {"expires_time"}));

    // Danger by elevation band, today ("current") and tomorrow.
    const std::time_t first_day = forecast_day(result.issued, result.valid_until, offset);
    bool has_ratings = false;
    for (const char* valid_day : {"current", "tomorrow"}) {
        for (const auto& entry : array_at(product, {"danger"})) {
            if (string_at(entry, {"valid_day"}) != valid_day) {
                continue;
            }
            ForecastDay day;
            if (first_day != 0) {
                day.date = first_day + (std::strcmp(valid_day, "tomorrow") == 0 ? kDay : 0);
                day.label = weekday_name(day.date, offset);
            }
            else {
                day.label = std::strcmp(valid_day, "tomorrow") == 0 ? "Tomorrow" : "Today";
            }
            for (const char* band : kBandKeys) {
                const Danger danger = danger_from_level(find(entry, {band}));
                has_ratings = has_ratings || danger != Danger::NoRating;
                day.ratings.push_back({danger, ""});
            }
            result.days.push_back(std::move(day));
            break;
        }
    }

    const bool off_season = find(zone, {"off_season"}) && zone["off_season"].is_boolean() && zone["off_season"].get<bool>();
    const auto add = [&result](const char* title, std::string text) {
        if (!text.empty()) {
            result.sections.push_back({title, std::move(text)});
        }
    };

    if (has_ratings) {
        result.band_labels.assign(kBandNames, kBandNames + kBands);
    }
    else {
        // No ratings in the product (a text summary, or a center that publishes elsewhere):
        // show the overall danger from the map instead.
        result.days.clear();
        result.band_labels = {"Overall"};
        const std::time_t start = parse_iso8601(string_at(zone, {"start_date"})); // UTC, no offset
        const std::time_t end = parse_iso8601(string_at(zone, {"end_date"}));
        const json* level = find(zone, {"danger_level"});
        Rating rating{danger_from_level(level), ""};
        if (off_season) {
            rating.display = "Off season";
        }
        ForecastDay day;
        // Unrated zones keep old dates on the map; label them "Current" rather than a past day.
        day.date = rating.danger != Danger::NoRating ? forecast_day(start, end, offset) : 0;
        day.label = day.date != 0 ? weekday_name(day.date, offset) : "Current";
        day.ratings.push_back(rating);
        result.days.push_back(std::move(day));
        if (result.issued == 0) {
            result.issued = start;
            result.valid_until = end;
        }
        if (rating.danger != Danger::NoRating) {
            add("Travel advice", string_at(zone, {"travel_advice"}));
        }
    }

    for (const auto& item : array_at(product, {"forecast_avalanche_problems"})) {
        result.problems.push_back(parse_problem(item));
    }

    const bool summary = string_at(product, {"product_type"}) == "summary";
    add("Announcement", html_to_text(string_at(product, {"announcement"})));
    add(summary ? "Summary" : "Bottom line", html_to_text(string_at(product, {"bottom_line"})));
    add("Discussion", html_to_text(string_at(product, {"hazard_discussion"})));
    add("Weather", html_to_text(string_at(product, {"weather_discussion"})));
    const bool has_text = std::any_of(result.sections.begin(), result.sections.end(), [](const DetailSection& s) {
        return s.title != std::string("Travel advice");
    });
    if (!has_text) {
        std::string text = off_season ? result.owner + " is not issuing forecasts for this zone right now."
                                      : result.owner + " doesn't publish its forecast text on avalanche.org.";
        if (!result.link.empty()) {
            text += "\n\nSee " + result.link;
        }
        add(off_season ? "Off season" : "Forecast", text);
    }

    result.valid = true;
    out = std::move(result);
    return true;
}

} // namespace model
