/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "forecast_provider.h"

namespace model {

// Avalanche Canada point forecasts:
//   GET https://api.avalanche.ca/forecasts/{en|fr}/products/point?lat=..&long=..
// Returns the forecast for the region containing the point (Avalanche Canada, Parks Canada,
// Kananaskis Country and Avalanche Quebec regions).
class AvalancheCanadaProvider final : public ForecastProvider {
public:
    const char* id() const override;
    std::vector<std::vector<std::string>> requests(const Location& location, std::time_t now) const override;
    bool parse(const std::string& body, const Location& location, Forecast& out, std::string& error) const override;
};

} // namespace model
