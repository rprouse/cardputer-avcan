/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "location_screen.h"

#include "asset_manager.h"
#include "bindings.h"
#include "theme.h"

#include <algorithm>
#include <string>

namespace screen {
namespace {

constexpr int32_t kPadX = 8;
constexpr int32_t kTitleY = 1;
constexpr int32_t kRowsTop = 18;
constexpr int32_t kRowHeight = 15;
constexpr int32_t kRowWidth = view::kScreenWidth - 2 * kPadX;
constexpr int32_t kMarkerWidth = 60;

const lv_font_t* font_or(const lv_font_t* font, const lv_font_t* fallback) {
    return font ? font : fallback;
}

} // namespace

LocationScreen::LocationScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void LocationScreen::build_content(lv_obj_t* content) {
    const auto* title_font = font_or(assets().load_standard_font(13), &lv_font_montserrat_14);
    const auto* small_font =
        font_or(assets().load_standard_font(11, app::StandardFontWeight::Regular), &lv_font_montserrat_12);
    const auto* row_font =
        font_or(assets().load_standard_font(12, app::StandardFontWeight::Regular), &lv_font_montserrat_12);

    title_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(title_label_, title_font, 0);
    lv_label_set_long_mode(title_label_, LV_LABEL_LONG_DOT);
    lv_obj_set_size(title_label_, 230, 16);
    lv_obj_set_pos(title_label_, kPadX, kTitleY);

    position_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(position_label_, small_font, 0);
    lv_obj_align(position_label_, LV_ALIGN_TOP_RIGHT, -kPadX, kTitleY + 2);

    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        row.background = lv_obj_create(content);
        lv_obj_remove_style_all(row.background);
        lv_obj_clear_flag(row.background, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(row.background, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(row.background, kRowWidth, kRowHeight);
        lv_obj_set_pos(row.background, kPadX, kRowsTop + static_cast<int32_t>(i) * kRowHeight);
        lv_obj_set_style_radius(row.background, 3, 0);

        row.name = lv_label_create(row.background);
        lv_obj_set_style_text_font(row.name, row_font, 0);
        lv_label_set_long_mode(row.name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(row.name, kRowWidth - kMarkerWidth - 8);
        lv_obj_align(row.name, LV_ALIGN_LEFT_MID, 4, 0);

        row.marker = lv_label_create(row.background);
        lv_obj_set_style_text_font(row.marker, small_font, 0);
        lv_obj_set_style_text_align(row.marker, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_width(row.marker, kMarkerWidth);
        lv_obj_align(row.marker, LV_ALIGN_RIGHT_MID, -4, 0);
    }

    ready_ = true;
    reactive::observe_obj(content, view_model().forecast_revision_subject(), refresh_cb, this);
    reactive::observe_obj(content, view_model().dark_mode_subject(), refresh_cb, this);
    render();
}

void LocationScreen::render() {
    const auto& fm = view_model().forecast();
    const auto colors = view::palette(view_model().is_dark_mode());
    const auto& rows = fm.picker_rows();
    const std::size_t cursor = fm.picker_cursor();

    std::string title;
    switch (fm.picker_stage()) {
        case model::ForecastModel::PickerStage::Country:
            title = fm.has_location() ? "Country" : "Choose your country";
            break;
        case model::ForecastModel::PickerStage::Region:
            title = model::country_name(fm.picker_country());
            break;
        case model::ForecastModel::PickerStage::Language:
            title = "Language: " + fm.picked().name;
            break;
    }
    lv_label_set_text(title_label_, title.c_str());
    lv_obj_set_style_text_color(title_label_, colors.primary, 0);
    lv_label_set_text_fmt(position_label_,
                          "%u / %u",
                          static_cast<unsigned>(cursor + 1),
                          static_cast<unsigned>(rows.size()));
    lv_obj_set_style_text_color(position_label_, colors.muted, 0);
    lv_obj_align(position_label_, LV_ALIGN_TOP_RIGHT, -kPadX, kTitleY + 2);

    // Keep the cursor roughly centred while scrolling.
    std::size_t top = cursor > kVisibleRows / 2 ? cursor - kVisibleRows / 2 : 0;
    top = rows.size() > kVisibleRows ? std::min(top, rows.size() - kVisibleRows) : 0;

    for (std::size_t i = 0; i < rows_.size(); ++i) {
        auto& row = rows_[i];
        const std::size_t index = top + i;
        if (index >= rows.size()) {
            lv_obj_add_flag(row.background, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(row.background, LV_OBJ_FLAG_HIDDEN);

        const auto& item = rows[index];
        const bool selected = index == cursor;
        lv_obj_set_style_bg_color(row.background, colors.primary, 0);
        lv_obj_set_style_bg_opa(row.background, selected ? LV_OPA_20 : LV_OPA_TRANSP, 0);

        lv_label_set_text(row.name, item.text.c_str());
        lv_obj_set_style_text_color(row.name, item.current ? colors.primary : colors.text, 0);

        lv_label_set_text(row.marker, item.current ? "current" : (selected ? "OK" : ""));
        lv_obj_set_style_text_color(row.marker, item.current ? colors.primary : colors.muted, 0);
    }
}

void LocationScreen::refresh_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);
    auto* screen = static_cast<LocationScreen*>(lv_observer_get_user_data(observer));
    if (screen && screen->ready_) {
        screen->render();
    }
}

} // namespace screen
