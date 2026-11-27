/*
 * SPDX-License-Identifier: MIT
 */

#include "avcan_provider.h"

#include <nlohmann/json.hpp>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <utility>

namespace model {
namespace {

using nlohmann::json;

constexpr int kBands = 3;
constexpr const char* kBandKeys[kBands] = {"alp", "tln", "btl"};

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

std::string likelihood_text(const std::string& value) {
    struct Entry {
        const char* key;
        const char* text;
    };
    static const Entry kEntries[] = {
        {"unlikely", "Unlikely"},
        {"possible_unlikely", "Unlikely to possible"},
        {"possible", "Possible"},
        {"likely_possible", "Possible to likely"},
        {"likely", "Likely"},
        {"very_likely_likely", "Likely to very likely"},
        {"very_likely", "Very likely"},
        {"almost_certain_very_likely", "Very likely to almost certain"},
        {"almost_certain", "Almost certain"},
    };
    for (const auto& entry : kEntries) {
        if (value == entry.key) {
            return entry.text;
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
    return text;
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
    for (int i = 0; i < kBands; ++i) {
        if (band == kBandKeys[i]) {
            return i;
        }
    }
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

Problem parse_problem(const json& item) {
    Problem problem;
    problem.type = string_at(item, {"type", "display"});
    problem.comment = html_to_text(string_at(item, {"comment"}));
    problem.ring_masks.assign(kBands, 0);

    const json empty = json::object();
    const json* data_ptr = find(item, {"data"});
    const json& data = data_ptr && data_ptr->is_object() ? *data_ptr : empty;

    std::string elevations;
    for (const auto& elevation : array_at(data, {"elevations"})) {
        if (!elevations.empty()) {
            elevations += ", ";
        }
        elevations += string_at(elevation, {"display"});
    }

    const json& aspects = array_at(data, {"aspects"});
    std::string aspect_text;
    if (aspects.size() >= kAspectCount) {
        aspect_text = "All aspects";
    }
    else {
        for (const auto& aspect : aspects) {
            std::string value = string_at(aspect, {"value"});
            for (auto& c : value) {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
            if (!aspect_text.empty()) {
                aspect_text += ", ";
            }
            aspect_text += value;
        }
    }

    problem.fields = {
        {"Elevation", elevations},
        {"Aspects", aspect_text},
        {"Likelihood", likelihood_text(string_at(data, {"likelihood", "value"}))},
        {"Size",
         format_size(number_of(find(data, {"expectedSize", "min"})), number_of(find(data, {"expectedSize", "max"})))},
    };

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
            problem.ring_masks[b] |= static_cast<uint8_t>(1U << a);
        }
    }
    if (!problem.ring_masks[0] && !problem.ring_masks[1] && !problem.ring_masks[2]) {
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
                problem.ring_masks[b] = aspect_bits;
            }
        }
    }
    return problem;
}

} // namespace

const char* AvalancheCanadaProvider::id() const {
    return "avcan";
}

std::vector<std::string> AvalancheCanadaProvider::urls(const Location& location, std::time_t) const {
    char url[160];
    std::snprintf(url,
                  sizeof url,
                  "https://api.avalanche.ca/forecasts/%s/products/point?lat=%.4f&long=%.4f",
                  location.language == "fr" ? "fr" : "en",
                  location.latitude,
                  location.longitude);
    return {url};
}

bool AvalancheCanadaProvider::parse(const std::string& body,
                                    const Location& location,
                                    Forecast& out,
                                    std::string& error) const {
    json doc = json::parse(body, nullptr, false);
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
    result.language = location.language == "fr" ? "fr" : "en";
    result.source = "Avalanche Canada (avalanche.ca)";
    result.title = string_at(*report, {"title"});
    result.owner = string_at(doc, {"owner", "display"});
    result.issued = parse_iso8601(string_at(*report, {"dateIssued"}));
    result.valid_until = parse_iso8601(string_at(*report, {"validUntil"}));
    result.band_labels = {"Alpine", "Treeline", "Below TL"};

    for (const auto& rating : *ratings) {
        if (result.days.size() >= 3) {
            break;
        }
        ForecastDay day;
        day.label = string_at(rating, {"date", "display"});
        day.date = parse_iso8601(string_at(rating, {"date", "value"}));
        for (const char* band : kBandKeys) {
            day.ratings.push_back({parse_danger(string_at(rating, {"ratings", band, "rating", "value"})),
                                   string_at(rating, {"ratings", band, "rating", "display"})});
        }
        result.days.push_back(std::move(day));
    }

    for (const auto& item : array_at(*report, {"problems"})) {
        result.problems.push_back(parse_problem(item));
    }

    const auto add = [&result](const char* title, std::string text) {
        if (!text.empty()) {
            result.sections.push_back({title, std::move(text)});
        }
    };

    add("Highlights", html_to_text(string_at(*report, {"highlights"})));

    std::string advice;
    for (const auto& item : array_at(*report, {"terrainAndTravelAdvice"})) {
        if (item.is_string()) {
            if (!advice.empty()) {
                advice += "\n";
            }
            advice += "\xE2\x80\xA2 " + html_to_text(item.get<std::string>());
        }
    }
    add("Travel advice", advice);

    std::string avalanche_summary;
    std::string snowpack_summary;
    std::string weather_summary;
    for (const auto& summary : array_at(*report, {"summaries"})) {
        const std::string type = string_at(summary, {"type", "value"});
        std::string content = html_to_text(string_at(summary, {"content"}));
        if (type == "avalanche-summary") {
            avalanche_summary = std::move(content);
        }
        else if (type == "snowpack-summary") {
            snowpack_summary = std::move(content);
        }
        else if (type == "weather-summary") {
            weather_summary = std::move(content);
        }
    }
    add("Avalanche summary", avalanche_summary);
    add("Snowpack summary", snowpack_summary);
    add("Weather summary", weather_summary);

    std::string confidence = string_at(*report, {"confidence", "rating", "display"});
    for (const auto& statement : array_at(*report, {"confidence", "statements"})) {
        if (statement.is_string()) {
            if (!confidence.empty()) {
                confidence += "\n";
            }
            confidence += "\xE2\x80\xA2 " + html_to_text(statement.get<std::string>());
        }
    }
    add("Confidence", confidence);

    result.valid = true;
    out = std::move(result);
    return true;
}

} // namespace model
