/*
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "forecast.h"
#include "locations.h"

#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

namespace model {

enum class FetchState {
    Idle,
    Loading,
    Error,
};

// One page of text on the Details screen.
struct DetailSection {
    std::string title;
    std::string text;
};

// The chosen location, its latest forecast, download state, and the selections on each page.
class ForecastModel {
public:
    ForecastModel();

    bool has_location() const;
    const Location& location() const;
    // Returns true when the location changed (the old forecast is then cleared).
    bool set_location(const Location& location);

    const Forecast& forecast() const;
    bool has_forecast() const;
    // True when the forecast shown came from the on-disk cache rather than a download this session.
    bool from_cache() const;
    std::time_t fetched_at() const;
    void apply_forecast(Forecast forecast, std::time_t fetched_at, bool from_cache);

    FetchState fetch_state() const;
    const std::string& error() const;
    void set_loading();
    void apply_error(std::string error);

    // Problems page
    std::size_t problem_index() const;
    const Problem* selected_problem() const;
    void select_problem(int delta);

    // Details page
    std::vector<DetailSection> detail_sections() const;
    std::size_t detail_index() const;
    void select_detail(int delta);

    // Location page: the known places, plus the current one first when it isn't in that list
    // (a custom point set in the config file).
    const std::vector<Location>& location_choices() const;
    std::size_t location_cursor() const;
    void move_location_cursor(int delta);
    // Puts the cursor on the current location.
    void reset_location_cursor();
    const Location* location_at_cursor() const;
    bool cursor_is_current() const;

private:
    void rebuild_choices();

    Location location_;
    bool has_location_{false};
    Forecast forecast_;
    bool from_cache_{false};
    std::time_t fetched_at_{0};
    FetchState fetch_state_{FetchState::Idle};
    std::string error_;
    std::size_t problem_index_{0};
    std::size_t detail_index_{0};
    std::vector<Location> choices_;
    std::size_t location_cursor_{0};
};

} // namespace model
