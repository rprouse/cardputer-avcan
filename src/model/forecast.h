/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

// Provider-neutral avalanche forecast. Each ForecastProvider (Avalanche Canada, avalanche.org,
// EAWS, ...) maps its API onto this model. Text fields are plain text (HTML already stripped).
namespace model {

// North American Public Avalanche Danger Scale (the European scale uses the same five levels).
enum class Danger : uint8_t {
    NoRating = 0,
    Low,
    Moderate,
    Considerable,
    High,
    Extreme,
};

// Aspects N, NE, E, SE, S, SW, W, NW (bit 0 = N, clockwise).
constexpr int kAspectCount = 8;

struct Rating {
    Danger danger{Danger::NoRating};
    // The source's own wording, shown instead of the scale name when set: "Early Season" or
    // "No snow" when there is no rating, "Very high" for level 5 on the European scale.
    std::string display;
};

// One column on the Danger page: a day (or part of a day).
struct ForecastDay {
    std::string label;   // e.g. "Thursday"
    std::time_t date{0}; // UTC instant within that day, used to fade days that are over
    // One rating per elevation band, in the same order as Forecast::band_labels.
    std::vector<Rating> ratings;
};

struct ProblemField {
    std::string label; // e.g. "Likelihood"
    std::string value; // e.g. "Possible to likely"
};

struct Problem {
    std::string type; // e.g. "Wind Slab"
    // Shown as label/value rows; empty values are skipped.
    std::vector<ProblemField> fields;
    std::string comment;
    // Affected aspects per ring of the rose, innermost (highest elevation) first:
    // ring_masks[ring] bit i = aspect i. One to three rings.
    std::vector<uint8_t> ring_masks;
};

// One page of text on the Details screen.
struct DetailSection {
    std::string title;
    std::string text;
};

struct Forecast {
    bool valid{false};
    std::string title;  // region name from the source
    std::string owner;  // forecasting service, e.g. "Avalanche Canada", "Parks Canada"
    std::string source; // shown in About, e.g. "Avalanche Canada (avalanche.ca)"
    std::string link;   // web page with the full forecast, shown in About
    std::string language; // ISO 639-1 code of the text, e.g. "en"
    std::time_t issued{0};
    std::time_t valid_until{0};
    // Rows of the Danger page, highest elevation first, e.g. "Alpine", "Treeline", "Below TL".
    std::vector<std::string> band_labels;
    // Columns of the Danger page (one to three).
    std::vector<ForecastDay> days;
    std::vector<Problem> problems;
    // Text sections in display order (the About section is added by ForecastModel).
    std::vector<DetailSection> sections;
};

// Converts HTML snippets to plain text with bullets and paragraph breaks. Characters the
// fallback fonts lack (curly quotes, dashes, accents) are mapped to ASCII.
std::string html_to_text(const std::string& html);

// ISO 8601 date-time -> UTC epoch seconds, or 0. Honours a trailing "Z" or "+hh:mm"/"-hh:mm"
// offset; times without one are taken to be `default_offset_seconds` ahead of UTC.
std::time_t parse_iso8601(const std::string& text, long default_offset_seconds = 0);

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
