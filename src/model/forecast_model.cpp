/*
 * SPDX-License-Identifier: MIT
 */

#include "forecast_model.h"

#include <algorithm>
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
    rebuild_choices();
}

bool ForecastModel::has_location() const {
    return has_location_;
}

const Location& ForecastModel::location() const {
    return location_;
}

bool ForecastModel::set_location(const Location& location) {
    const bool changed = !has_location_ || !same_location(location_, location);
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
    rebuild_choices();
    reset_location_cursor();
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
    const auto add = [&sections](const char* title, const std::string& text) {
        if (!text.empty()) {
            sections.push_back({title, text});
        }
    };

    add("Highlights", forecast_.highlights);
    std::string advice;
    for (const auto& item : forecast_.travel_advice) {
        if (!advice.empty()) {
            advice += "\n";
        }
        advice += "\xE2\x80\xA2 " + item;
    }
    add("Travel advice", advice);
    add("Avalanche summary", forecast_.avalanche_summary);
    add("Snowpack summary", forecast_.snowpack_summary);
    add("Weather summary", forecast_.weather_summary);
    add("Confidence", forecast_.confidence);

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
    about += "\n\nSource: Avalanche Canada (avalanche.ca)";
    add("About", about);
    return sections;
}

std::size_t ForecastModel::detail_index() const {
    return detail_index_;
}

void ForecastModel::select_detail(int delta) {
    detail_index_ = step(detail_index_, delta, detail_sections().size(), true);
}

const std::vector<Location>& ForecastModel::location_choices() const {
    return choices_;
}

std::size_t ForecastModel::location_cursor() const {
    return location_cursor_;
}

void ForecastModel::move_location_cursor(int delta) {
    location_cursor_ = step(location_cursor_, delta, choices_.size(), false);
}

void ForecastModel::reset_location_cursor() {
    location_cursor_ = 0;
    if (!has_location_) {
        return;
    }
    for (std::size_t i = 0; i < choices_.size(); ++i) {
        if (same_location(choices_[i], location_)) {
            location_cursor_ = i;
            return;
        }
    }
}

const Location* ForecastModel::location_at_cursor() const {
    return location_cursor_ < choices_.size() ? &choices_[location_cursor_] : nullptr;
}

bool ForecastModel::cursor_is_current() const {
    const auto* location = location_at_cursor();
    return has_location_ && location && same_location(*location, location_);
}

void ForecastModel::rebuild_choices() {
    choices_ = known_locations();
    if (!has_location_) {
        return;
    }
    const bool known = std::any_of(choices_.begin(), choices_.end(), [this](const Location& location) {
        return same_location(location, location_);
    });
    if (!known) {
        choices_.insert(choices_.begin(), location_);
    }
}

} // namespace model
