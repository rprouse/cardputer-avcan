/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

namespace screen {

// The forecast's text: highlights, travel advice, summaries, confidence, and an About section.
class DetailsScreen : public BaseScreen {
public:
    DetailsScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    void build_content(lv_obj_t* content) override;
    void render();
    static void refresh_cb(lv_observer_t* observer, lv_subject_t* subject);
    static void scroll_cb(lv_observer_t* observer, lv_subject_t* subject);

    lv_obj_t* title_label_{nullptr};
    lv_obj_t* position_label_{nullptr};
    lv_obj_t* body_{nullptr};
    lv_obj_t* text_label_{nullptr};
    std::size_t rendered_index_{static_cast<std::size_t>(-1)};
    bool ready_{false};
    bool scroll_ready_{false};
};

} // namespace screen
