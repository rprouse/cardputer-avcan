/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "problems_screen.h"

#include "asset_manager.h"
#include "bindings.h"
#include "theme.h"

#include <string>

namespace screen {
namespace {

constexpr int32_t kPadX = 8;
constexpr int32_t kTitleY = 1;
constexpr int32_t kBodyY = 18;
constexpr int32_t kRoseBoxSize = 90;
constexpr int32_t kLetterSpace = 11; // room around the rose for N/E/S/W
constexpr int32_t kDetailsX = 100;
constexpr int32_t kDetailsWidth = view::kScreenWidth - kDetailsX - 4;
constexpr int32_t kKeyWidth = 72; // fits "Likelihood" and "Frequency"
constexpr int32_t kScrollStep = 40;

const lv_font_t* font_or(const lv_font_t* font, const lv_font_t* fallback) {
    return font ? font : fallback;
}

void set_hidden(lv_obj_t* obj, bool hidden) {
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
    else {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

lv_obj_t* plain_obj(lv_obj_t* parent) {
    auto* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

int normalize_angle(int angle) {
    return ((angle % 360) + 360) % 360;
}

} // namespace

ProblemsScreen::ProblemsScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void ProblemsScreen::build_content(lv_obj_t* content) {
    const auto* title_font = font_or(assets().load_standard_font(13), &lv_font_montserrat_14);
    const auto* small_font =
        font_or(assets().load_standard_font(11, app::StandardFontWeight::Regular), &lv_font_montserrat_12);
    const auto* value_font = font_or(assets().load_standard_font(11), &lv_font_montserrat_12);
    const auto* letter_font = font_or(assets().load_standard_font(10), &lv_font_montserrat_10);

    title_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(title_label_, title_font, 0);
    lv_label_set_long_mode(title_label_, LV_LABEL_LONG_DOT);
    lv_obj_set_size(title_label_, 250, 16);
    lv_obj_set_pos(title_label_, kPadX, kTitleY);

    position_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(position_label_, small_font, 0);
    lv_obj_align(position_label_, LV_ALIGN_TOP_RIGHT, -kPadX, kTitleY + 2);

    // Aspect/elevation rose: 8 aspects around, alpine in the centre, below treeline outside.
    rose_box_ = plain_obj(content);
    lv_obj_set_size(rose_box_, kRoseBoxSize, kRoseBoxSize);
    lv_obj_set_pos(rose_box_, 4, kBodyY);

    rose_ = plain_obj(rose_box_);
    lv_obj_set_size(rose_, kRoseBoxSize - 2 * kLetterSpace, kRoseBoxSize - 2 * kLetterSpace);
    lv_obj_center(rose_);
    lv_obj_add_event_cb(rose_, draw_rose_cb, LV_EVENT_DRAW_MAIN, this);

    struct Letter {
        const char* text;
        lv_align_t align;
    };
    static const Letter kLetters[] = {
        {"N", LV_ALIGN_TOP_MID},
        {"E", LV_ALIGN_RIGHT_MID},
        {"S", LV_ALIGN_BOTTOM_MID},
        {"W", LV_ALIGN_LEFT_MID},
    };
    for (std::size_t i = 0; i < compass_labels_.size(); ++i) {
        auto* label = lv_label_create(rose_box_);
        lv_obj_set_style_text_font(label, letter_font, 0);
        lv_label_set_text(label, kLetters[i].text);
        lv_obj_align(label, kLetters[i].align, 0, 0);
        compass_labels_[i] = label;
    }

    // Scrollable details: key/value rows, then the forecaster's comment.
    details_ = lv_obj_create(content);
    lv_obj_remove_style_all(details_);
    lv_obj_set_size(details_, kDetailsWidth, view::kScreenHeight - view::kTitleBarHeight - view::kNavBarHeight - kBodyY);
    lv_obj_set_pos(details_, kDetailsX, kBodyY);
    lv_obj_set_flex_flow(details_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(details_, 1, 0);
    lv_obj_set_style_pad_right(details_, 6, 0);
    lv_obj_set_scroll_dir(details_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(details_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_clear_flag(details_, LV_OBJ_FLAG_CLICKABLE);

    for (std::size_t i = 0; i < fields_.size(); ++i) {
        auto& field = fields_[i];
        field.row = plain_obj(details_);
        lv_obj_set_size(field.row, LV_PCT(100), LV_SIZE_CONTENT);

        field.key = lv_label_create(field.row);
        lv_obj_set_style_text_font(field.key, small_font, 0);
        lv_obj_set_width(field.key, kKeyWidth);
        lv_obj_set_pos(field.key, 0, 0);

        field.value = lv_label_create(field.row);
        lv_obj_set_style_text_font(field.value, value_font, 0);
        lv_label_set_long_mode(field.value, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(field.value, kDetailsWidth - 6 - kKeyWidth);
        lv_obj_set_pos(field.value, kKeyWidth, 0);
    }

    comment_label_ = lv_label_create(details_);
    lv_obj_set_style_text_font(comment_label_, small_font, 0);
    lv_label_set_long_mode(comment_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(comment_label_, LV_PCT(100));
    lv_obj_set_style_pad_top(comment_label_, 4, 0);

    message_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(message_label_, small_font, 0);
    lv_obj_set_style_text_align(message_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(message_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(message_label_, view::kScreenWidth - 4 * kPadX);
    lv_obj_align(message_label_, LV_ALIGN_TOP_MID, 0, 40);

    ready_ = true;
    reactive::observe_obj(content, view_model().forecast_revision_subject(), refresh_cb, this);
    reactive::observe_obj(content, view_model().dark_mode_subject(), refresh_cb, this);
    reactive::observe_obj(content, view_model().scroll_request_subject(), scroll_cb, this);
    scroll_ready_ = true;
    render();
}

void ProblemsScreen::render() {
    const auto& fm = view_model().forecast();
    const auto colors = view::palette(view_model().is_dark_mode());
    const auto* problem = fm.selected_problem();
    const auto count = fm.forecast().problems.size();

    lv_obj_set_style_text_color(position_label_, colors.muted, 0);
    lv_obj_set_style_text_color(title_label_, colors.primary, 0);

    if (!problem) {
        lv_label_set_text(title_label_, "Avalanche problems");
        lv_label_set_text(position_label_, "");
        set_hidden(rose_box_, true);
        set_hidden(details_, true);
        set_hidden(message_label_, false);
        const char* message = !fm.has_forecast() ? "No forecast yet. See the danger page for the download status."
                                                 : "No avalanche problems are listed in this forecast.";
        lv_label_set_text(message_label_, message);
        lv_obj_set_style_text_color(message_label_, colors.text, 0);
        return;
    }
    set_hidden(rose_box_, false);
    set_hidden(details_, false);
    set_hidden(message_label_, true);

    lv_label_set_text(title_label_, problem->type.empty() ? "Problem" : problem->type.c_str());
    lv_label_set_text_fmt(position_label_,
                          "%u / %u",
                          static_cast<unsigned>(fm.problem_index() + 1),
                          static_cast<unsigned>(count));
    lv_obj_align(position_label_, LV_ALIGN_TOP_RIGHT, -kPadX, kTitleY + 2);

    // Fill rows with the non-empty fields, in order.
    std::size_t next = 0;
    for (const auto& item : problem->fields) {
        if (item.value.empty() || next >= fields_.size()) {
            continue;
        }
        auto& field = fields_[next++];
        lv_label_set_text(field.key, item.label.c_str());
        lv_label_set_text(field.value, item.value.c_str());
    }
    for (std::size_t i = 0; i < fields_.size(); ++i) {
        auto& field = fields_[i];
        set_hidden(field.row, i >= next);
        lv_obj_set_style_text_color(field.key, colors.muted, 0);
        lv_obj_set_style_text_color(field.value, colors.text, 0);
    }
    lv_label_set_text(comment_label_, problem->comment.c_str());
    lv_obj_set_style_text_color(comment_label_, colors.text, 0);

    for (auto* label : compass_labels_) {
        lv_obj_set_style_text_color(label, colors.muted, 0);
    }
    lv_obj_invalidate(rose_);

    if (rendered_index_ != fm.problem_index()) {
        rendered_index_ = fm.problem_index();
        lv_obj_scroll_to_y(details_, 0, LV_ANIM_OFF);
    }
}

void ProblemsScreen::scroll() {
    if (!lv_obj_has_flag(details_, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_scroll_by_bounded(details_, 0, -view_model().scroll_delta() * kScrollStep, LV_ANIM_ON);
    }
}

void ProblemsScreen::draw_rose_cb(lv_event_t* event) {
    auto* screen = static_cast<ProblemsScreen*>(lv_event_get_user_data(event));
    if (!screen) {
        return;
    }
    const auto* problem = screen->view_model().forecast().selected_problem();
    if (!problem) {
        return;
    }
    const auto colors = view::palette(screen->view_model().is_dark_mode());

    auto* obj = static_cast<lv_obj_t*>(lv_event_get_current_target(event));
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    const int32_t radius = lv_area_get_width(&area) / 2;
    const auto rings = static_cast<int32_t>(problem->ring_masks.size());
    if (rings == 0) {
        return;
    }
    const int32_t ring = radius / rings;

    lv_draw_arc_dsc_t dsc;
    lv_draw_arc_dsc_init(&dsc);
    dsc.center.x = area.x1 + radius;
    dsc.center.y = area.y1 + radius;
    dsc.rounded = 0;

    for (int32_t band = 0; band < rings; ++band) {
        const uint8_t bits = problem->ring_masks[band];
        // The centre (highest band) is a full pie; the outer rings leave a 1 px gap inside them.
        dsc.radius = static_cast<uint16_t>(ring * (band + 1));
        dsc.width = band == 0 ? ring : ring - 1;
        for (int aspect = 0; aspect < model::kAspectCount; ++aspect) {
            // LVGL angles: 0 = east, clockwise. North (aspect 0) is at 270.
            const int centre = 270 + 45 * aspect;
            dsc.start_angle = normalize_angle(centre - 21);
            dsc.end_angle = normalize_angle(centre + 21);
            dsc.color = (bits >> aspect) & 1 ? colors.info : colors.border;
            lv_draw_arc(layer, &dsc);
        }
    }
}

void ProblemsScreen::refresh_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);
    auto* screen = static_cast<ProblemsScreen*>(lv_observer_get_user_data(observer));
    if (screen && screen->ready_) {
        screen->render();
    }
}

void ProblemsScreen::scroll_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);
    auto* screen = static_cast<ProblemsScreen*>(lv_observer_get_user_data(observer));
    // The observer also fires once when it is added; ignore that.
    if (screen && screen->scroll_ready_) {
        screen->scroll();
    }
}

} // namespace screen
