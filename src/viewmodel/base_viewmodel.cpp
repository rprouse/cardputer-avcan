/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "base_viewmodel.h"

#include "forecast_provider.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <utility>

namespace viewmodel {
namespace {

constexpr uint32_t kPollIntervalMs = 250;
// Forecasts are published once a day (around 16:00 Pacific); hourly checks pick that up soon
// enough without hammering the API.
constexpr uint32_t kRefreshIntervalMs = 60U * 60U * 1000U;
constexpr uint32_t kRetryIntervalMs = 2U * 60U * 1000U;

constexpr const char* kNoLocationTitle = "Choose a location";

int page_to_int(model::AppPage page) {
    return static_cast<int>(page);
}

std::string format_coordinates(const model::Location& location) {
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%.4f,%.4f", location.latitude, location.longitude);
    return buffer;
}

} // namespace

BaseViewModel::BaseViewModel()
    : title_subject_(kNoLocationTitle),
      dark_mode_subject_(model_.dark_mode()),
      current_page_subject_(page_to_int(model_.current_page())),
      quit_requested_subject_(false),
      forecast_revision_subject_(0),
      location_revision_subject_(0),
      scroll_request_subject_(0),
      loading_subject_(false) {}

BaseViewModel::~BaseViewModel() {
    if (poll_timer_) {
        lv_timer_delete(poll_timer_);
        poll_timer_ = nullptr;
    }
}

lv_subject_t* BaseViewModel::title_subject() {
    return title_subject_.native();
}

lv_subject_t* BaseViewModel::dark_mode_subject() {
    return dark_mode_subject_.native();
}

lv_subject_t* BaseViewModel::current_page_subject() {
    return current_page_subject_.native();
}

lv_subject_t* BaseViewModel::quit_requested_subject() {
    return quit_requested_subject_.native();
}

lv_subject_t* BaseViewModel::forecast_revision_subject() {
    return forecast_revision_subject_.native();
}

lv_subject_t* BaseViewModel::location_revision_subject() {
    return location_revision_subject_.native();
}

lv_subject_t* BaseViewModel::scroll_request_subject() {
    return scroll_request_subject_.native();
}

lv_subject_t* BaseViewModel::loading_subject() {
    return loading_subject_.native();
}

bool BaseViewModel::is_dark_mode() const {
    return model_.dark_mode();
}

void BaseViewModel::set_dark_mode(bool enabled) {
    model_.set_dark_mode(enabled);
    dark_mode_subject_.set(model_.dark_mode());
}

void BaseViewModel::toggle_dark_mode() {
    model_.toggle_dark_mode();
    dark_mode_subject_.set(model_.dark_mode());
}

model::AppPage BaseViewModel::current_page() const {
    return model_.current_page();
}

void BaseViewModel::show_page(model::AppPage page) {
    if (page == model::AppPage::Location) {
        forecast_model_.reset_location_cursor();
    }
    model_.set_current_page(page);
    publish_page();
}

void BaseViewModel::show_location_page() {
    show_page(model::AppPage::Location);
}

void BaseViewModel::request_quit() {
    quit_requested_subject_.set(true);
}

void BaseViewModel::set_initial_location(const model::Location& location) {
    forecast_model_.set_location(location);
    title_subject_.set(location.name.c_str());
}

void BaseViewModel::start(const std::string& cache_path) {
    if (started_) {
        return;
    }
    started_ = true;
    cache_path_ = cache_path;

    if (forecast_model_.has_location()) {
        load_cache();
        request_fetch();
    }
    else {
        show_location_page();
    }
    poll_timer_ = lv_timer_create(poll_timer_cb, kPollIntervalMs, this);
    publish_forecast();
}

const model::ForecastModel& BaseViewModel::forecast() const {
    return forecast_model_;
}

bool BaseViewModel::loading() const {
    return forecast_model_.fetch_state() == model::FetchState::Loading;
}

void BaseViewModel::refresh() {
    request_fetch();
}

std::string BaseViewModel::status_text() const {
    const auto& fm = forecast_model_;
    if (!fm.has_location()) {
        return kNoLocationTitle;
    }
    switch (fm.fetch_state()) {
        case model::FetchState::Loading:
            return fm.has_forecast() ? "Updating..." : "Downloading forecast...";
        case model::FetchState::Error:
            if (!fm.has_forecast()) {
                return ""; // the Danger page shows the error in full
            }
            return fm.from_cache() ? "Offline, saved " + model::format_local_time(fm.fetched_at(), "%a %H:%M")
                                   : "Update failed";
        case model::FetchState::Idle:
        default:
            break;
    }
    if (!fm.has_forecast()) {
        return "";
    }
    return fm.from_cache() ? "Saved " + model::format_local_time(fm.fetched_at(), "%a %H:%M")
                           : "Updated " + model::format_local_time(fm.fetched_at(), "%H:%M");
}

void BaseViewModel::select_problem(int delta) {
    forecast_model_.select_problem(delta);
    publish_forecast();
}

void BaseViewModel::select_detail(int delta) {
    forecast_model_.select_detail(delta);
    publish_forecast();
}

void BaseViewModel::scroll(int delta) {
    scroll_delta_ = delta;
    scroll_request_subject_.set(scroll_request_subject_.value() + 1);
}

int BaseViewModel::scroll_delta() const {
    return scroll_delta_;
}

void BaseViewModel::move_location_cursor(int delta) {
    forecast_model_.move_location_cursor(delta);
    publish_forecast();
}

void BaseViewModel::choose_location_at_cursor() {
    const auto* chosen = forecast_model_.location_at_cursor();
    if (!chosen) {
        return;
    }
    const model::Location location = *chosen;
    const bool changed = forecast_model_.set_location(location);
    title_subject_.set(location.name.c_str());
    if (changed) {
        location_revision_subject_.set(location_revision_subject_.value() + 1);
        load_cache();
        request_fetch();
    }
    show_page(model::AppPage::Danger);
    publish_forecast();
}

void BaseViewModel::publish_page() {
    current_page_subject_.set(page_to_int(model_.current_page()));
}

void BaseViewModel::publish_forecast() {
    forecast_revision_subject_.set(forecast_revision_subject_.value() + 1);
    const bool is_loading = loading();
    if (loading_subject_.value() != is_loading) {
        loading_subject_.set(is_loading);
    }
}

void BaseViewModel::request_fetch() {
    if (!forecast_model_.has_location()) {
        return;
    }
    const auto& location = forecast_model_.location();
    pending_request_ = fetcher_.request(model::provider_for(location).urls(location, std::time(nullptr)));
    pending_location_ = location;
    fetch_due_ = false;
    forecast_model_.set_loading();
    publish_forecast();
}

void BaseViewModel::poll() {
    platform::HttpResult result;
    if (fetcher_.take_result(result)) {
        apply_result(result);
    }

    if (fetch_due_ && !loading() && lv_tick_get() - next_fetch_tick_ < 0x80000000U) {
        request_fetch();
    }

    // Re-render when the forecast goes out of date (or the clock gets set).
    const int freshness =
        static_cast<int>(model::forecast_freshness(forecast_model_.forecast(), std::time(nullptr)));
    if (freshness != last_freshness_) {
        last_freshness_ = freshness;
        publish_forecast();
    }
}

void BaseViewModel::apply_result(platform::HttpResult& result) {
    if (result.request_id != pending_request_ ||
        !model::same_location(pending_location_, forecast_model_.location())) {
        return; // superseded by a newer request
    }
    pending_request_ = 0;

    uint32_t retry_ms = kRetryIntervalMs;
    if (result.ok) {
        model::Forecast forecast;
        std::string error;
        const auto& location = forecast_model_.location();
        if (model::provider_for(location).parse(result.body, location, forecast, error)) {
            const std::time_t now = std::time(nullptr);
            forecast_model_.apply_forecast(std::move(forecast), now, false);
            save_cache(result.body, now);
            retry_ms = kRefreshIntervalMs;
        }
        else {
            forecast_model_.apply_error(error);
            // A point outside every region won't start working in two minutes.
            retry_ms = kRefreshIntervalMs;
        }
    }
    else {
        forecast_model_.apply_error(result.error.empty() ? "Download failed" : result.error);
    }

    fetch_due_ = true;
    next_fetch_tick_ = lv_tick_get() + retry_ms;
    publish_forecast();
}

std::string BaseViewModel::cache_key() const {
    const auto& location = forecast_model_.location();
    return std::string(model::provider_for(location).id()) + ":" + format_coordinates(location);
}

void BaseViewModel::load_cache() {
    if (cache_path_.empty() || !forecast_model_.has_location()) {
        return;
    }
    std::string content;
    if (!platform::read_text_file(cache_path_, content)) {
        return;
    }
    // First line: "<provider>:<location key> <fetched epoch>", then the API response.
    const auto newline = content.find('\n');
    if (newline == std::string::npos) {
        return;
    }
    const std::string header = content.substr(0, newline);
    const auto space = header.find(' ');
    if (space == std::string::npos || header.substr(0, space) != cache_key()) {
        return;
    }
    const auto fetched_at = static_cast<std::time_t>(std::strtoll(header.c_str() + space + 1, nullptr, 10));

    model::Forecast forecast;
    std::string error;
    const auto& location = forecast_model_.location();
    if (model::provider_for(location).parse(content.substr(newline + 1), location, forecast, error)) {
        forecast_model_.apply_forecast(std::move(forecast), fetched_at, true);
    }
}

void BaseViewModel::save_cache(const std::string& body, std::time_t fetched_at) {
    if (cache_path_.empty()) {
        return;
    }
    const std::string content = cache_key() + " " + std::to_string(static_cast<long long>(fetched_at)) + "\n" + body;
    std::string error;
    platform::write_text_file(cache_path_, content, error);
}

void BaseViewModel::poll_timer_cb(lv_timer_t* timer) {
    auto* self = static_cast<BaseViewModel*>(lv_timer_get_user_data(timer));
    if (self) {
        self->poll();
    }
}

} // namespace viewmodel
