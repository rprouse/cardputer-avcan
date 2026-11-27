/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "locations.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace model {
namespace {

std::vector<std::string> split_languages(const char* text) {
    std::vector<std::string> languages;
    std::string current;
    for (const char* p = text; p && *p; ++p) {
        if (*p == ',') {
            if (!current.empty()) {
                languages.push_back(current);
            }
            current.clear();
        }
        else {
            current += *p;
        }
    }
    if (!current.empty()) {
        languages.push_back(current);
    }
    return languages;
}

} // namespace

bool same_location(const Location& a, const Location& b) {
    if (a.provider != b.provider) {
        return false;
    }
    if (a.region.empty() && b.region.empty()) {
        return std::fabs(a.latitude - b.latitude) < 1e-4 && std::fabs(a.longitude - b.longitude) < 1e-4;
    }
    return a.service == b.service && a.region == b.region;
}

const std::vector<Location>& known_locations() {
    static const std::vector<Location> kLocations = [] {
        std::vector<Location> locations;
        locations.reserve(location_table().size());
        for (const auto& entry : location_table()) {
            Location location;
            location.country = entry.country;
            location.provider = entry.provider;
            location.service = entry.service;
            location.region = entry.region;
            location.name = entry.name;
            location.latitude = entry.latitude;
            location.longitude = entry.longitude;
            location.languages = split_languages(entry.languages);
            if (location.languages.empty()) {
                location.languages.push_back("en");
            }
            location.language = location.languages.front();
            locations.push_back(std::move(location));
        }
        return locations;
    }();
    return kLocations;
}

std::string country_name(const std::string& code) {
    static const std::map<std::string, std::string> kNames = {
        {"AD", "Andorra"},        {"AT", "Austria"},     {"CA", "Canada"},   {"CH", "Switzerland"},
        {"CZ", "Czechia"},        {"DE", "Germany"},     {"ES", "Spain"},    {"FI", "Finland"},
        {"FR", "France"},         {"GB", "United Kingdom"}, {"IS", "Iceland"}, {"IT", "Italy"},
        {"LI", "Liechtenstein"},  {"NO", "Norway"},      {"PL", "Poland"},   {"RO", "Romania"},
        {"SE", "Sweden"},         {"SI", "Slovenia"},    {"SK", "Slovakia"}, {"UA", "Ukraine"},
        {"US", "United States"},
    };
    const auto it = kNames.find(code);
    return it != kNames.end() ? it->second : code;
}

const std::vector<Country>& known_countries() {
    static const std::vector<Country> kCountries = [] {
        std::vector<Country> countries;
        for (const auto& location : known_locations()) {
            if (std::none_of(countries.begin(), countries.end(), [&](const Country& c) {
                    return c.code == location.country;
                })) {
                countries.push_back({location.country, country_name(location.country)});
            }
        }
        std::sort(countries.begin(), countries.end(), [](const Country& a, const Country& b) {
            return a.name < b.name;
        });
        return countries;
    }();
    return kCountries;
}

std::vector<Location> locations_in(const std::string& country) {
    std::vector<Location> locations;
    for (const auto& location : known_locations()) {
        if (location.country == country) {
            locations.push_back(location);
        }
    }
    return locations;
}

const Location* find_known(const Location& location) {
    for (const auto& known : known_locations()) {
        if (same_location(known, location)) {
            return &known;
        }
    }
    return nullptr;
}

std::string language_name(const std::string& code) {
    static const std::map<std::string, std::string> kNames = {
        {"ca", "Català"},   {"cs", "Čeština"}, {"de", "Deutsch"},  {"en", "English"},  {"es", "Español"},
        {"fi", "Suomi"},    {"fr", "Français"}, {"is", "Íslenska"}, {"it", "Italiano"}, {"nb", "Norsk"},
        {"oc", "Occitan"},  {"pl", "Polski"},   {"ro", "Română"},   {"sk", "Slovenčina"}, {"sl", "Slovenščina"},
        {"sv", "Svenska"},  {"uk", "Українська"},
    };
    const auto it = kNames.find(code);
    return it != kNames.end() ? it->second : code;
}

std::string display_name(const Location& location) {
    if (location.name.find(',') != std::string::npos || location.country.empty()) {
        return location.name;
    }
    return location.name + ", " + location.country;
}

} // namespace model
