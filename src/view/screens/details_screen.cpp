/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "details_screen.h"

#include "asset_manager.h"
#include "bindings.h"
#include "theme.h"

namespace screen {
namespace {

constexpr int32_t kPadX = 8;
constexpr int32_t kTitleY = 1;
constexpr int32_t kBodyY = 18;
constexpr int32_t kScrollStep = 56;

const lv_font_t* font_or(const lv_font_t* font, const lv_font_t* fallback) {
    return font ? font : fallback;
}

} // namespace

DetailsScreen::DetailsScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void DetailsScreen::build_content(lv_obj_t* content) {
    const auto* title_font = font_or(assets().load_standard_font(13), &lv_font_montserrat_14);
    const auto* small_font =
        font_or(assets().load_standard_font(11, app::StandardFontWeight::Regular), &lv_font_montserrat_12);
    const auto* text_font =
        font_or(assets().load_standard_font(12, app::StandardFontWeight::Regular), &lv_font_montserrat_12);

    title_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(title_label_, title_font, 0);
    lv_label_set_long_mode(title_label_, LV_LABEL_LONG_DOT);
    lv_obj_set_size(title_label_, 240, 16);
    lv_obj_set_pos(title_label_, kPadX, kTitleY);

    position_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(position_label_, small_font, 0);
    lv_obj_align(position_label_, LV_ALIGN_TOP_RIGHT, -kPadX, kTitleY + 2);

    body_ = lv_obj_create(content);
    lv_obj_remove_style_all(body_);
    lv_obj_set_size(body_,
                    view::kScreenWidth - kPadX - 2,
                    view::kScreenHeight - view::kTitleBarHeight - view::kNavBarHeight - kBodyY);
    lv_obj_set_pos(body_, kPadX, kBodyY);
    lv_obj_set_style_pad_right(body_, 8, 0);
    lv_obj_set_style_pad_bottom(body_, 4, 0);
    lv_obj_set_scroll_dir(body_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(body_, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_clear_flag(body_, LV_OBJ_FLAG_CLICKABLE);

    text_label_ = lv_label_create(body_);
    lv_obj_set_style_text_font(text_label_, text_font, 0);
    lv_label_set_long_mode(text_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(text_label_, LV_PCT(100));

    ready_ = true;
    reactive::observe_obj(content, view_model().forecast_revision_subject(), refresh_cb, this);
    reactive::observe_obj(content, view_model().dark_mode_subject(), refresh_cb, this);
    reactive::observe_obj(content, view_model().scroll_request_subject(), scroll_cb, this);
    scroll_ready_ = true;
    render();
}

void DetailsScreen::render() {
    const auto& fm = view_model().forecast();
    const auto colors = view::palette(view_model().is_dark_mode());
    const auto sections = fm.detail_sections();

    lv_obj_set_style_text_color(title_label_, colors.primary, 0);
    lv_obj_set_style_text_color(position_label_, colors.muted, 0);
    lv_obj_set_style_text_color(text_label_, colors.text, 0);

    if (sections.empty()) {
        lv_label_set_text(title_label_, "Details");
        lv_label_set_text(position_label_, "");
        lv_label_set_text(text_label_, "No forecast yet. See the danger page for the download status.");
        return;
    }

    const std::size_t index = fm.detail_index() < sections.size() ? fm.detail_index() : 0;
    const auto& section = sections[index];
    lv_label_set_text(title_label_, section.title.c_str());
    lv_label_set_text_fmt(position_label_,
                          "%u / %u",
                          static_cast<unsigned>(index + 1),
                          static_cast<unsigned>(sections.size()));
    lv_obj_align(position_label_, LV_ALIGN_TOP_RIGHT, -kPadX, kTitleY + 2);
    lv_label_set_text(text_label_, section.text.c_str());

    if (rendered_index_ != index) {
        rendered_index_ = index;
        lv_obj_scroll_to_y(body_, 0, LV_ANIM_OFF);
    }
}

void DetailsScreen::refresh_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);
    auto* screen = static_cast<DetailsScreen*>(lv_observer_get_user_data(observer));
    if (screen && screen->ready_) {
        screen->render();
    }
}

void DetailsScreen::scroll_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);
    auto* screen = static_cast<DetailsScreen*>(lv_observer_get_user_data(observer));
    // The observer also fires once when it is added; ignore that.
    if (screen && screen->scroll_ready_) {
        lv_obj_scroll_by_bounded(screen->body_, 0, -screen->view_model().scroll_delta() * kScrollStep, LV_ANIM_ON);
    }
}

} // namespace screen
