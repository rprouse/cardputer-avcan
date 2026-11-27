/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "subjects.h"
#include "base_model.h"
#include "forecast_model.h"
#include "http_fetcher.h"

#include "lvgl.h"

#include <cstdint>
#include <string>

namespace viewmodel {

class BaseViewModel {
public:
    BaseViewModel();
    ~BaseViewModel();

    BaseViewModel(const BaseViewModel&) = delete;
    BaseViewModel& operator=(const BaseViewModel&) = delete;

    // Location name, or a prompt to choose one.
    lv_subject_t* title_subject();
    lv_subject_t* dark_mode_subject();
    lv_subject_t* current_page_subject();
    lv_subject_t* quit_requested_subject();
    // Bumped when the forecast, download state, freshness, or a page selection changes.
    lv_subject_t* forecast_revision_subject();
    // Bumped when the chosen location changes (for saving settings).
    lv_subject_t* location_revision_subject();
    // Bumped on every scroll request; read the direction from scroll_delta().
    lv_subject_t* scroll_request_subject();
    // True while a download is running.
    lv_subject_t* loading_subject();

    bool is_dark_mode() const;
    void set_dark_mode(bool enabled);
    void toggle_dark_mode();

    model::AppPage current_page() const;
    void show_page(model::AppPage page);
    // Opens the location list with the cursor on the current location.
    void show_location_page();
    void request_quit();

    // Forecast
    // Sets the location from saved settings, before start().
    void set_initial_location(const model::Location& location);
    // Shows the cached forecast (if any) and starts downloading. cache_path may be empty.
    void start(const std::string& cache_path);
    const model::ForecastModel& forecast() const;
    bool loading() const;
    void refresh();
    // One line for the Danger page: download state and when the forecast was fetched.
    std::string status_text() const;

    void select_problem(int delta);
    void select_detail(int delta);
    void scroll(int delta);
    int scroll_delta() const;
    // Location picker (country -> region -> language).
    void location_move(int delta);
    void location_jump(char letter);
    // Opens the next stage; after the last one, saves the location, downloads its forecast and
    // opens the Danger page.
    void location_enter();
    // Goes back one stage. Returns false at the country list.
    bool location_back();

private:
    void publish_page();
    void publish_forecast();
    void request_fetch();
    void poll();
    void apply_result(platform::FetchResult& result);
    void load_cache();
    void save_cache(const std::string& body, std::time_t fetched_at);
    std::string cache_key() const;
    static void poll_timer_cb(lv_timer_t* timer);

    model::BaseModel model_;
    model::ForecastModel forecast_model_;
    platform::HttpFetcher fetcher_;
    lv_timer_t* poll_timer_{nullptr};
    std::string cache_path_;
    uint32_t pending_request_{0};
    model::Location pending_location_;
    bool started_{false};
    bool fetch_due_{false};
    uint32_t next_fetch_tick_{0};
    int last_freshness_{-1};
    int scroll_delta_{0};

    reactive::StringSubject<48> title_subject_;
    reactive::BoolSubject dark_mode_subject_;
    reactive::IntSubject current_page_subject_;
    reactive::BoolSubject quit_requested_subject_;
    reactive::IntSubject forecast_revision_subject_;
    reactive::IntSubject location_revision_subject_;
    reactive::IntSubject scroll_request_subject_;
    reactive::BoolSubject loading_subject_;
};

} // namespace viewmodel
