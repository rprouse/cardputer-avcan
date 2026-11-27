/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"
#include "forecast.h"

#include <array>

namespace screen {

// Danger ratings: one row per elevation band and one column per day, as the forecast provides
// (up to three of each).
class DangerScreen : public BaseScreen {
public:
    DangerScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    struct Cell {
        lv_obj_t* box{nullptr};
        lv_obj_t* label{nullptr};
    };

    void build_content(lv_obj_t* content) override;
    void render();
    static void refresh_cb(lv_observer_t* observer, lv_subject_t* subject);

    lv_obj_t* issued_label_{nullptr};
    lv_obj_t* status_label_{nullptr};
    lv_obj_t* grid_{nullptr};
    lv_obj_t* message_label_{nullptr};
    static constexpr std::size_t kMaxBands = 3;
    static constexpr std::size_t kMaxDays = 3;

    std::array<lv_obj_t*, kMaxDays> day_labels_{};
    std::array<lv_obj_t*, kMaxBands> band_labels_{};
    std::array<std::array<Cell, kMaxDays>, kMaxBands> cells_{};
};

} // namespace screen
