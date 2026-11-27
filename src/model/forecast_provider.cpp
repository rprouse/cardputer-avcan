/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "forecast_provider.h"

#include "avcan_provider.h"
#include "avorg_provider.h"
#include "eaws_provider.h"

#include <utility>

namespace model {

std::string ForecastProvider::combine(std::vector<std::string> bodies, const Location&) const {
    return bodies.empty() ? std::string{} : std::move(bodies.front());
}

const ForecastProvider* provider_for(const Location& location) {
    static const AvalancheCanadaProvider kCanada;
    static const AvalancheOrgProvider kUnitedStates;
    static const EawsProvider kEurope;
    if (location.provider == kCanada.id()) {
        return &kCanada;
    }
    if (location.provider == kUnitedStates.id()) {
        return &kUnitedStates;
    }
    if (location.provider == kEurope.id()) {
        return &kEurope;
    }
    return nullptr;
}

} // namespace model
