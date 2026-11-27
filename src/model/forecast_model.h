/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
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

    // Details page: the forecast's sections plus an About section.
    std::vector<DetailSection> detail_sections() const;
    std::size_t detail_index() const;
    void select_detail(int delta);

    // Location page: a picker that goes country -> region -> language (the language step is
    // skipped when there's only one).
    enum class PickerStage {
        Country,
        Region,
        Language,
    };
    struct PickerRow {
        std::string text;
        bool current{false}; // the saved location's country / region / language
    };

    // Starts at the country list with the cursor on the current country.
    void open_picker();
    PickerStage picker_stage() const;
    // Country being browsed (Region and Language stages), e.g. "CH".
    const std::string& picker_country() const;
    const std::vector<PickerRow>& picker_rows() const;
    std::size_t picker_cursor() const;
    void picker_move(int delta);
    // Moves to the next row starting with `letter` (wrapping); does nothing when none does.
    void picker_jump(char letter);
    // Opens the row under the cursor. Returns true when a location is fully chosen; it is then
    // available from picked().
    bool picker_enter();
    // Goes back one stage. Returns false at the country list (nothing left to go back to).
    bool picker_back();
    const Location& picked() const;

private:
    void show_countries();
    void show_regions(const std::string& country);
    void show_languages();

    Location location_;
    bool has_location_{false};
    Forecast forecast_;
    bool from_cache_{false};
    std::time_t fetched_at_{0};
    FetchState fetch_state_{FetchState::Idle};
    std::string error_;
    std::size_t problem_index_{0};
    std::size_t detail_index_{0};

    PickerStage picker_stage_{PickerStage::Country};
    std::string picker_country_;
    std::vector<Location> picker_regions_;
    Location picked_;
    std::vector<PickerRow> picker_rows_;
    std::size_t picker_cursor_{0};
};

} // namespace model
