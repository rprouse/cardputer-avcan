/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "base_screen.h"

#include <array>

namespace screen {

// One avalanche problem at a time: an aspect/elevation rose plus its details and comment.
class ProblemsScreen : public BaseScreen {
public:
    ProblemsScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets);

private:
    static constexpr std::size_t kFieldCount = 5;

    struct Field {
        lv_obj_t* row{nullptr};
        lv_obj_t* key{nullptr};
        lv_obj_t* value{nullptr};
    };

    void build_content(lv_obj_t* content) override;
    void render();
    void scroll();
    static void refresh_cb(lv_observer_t* observer, lv_subject_t* subject);
    static void scroll_cb(lv_observer_t* observer, lv_subject_t* subject);
    static void draw_rose_cb(lv_event_t* event);

    lv_obj_t* title_label_{nullptr};
    lv_obj_t* position_label_{nullptr};
    lv_obj_t* rose_box_{nullptr};
    lv_obj_t* rose_{nullptr};
    std::array<lv_obj_t*, 4> compass_labels_{};
    lv_obj_t* details_{nullptr};
    std::array<Field, kFieldCount> fields_{};
    lv_obj_t* comment_label_{nullptr};
    lv_obj_t* message_label_{nullptr};
    std::size_t rendered_index_{static_cast<std::size_t>(-1)};
    bool ready_{false};
    bool scroll_ready_{false};
};

} // namespace screen
