/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <array>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

// Avalanche Canada forecast data, mapped from the point-forecast API:
//   GET https://api.avalanche.ca/forecasts/en/products/point?lat=..&long=..
// Text fields are plain text (HTML already stripped).
namespace model {

// North American Public Avalanche Danger Scale.
enum class Danger : uint8_t {
    NoRating = 0,
    Low,
    Moderate,
    Considerable,
    High,
    Extreme,
};

constexpr std::size_t kForecastDays = 3;

// Elevation bands, used to index Problem::aspect_mask and DayRating::bands.
enum Band : uint8_t {
    kAlpine = 0,
    kTreeline = 1,
    kBelowTreeline = 2,
    kBandCount = 3,
};

// Aspects N, NE, E, SE, S, SW, W, NW (bit 0 = N, clockwise).
constexpr int kAspectCount = 8;

struct BandRating {
    Danger danger{Danger::NoRating};
    // The API's own text, e.g. "Early Season" when there is no rating.
    std::string display;
};

struct DayRating {
    std::string label;   // e.g. "Thursday"
    std::time_t date{0}; // UTC instant within that day (the API sends 23:00Z)
    std::array<BandRating, kBandCount> bands{};
};

struct Problem {
    std::string type;       // e.g. "Wind Slab"
    std::string elevations; // e.g. "Alpine, Treeline"
    std::string aspects;    // e.g. "N, NE, E" or "All aspects"
    std::string likelihood; // e.g. "Possible to likely"
    std::string size;       // e.g. "1 - 2"
    std::string comment;

    // aspect_mask[band] bit i = aspect i is affected in that band.
    std::array<uint8_t, kBandCount> aspect_mask{};
    float likelihood_min{0}; // 1 unlikely .. 5 almost certain
    float likelihood_max{0};
    float size_min{0}; // destructive size 1 .. 5, half sizes allowed
    float size_max{0};
};

struct Forecast {
    bool valid{false};
    std::string title; // API region title (list of sub-areas)
    std::string owner; // e.g. "Avalanche Canada", "Parks Canada"
    std::time_t issued{0};
    std::time_t valid_until{0};
    std::array<DayRating, kForecastDays> days{};
    std::vector<Problem> problems;
    std::string highlights;
    std::vector<std::string> travel_advice;
    std::string avalanche_summary;
    std::string snowpack_summary;
    std::string weather_summary;
    std::string confidence;
};

// Parses an API response. Returns false (with a short reason) when the JSON is invalid or the
// location has no forecast.
bool parse_forecast(const std::string& json, Forecast& out, std::string& error);

// Converts the API's HTML snippets to plain text with bullets and paragraph breaks. Characters the
// fallback fonts lack (curly quotes, dashes, accents) are mapped to ASCII.
std::string html_to_text(const std::string& html);

// Short scale name, e.g. "Considerable", or "" for NoRating.
const char* danger_name(Danger danger);
// Scale colours as 0xRRGGBB.
uint32_t danger_color(Danger danger);
uint32_t danger_text_color(Danger danger);

// strftime in local time; empty for t == 0.
std::string format_local_time(std::time_t t, const char* format);
// Local calendar day number (days since 1970 in local time), for "is this day past" checks.
long local_day_number(std::time_t t);

// How current a forecast is, relative to its validUntil time.
enum class Freshness {
    Fresh,   // before valid_until + 2 h
    Overdue, // valid_until + 2 h .. + 24 h
    Expired, // more than valid_until + 24 h
    Unknown, // the clock isn't set
};

Freshness forecast_freshness(const Forecast& forecast, std::time_t now);

} // namespace model
