/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "forecast_provider.h"

namespace model {

// European bulletins (EAWS member services) in CAAMLv6, mirrored at
//   https://static.avalanche.report/eaws_bulletins/<date>/<date>-<service>[.<lang>].json
// where <date> is the day the bulletin is valid for. Services that translate their bulletins
// publish one file per language; the plain file is in the service's own language. Tomorrow's
// file appears in the afternoon (around 17:00), so it is tried first, then today's, then
// yesterday's.
//
// A file holds every bulletin of the service (Switzerland's is about 5 MB); combine() keeps only
// the bulletin that covers the location's micro-region.
class EawsProvider final : public ForecastProvider {
public:
    const char* id() const override;
    std::vector<std::vector<std::string>> requests(const Location& location, std::time_t now) const override;
    std::string combine(std::vector<std::string> bodies, const Location& location) const override;
    bool parse(const std::string& document, const Location& location, Forecast& out, std::string& error) const override;
};

} // namespace model
