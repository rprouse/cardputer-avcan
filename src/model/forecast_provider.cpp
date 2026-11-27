/*
 * SPDX-License-Identifier: MIT
 */

#include "forecast_provider.h"

#include "avcan_provider.h"
#include "avorg_provider.h"

#include <utility>

namespace model {

std::string ForecastProvider::combine(std::vector<std::string> bodies, const Location&) const {
    return bodies.empty() ? std::string{} : std::move(bodies.front());
}

const ForecastProvider* provider_for(const Location& location) {
    static const AvalancheCanadaProvider kCanada;
    static const AvalancheOrgProvider kUnitedStates;
    if (location.provider == kCanada.id()) {
        return &kCanada;
    }
    if (location.provider == kUnitedStates.id()) {
        return &kUnitedStates;
    }
    return nullptr; // EAWS (Europe) comes next
}

} // namespace model
