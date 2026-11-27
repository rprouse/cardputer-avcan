/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <string>

namespace app {

// INI-style settings:
//
//   [application]
//   dark_mode=no
//
//   [location]
//   name=Martigny-Verbier
//   country=CH
//   provider=eaws
//   service=CH
//   region=CH-4115
//   latitude=0.0000
//   longitude=0.0000
//   language=fr
//
// provider is avcan (Avalanche Canada: any point inside a forecast region, given by latitude
// and longitude), avorg (avalanche.org: service = center, region = zone id) or eaws (Europe:
// service = bulletin service, region = micro-region). A section with only name, latitude and
// longitude is read as an Avalanche Canada point.
struct ApplicationConfig {
    bool dark_mode = false;

    bool has_location = false;
    std::string location_name;
    std::string country;
    std::string provider;
    std::string service;
    std::string region;
    double latitude = 0;
    double longitude = 0;
    std::string language;
};

bool load_application_config(const std::string& path,
                             ApplicationConfig& config,
                             std::string& error);
// Updates the keys above in place, keeping any other lines and comments in the file.
bool save_application_config(const std::string& path,
                             const ApplicationConfig& config,
                             std::string& error);

} // namespace app
