/*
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
//   name=Fernie, BC
//   latitude=49.5040
//   longitude=-115.0631
//
// The location is any point inside an Avalanche Canada forecast region.
struct ApplicationConfig {
    bool dark_mode = false;

    bool has_location = false;
    std::string location_name;
    double latitude = 0;
    double longitude = 0;
};

bool load_application_config(const std::string& path,
                             ApplicationConfig& config,
                             std::string& error);
// Updates the keys above in place, keeping any other lines and comments in the file.
bool save_application_config(const std::string& path,
                             const ApplicationConfig& config,
                             std::string& error);

} // namespace app
