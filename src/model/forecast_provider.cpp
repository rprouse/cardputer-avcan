/*
 * SPDX-License-Identifier: MIT
 */

#include "forecast_provider.h"

#include "avcan_provider.h"

namespace model {

const ForecastProvider* provider_for(const Location& location) {
    static const AvalancheCanadaProvider kCanada;
    if (location.provider == kCanada.id()) {
        return &kCanada;
    }
    return nullptr; // avalanche.org (US) and EAWS (Europe) come next
}

} // namespace model
