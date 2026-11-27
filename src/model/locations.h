/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace model {

// A forecast location: which provider serves it and how that provider identifies it.
struct Location {
    std::string country;  // ISO 3166-1 alpha-2, e.g. "CA", "US", "CH"
    std::string provider; // "avcan" (Avalanche Canada), "avorg" (avalanche.org), "eaws" (Europe)
    // Provider-specific ids: US avalanche center + zone id, e.g. "NWAC" + "3030"; EAWS bulletin
    // service + micro-region, e.g. "CH" + "CH-4115". Empty for Canada, which uses the point.
    std::string service;
    std::string region;
    std::string name;
    double latitude{0}; // Canada only: Avalanche Canada returns the region containing the point
    double longitude{0};
    // Languages the forecast is published in, default first, e.g. {"de", "fr", "it", "en"}.
    std::vector<std::string> languages;
    // The chosen one (one of `languages`).
    std::string language;
};

// One row of the generated table (src/model/locations_data.cpp, from tools/gen_locations.py).
struct LocationEntry {
    const char* country;
    const char* provider;
    const char* service;
    const char* region;
    const char* name;
    double latitude;
    double longitude;
    const char* languages; // comma-separated, default first
};

struct Country {
    std::string code;
    std::string name;
};

const std::vector<LocationEntry>& location_table();

bool same_location(const Location& a, const Location& b);

// Every known location, sorted by country then name.
const std::vector<Location>& known_locations();
// Countries that have locations, sorted by name.
const std::vector<Country>& known_countries();
std::string country_name(const std::string& code);
// Known locations in one country, in name order.
std::vector<Location> locations_in(const std::string& country);
// The known location matching `location` (same provider and region/point), or nullptr.
const Location* find_known(const Location& location);

// A language's own name, e.g. "Deutsch" for "de".
std::string language_name(const std::string& code);

// Title bar text: the name, plus the country code when the name doesn't already say where it
// is (e.g. "Martigny-Verbier, CH", but "Fernie, BC").
std::string display_name(const Location& location);

} // namespace model
