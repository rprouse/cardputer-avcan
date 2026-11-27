/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "forecast_provider.h"

namespace model {

// avalanche.org (US avalanche centers). Two downloads per forecast:
//   GET https://api.avalanche.org/v2/public/product?type=forecast&center_id=..&zone_id=..
//     The zone's latest product: danger by elevation band for today and tomorrow, problems and
//     discussion. Some centers publish only a text "summary" here (or nothing at all, e.g. the
//     Utah Avalanche Center).
//   GET https://api.avalanche.org/v2/public/products/map-layer/<center_id>
//     One feature per zone with the overall danger, the zone's time zone and a link to the
//     center's own forecast page. Used when the product has no danger ratings.
// combine() keeps the product and the zone's map feature in one small document.
class AvalancheOrgProvider final : public ForecastProvider {
public:
    const char* id() const override;
    std::vector<std::vector<std::string>> requests(const Location& location, std::time_t now) const override;
    std::string combine(std::vector<std::string> bodies, const Location& location) const override;
    bool parse(const std::string& document, const Location& location, Forecast& out, std::string& error) const override;
};

} // namespace model
