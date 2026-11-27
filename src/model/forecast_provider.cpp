/*
 * SPDX-License-Identifier: MIT
 */

#include "forecast_provider.h"

#include "avcan_provider.h"

namespace model {

const ForecastProvider& provider_for(const Location&) {
    // Only Canada so far; locations will carry a provider id once other regions are added.
    static const AvalancheCanadaProvider kCanada;
    return kCanada;
}

} // namespace model
