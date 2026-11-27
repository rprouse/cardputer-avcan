/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace model {

// A forecast point. Avalanche Canada returns the forecast for the region containing it.
struct Location {
    std::string name;
    double latitude{0};
    double longitude{0};
};

bool same_location(const Location& a, const Location& b);

// Places with an Avalanche Canada (or partner) forecast, sorted by name. Every point was checked
// against the point-forecast API when the list was made.
const std::vector<Location>& known_locations();

} // namespace model
