/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "forecast.h"
#include "locations.h"

#include <ctime>
#include <string>
#include <vector>

namespace model {

// A forecast source: where to download a location's forecast and how to read it.
class ForecastProvider {
public:
    virtual ~ForecastProvider() = default;

    // Stable id, stored in settings and cache keys, e.g. "avcan".
    virtual const char* id() const = 0;

    // What to download: one or more parts, all of which must succeed. Each part lists URLs to
    // try in order; the first that answers 200 is used (later ones are fallbacks for another
    // date or language).
    virtual std::vector<std::vector<std::string>> requests(const Location& location, std::time_t now) const = 0;

    // Turns the downloaded bodies (one per part) into the document that parse() reads and the
    // cache keeps, dropping anything the location doesn't need. The default keeps the first.
    virtual std::string combine(std::vector<std::string> bodies, const Location& location) const;

    // Reads a document from combine(). Returns false (with a short reason) when the data is
    // invalid or has no forecast for the location.
    virtual bool parse(const std::string& document,
                       const Location& location,
                       Forecast& out,
                       std::string& error) const = 0;
};

// The provider for a location, or nullptr when its provider isn't available yet.
const ForecastProvider* provider_for(const Location& location);

} // namespace model
