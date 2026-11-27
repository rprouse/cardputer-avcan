/*
 * SPDX-License-Identifier: MIT
 */

#include "locations.h"

#include <cmath>

namespace model {

bool same_location(const Location& a, const Location& b) {
    return std::fabs(a.latitude - b.latitude) < 1e-4 && std::fabs(a.longitude - b.longitude) < 1e-4;
}

const std::vector<Location>& known_locations() {
    // Towns, passes and ski areas, one or more per forecast region. Points sit inside a region's
    // polygon (a few town centres fall in gaps between regions, so those use a nearby point).
    static const std::vector<Location> kLocations = {
        {"Banff, AB", 51.1784, -115.5708},
        {"Bell 2, BC", 56.7500, -129.7900},
        {"Blue River, BC", 52.1072, -119.3014},
        {"Canmore, AB", 51.1000, -115.4200},
        {"Chic-Chocs, QC", 48.9500, -66.1000},
        {"Coquihalla, BC", 49.5960, -121.0950},
        {"Corner Brook, NL", 48.9500, -57.9500},
        {"Crowsnest Pass, AB", 49.6352, -114.4950},
        {"Duffey Lake, BC", 50.4060, -122.4000},
        {"Elkford, BC", 50.0230, -114.9219},
        {"Fernie, BC", 49.5040, -115.0631},
        {"Field, BC", 51.3956, -116.4867},
        {"Golden, BC", 51.2500, -117.1000},
        {"Gros Morne, NL", 49.6000, -57.7500},
        {"Haines Pass, BC", 59.6500, -136.5000},
        {"Invermere, BC", 50.5065, -116.0291},
        {"Jasper, AB", 52.8737, -118.0814},
        {"Kananaskis, AB", 50.8000, -115.1500},
        {"Kaslo, BC", 49.9130, -116.9120},
        {"Kicking Horse, BC", 51.2973, -117.0479},
        {"Kimberley, BC", 49.6697, -115.9776},
        {"Kootenay Pass, BC", 49.0580, -117.0400},
        {"Lake Louise, AB", 51.4254, -116.1773},
        {"Manning Park, BC", 49.0646, -120.7846},
        {"McBride, BC", 53.3000, -120.1700},
        {"Mt Washington, BC", 49.7465, -125.2969},
        {"Nelson, BC", 49.4928, -117.2948},
        {"North Shore, BC", 49.3960, -123.2040},
        {"Pemberton, BC", 50.3192, -122.8027},
        {"Pine Pass, BC", 55.4000, -122.6500},
        {"Revelstoke, BC", 50.9981, -118.1957},
        {"Rogers Pass, BC", 51.3010, -117.5170},
        {"Rossland, BC", 49.0781, -117.8000},
        {"Silver Star, BC", 50.3597, -119.0606},
        {"Smithers, BC", 54.7824, -127.1686},
        {"Squamish, BC", 49.8000, -123.0500},
        {"Stewart, BC", 55.9383, -129.9887},
        {"Sun Peaks, BC", 50.8836, -119.8857},
        {"Terrace, BC", 54.5163, -128.6032},
        {"Tumbler Ridge, BC", 55.0000, -121.2000},
        {"Waterton, AB", 49.0505, -113.9140},
        {"Wells, BC", 53.1039, -121.5650},
        {"Whistler, BC", 50.1163, -122.9574},
        {"White Pass, BC", 59.7000, -135.0500},
    };
    return kLocations;
}

} // namespace model
