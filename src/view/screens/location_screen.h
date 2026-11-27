/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

#include <array>

namespace screen {

// Picks the forecast location from a list of places across Canada.
class LocationScreen : public BaseScreen {
public:
    LocationScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    static constexpr std::size_t kVisibleRows = 6;

    struct Row {
        lv_obj_t* background{nullptr};
        lv_obj_t* name{nullptr};
        lv_obj_t* marker{nullptr};
    };

    void build_content(lv_obj_t* content) override;
    void render();
    static void refresh_cb(lv_observer_t* observer, lv_subject_t* subject);

    lv_obj_t* title_label_{nullptr};
    lv_obj_t* position_label_{nullptr};
    std::array<Row, kVisibleRows> rows_{};
    bool ready_{false};
};

} // namespace screen
