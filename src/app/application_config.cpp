/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "application_config.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace app {
namespace {

std::string trim(std::string value) {
    const auto is_not_space = [](unsigned char character) {
        return !std::isspace(character);
    };

    value.erase(value.begin(), std::find_if(value.begin(), value.end(), is_not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), is_not_space).base(), value.end());
    return value;
}

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return value;
}

bool parse_bool(const std::string& value, bool& result) {
    const auto normalized = lowercase(trim(value));
    if (normalized == "yes" || normalized == "true" || normalized == "1") {
        result = true;
        return true;
    }
    if (normalized == "no" || normalized == "false" || normalized == "0") {
        result = false;
        return true;
    }
    return false;
}

bool parse_double(const std::string& value, double& result) {
    const auto text = trim(value);
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    const double parsed = std::strtod(text.c_str(), &end);
    if (!end || *end != '\0') {
        return false;
    }
    result = parsed;
    return true;
}

bool is_section_header(const std::string& line) {
    const auto normalized = trim(line);
    return normalized.size() >= 2 && normalized.front() == '[' && normalized.back() == ']';
}

std::string section_name(const std::string& line) {
    const auto normalized = trim(line);
    return lowercase(trim(normalized.substr(1, normalized.size() - 2)));
}

std::string key_of(const std::string& line) {
    const auto separator = line.find('=');
    return separator == std::string::npos ? std::string{} : lowercase(trim(line.substr(0, separator)));
}

struct Entry {
    const char* section;
    const char* key;
    std::string value;
    bool written{false};
};

std::string format_coordinate(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4f", value);
    return buffer;
}

} // namespace

bool load_application_config(const std::string& path,
                             ApplicationConfig& config,
                             std::string& error) {
    error.clear();
    std::ifstream input(path);
    if (!input) {
        error = "could not open file";
        return false;
    }

    bool has_latitude = false;
    bool has_longitude = false;
    std::string section;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') {
            continue;
        }

        if (is_section_header(line)) {
            section = section_name(line);
            continue;
        }

        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            continue;
        }

        const auto key = lowercase(trim(line.substr(0, separator)));
        const auto value = line.substr(separator + 1);
        if (section == "application" && key == "dark_mode") {
            if (!parse_bool(value, config.dark_mode)) {
                error = "invalid dark_mode value at line " + std::to_string(line_number);
                return false;
            }
        }
        else if (section == "location" && key == "name") {
            config.location_name = trim(value);
        }
        else if (section == "location" && key == "country") {
            config.country = trim(value);
        }
        else if (section == "location" && key == "provider") {
            config.provider = trim(value);
        }
        else if (section == "location" && key == "service") {
            config.service = trim(value);
        }
        else if (section == "location" && key == "region") {
            config.region = trim(value);
        }
        else if (section == "location" && key == "language") {
            config.language = trim(value);
        }
        else if (section == "location" && key == "latitude") {
            has_latitude = parse_double(value, config.latitude);
        }
        else if (section == "location" && key == "longitude") {
            has_longitude = parse_double(value, config.longitude);
        }
    }

    if (config.provider.empty()) {
        // Older files: an Avalanche Canada point.
        config.provider = "avcan";
        if (config.country.empty()) {
            config.country = "CA";
        }
    }
    if (config.provider == "avcan") {
        config.has_location = has_latitude && has_longitude && config.latitude >= -90 && config.latitude <= 90 &&
                              config.longitude >= -180 && config.longitude <= 180;
        if (config.has_location && config.location_name.empty()) {
            config.location_name =
                format_coordinate(config.latitude) + ", " + format_coordinate(config.longitude);
        }
    }
    else {
        config.has_location = !config.region.empty() && !config.service.empty() && !config.country.empty();
        if (config.has_location && config.location_name.empty()) {
            config.location_name = config.region;
        }
    }
    return true;
}

bool save_application_config(const std::string& path,
                             const ApplicationConfig& config,
                             std::string& error) {
    error.clear();

    const std::filesystem::path config_path(path);
    const auto parent = config_path.parent_path();
    if (!parent.empty()) {
        std::error_code filesystem_error;
        std::filesystem::create_directories(parent, filesystem_error);
        if (filesystem_error) {
            error = "could not create parent directory: " + filesystem_error.message();
            return false;
        }
    }

    std::vector<Entry> entries;
    entries.push_back({"application", "dark_mode", config.dark_mode ? "yes" : "no"});
    if (config.has_location) {
        // Every key is written, so nothing from a previous location is left behind.
        entries.push_back({"location", "name", config.location_name});
        entries.push_back({"location", "country", config.country});
        entries.push_back({"location", "provider", config.provider});
        entries.push_back({"location", "service", config.service});
        entries.push_back({"location", "region", config.region});
        entries.push_back({"location", "latitude", format_coordinate(config.latitude)});
        entries.push_back({"location", "longitude", format_coordinate(config.longitude)});
        entries.push_back({"location", "language", config.language});
    }

    std::vector<std::string> lines;
    {
        std::ifstream input(path);
        std::string line;
        while (std::getline(input, line)) {
            lines.push_back(line);
        }
    }

    // Writes any of this section's entries that weren't already in the file.
    const auto flush_section = [&entries](const std::string& section, std::vector<std::string>& out) {
        for (auto& entry : entries) {
            if (!entry.written && section == entry.section) {
                out.push_back(std::string(entry.key) + "=" + entry.value);
                entry.written = true;
            }
        }
    };

    std::vector<std::string> updated;
    std::string section;
    for (const auto& current_line : lines) {
        if (is_section_header(current_line)) {
            flush_section(section, updated);
            section = section_name(current_line);
            updated.push_back(current_line);
            continue;
        }

        const auto key = key_of(current_line);
        auto match = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) {
            return section == entry.section && key == entry.key;
        });
        if (match != entries.end()) {
            if (!match->written) {
                updated.push_back(std::string(match->key) + "=" + match->value);
                match->written = true;
            }
            continue;
        }
        updated.push_back(current_line);
    }
    flush_section(section, updated);

    // Sections that weren't in the file at all.
    for (const char* name : {"application", "location"}) {
        const bool pending = std::any_of(entries.begin(), entries.end(), [name](const Entry& entry) {
            return !entry.written && std::string(name) == entry.section;
        });
        if (!pending) {
            continue;
        }
        if (!updated.empty() && !updated.back().empty()) {
            updated.emplace_back();
        }
        updated.push_back(std::string("[") + name + "]");
        flush_section(name, updated);
    }

    std::ofstream output(path, std::ios::trunc);
    if (!output) {
        error = "could not open file for writing";
        return false;
    }
    for (const auto& updated_line : updated) {
        output << updated_line << '\n';
    }
    if (!output) {
        error = "failed while writing file";
        return false;
    }

    return true;
}

} // namespace app
