/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "forecast_model.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace model {
namespace {

std::size_t step(std::size_t index, int delta, std::size_t count, bool wrap) {
    if (count == 0) {
        return 0;
    }
    const long long size = static_cast<long long>(count);
    long long next = static_cast<long long>(index) + delta;
    if (wrap) {
        next = ((next % size) + size) % size;
    }
    else {
        next = std::clamp<long long>(next, 0, size - 1);
    }
    return static_cast<std::size_t>(next);
}

} // namespace

ForecastModel::ForecastModel() {
    open_picker();
}

bool ForecastModel::has_location() const {
    return has_location_;
}

const Location& ForecastModel::location() const {
    return location_;
}

bool ForecastModel::set_location(const Location& location) {
    // A different language is a different forecast too.
    const bool changed =
        !has_location_ || !same_location(location_, location) || location_.language != location.language;
    location_ = location;
    has_location_ = true;
    if (changed) {
        forecast_ = Forecast{};
        from_cache_ = false;
        fetched_at_ = 0;
        fetch_state_ = FetchState::Idle;
        error_.clear();
        problem_index_ = 0;
        detail_index_ = 0;
    }
    open_picker();
    return changed;
}

const Forecast& ForecastModel::forecast() const {
    return forecast_;
}

bool ForecastModel::has_forecast() const {
    return forecast_.valid;
}

bool ForecastModel::from_cache() const {
    return from_cache_;
}

std::time_t ForecastModel::fetched_at() const {
    return fetched_at_;
}

void ForecastModel::apply_forecast(Forecast forecast, std::time_t fetched_at, bool from_cache) {
    forecast_ = std::move(forecast);
    fetched_at_ = fetched_at;
    from_cache_ = from_cache;
    if (!from_cache) {
        fetch_state_ = FetchState::Idle;
        error_.clear();
    }
    problem_index_ = std::min(problem_index_, forecast_.problems.empty() ? 0 : forecast_.problems.size() - 1);
    const auto sections = detail_sections().size();
    detail_index_ = std::min(detail_index_, sections == 0 ? 0 : sections - 1);
}

FetchState ForecastModel::fetch_state() const {
    return fetch_state_;
}

const std::string& ForecastModel::error() const {
    return error_;
}

void ForecastModel::set_loading() {
    fetch_state_ = FetchState::Loading;
}

void ForecastModel::apply_error(std::string error) {
    fetch_state_ = FetchState::Error;
    error_ = std::move(error);
}

std::size_t ForecastModel::problem_index() const {
    return problem_index_;
}

const Problem* ForecastModel::selected_problem() const {
    return problem_index_ < forecast_.problems.size() ? &forecast_.problems[problem_index_] : nullptr;
}

void ForecastModel::select_problem(int delta) {
    problem_index_ = step(problem_index_, delta, forecast_.problems.size(), true);
}

std::vector<DetailSection> ForecastModel::detail_sections() const {
    std::vector<DetailSection> sections;
    if (!forecast_.valid) {
        return sections;
    }
    sections = forecast_.sections;

    std::string about = "Region: " + forecast_.title;
    if (!forecast_.owner.empty()) {
        about += "\nForecaster: " + forecast_.owner;
    }
    if (forecast_.issued != 0) {
        about += "\nIssued: " + format_local_time(forecast_.issued, "%a %b %d, %H:%M");
    }
    if (forecast_.valid_until != 0) {
        about += "\nValid until: " + format_local_time(forecast_.valid_until, "%a %b %d, %H:%M");
    }
    if (fetched_at_ != 0) {
        about += std::string(from_cache_ ? "\nSaved: " : "\nDownloaded: ") +
                 format_local_time(fetched_at_, "%a %b %d, %H:%M");
    }
    if (!forecast_.source.empty()) {
        about += "\n\nSource: " + forecast_.source;
    }
    if (!forecast_.link.empty()) {
        about += "\nFull forecast: " + forecast_.link;
    }
    sections.push_back({"About", about});
    return sections;
}

std::size_t ForecastModel::detail_index() const {
    return detail_index_;
}

void ForecastModel::select_detail(int delta) {
    detail_index_ = step(detail_index_, delta, detail_sections().size(), true);
}

void ForecastModel::open_picker() {
    show_countries();
}

ForecastModel::PickerStage ForecastModel::picker_stage() const {
    return picker_stage_;
}

const std::string& ForecastModel::picker_country() const {
    return picker_country_;
}

const std::vector<ForecastModel::PickerRow>& ForecastModel::picker_rows() const {
    return picker_rows_;
}

std::size_t ForecastModel::picker_cursor() const {
    return picker_cursor_;
}

void ForecastModel::picker_move(int delta) {
    picker_cursor_ = step(picker_cursor_, delta, picker_rows_.size(), false);
}

void ForecastModel::picker_jump(char letter) {
    const auto lower = [](char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    };
    const std::size_t count = picker_rows_.size();
    for (std::size_t offset = 1; offset <= count; ++offset) {
        const std::size_t index = (picker_cursor_ + offset) % count;
        const auto& text = picker_rows_[index].text;
        if (!text.empty() && lower(text.front()) == lower(letter)) {
            picker_cursor_ = index;
            return;
        }
    }
}

bool ForecastModel::picker_enter() {
    if (picker_cursor_ >= picker_rows_.size()) {
        return false;
    }
    switch (picker_stage_) {
        case PickerStage::Country:
            show_regions(known_countries()[picker_cursor_].code);
            return false;
        case PickerStage::Region:
            picked_ = picker_regions_[picker_cursor_];
            // Keep the saved language when re-picking the current region.
            if (has_location_ && same_location(picked_, location_) &&
                std::find(picked_.languages.begin(), picked_.languages.end(), location_.language) !=
                    picked_.languages.end()) {
                picked_.language = location_.language;
            }
            if (picked_.languages.size() > 1) {
                show_languages();
                return false;
            }
            return true;
        case PickerStage::Language:
            picked_.language = picked_.languages[picker_cursor_];
            return true;
    }
    return false;
}

bool ForecastModel::picker_back() {
    switch (picker_stage_) {
        case PickerStage::Language:
            show_regions(picker_country_);
            for (std::size_t i = 0; i < picker_regions_.size(); ++i) {
                if (same_location(picker_regions_[i], picked_)) {
                    picker_cursor_ = i;
                }
            }
            return true;
        case PickerStage::Region: {
            const std::string country = picker_country_;
            show_countries();
            const auto& countries = known_countries();
            for (std::size_t i = 0; i < countries.size(); ++i) {
                if (countries[i].code == country) {
                    picker_cursor_ = i;
                }
            }
            return true;
        }
        case PickerStage::Country:
        default:
            return false;
    }
}

const Location& ForecastModel::picked() const {
    return picked_;
}

void ForecastModel::show_countries() {
    picker_stage_ = PickerStage::Country;
    picker_country_.clear();
    picker_rows_.clear();
    picker_cursor_ = 0;
    const auto& countries = known_countries();
    for (std::size_t i = 0; i < countries.size(); ++i) {
        const bool current = has_location_ && countries[i].code == location_.country;
        picker_rows_.push_back({countries[i].name, current});
        if (current) {
            picker_cursor_ = i;
        }
    }
}

void ForecastModel::show_regions(const std::string& country) {
    picker_stage_ = PickerStage::Region;
    picker_country_ = country;
    picker_regions_ = locations_in(country);
    // A custom point from the config file is not in the table: list it first.
    if (has_location_ && location_.country == country && !find_known(location_)) {
        picker_regions_.insert(picker_regions_.begin(), location_);
    }
    picker_rows_.clear();
    picker_cursor_ = 0;
    for (std::size_t i = 0; i < picker_regions_.size(); ++i) {
        const bool current = has_location_ && same_location(picker_regions_[i], location_);
        picker_rows_.push_back({picker_regions_[i].name, current});
        if (current) {
            picker_cursor_ = i;
        }
    }
}

void ForecastModel::show_languages() {
    picker_stage_ = PickerStage::Language;
    picker_rows_.clear();
    picker_cursor_ = 0;
    const bool same_place = has_location_ && same_location(picked_, location_);
    for (std::size_t i = 0; i < picked_.languages.size(); ++i) {
        const auto& code = picked_.languages[i];
        picker_rows_.push_back({language_name(code), same_place && code == location_.language});
        if (code == picked_.language) {
            picker_cursor_ = i;
        }
    }
}

} // namespace model
