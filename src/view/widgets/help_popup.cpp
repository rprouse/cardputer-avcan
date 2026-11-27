/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "help_popup.h"

#include "asset_manager.h"
#include "base_viewmodel.h"
#include "theme.h"

#include <array>
#include <cstddef>

namespace view::widgets {
namespace {

struct HelpRow {
    const char* key;
    const char* action;
};

constexpr std::array<HelpRow, 5> kDangerRows = {{
    {"4 / 5 / 6", "Danger / problems / details"},
    {"7", "Choose location"},
    {"8 / T", "Light / dark theme"},
    {"R", "Download now"},
    {"HOLD ESC", "Exit"},
}};

constexpr std::array<HelpRow, 5> kProblemRows = {{
    {"LEFT / RIGHT", "Previous / next problem"},
    {"UP / DOWN", "Scroll"},
    {"4 / 6 / 7", "Danger / details / location"},
    {"R", "Download now"},
    {"ESC", "Back to danger"},
}};

constexpr std::array<HelpRow, 5> kDetailRows = {{
    {"LEFT / RIGHT", "Previous / next section"},
    {"UP / DOWN", "Scroll"},
    {"4 / 5 / 7", "Danger / problems / location"},
    {"R", "Download now"},
    {"ESC", "Back to danger"},
}};

constexpr std::array<HelpRow, 5> kLocationRows = {{
    {"FN+UP / DOWN", "Move"},
    {"FN+LEFT / RIGHT", "Page up / down"},
    {"A-Z", "Jump to a letter"},
    {"OK", "Country > region > language"},
    {"ESC", "Back a step (or cancel)"},
}};

// Shown under the keys on every page; UP / DOWN scroll to it.
struct HelpSection {
    const char* heading;
    const char* text;
};

constexpr std::array<HelpSection, 2> kSections = {{
    {"Forecast data",
     "Avalanche Canada (avalanche.ca). US avalanche centers via avalanche.org. "
     "European Avalanche Warning Services (EAWS) bulletins via avalanche.report. "
     "Forecasts are the work of these organizations and are shown with credit to them."},
    {"Disclaimer",
     "This app is not affiliated with or endorsed by any avalanche organization. "
     "Forecasts may be late, incomplete or shortened to fit this screen. Always read "
     "the full official forecast and get avalanche training before entering avalanche "
     "terrain. Use at your own risk."},
}};

constexpr int kScrollStep = 30;

struct HelpPage {
    const HelpRow* rows;
    std::size_t count;
    const char* badge;
};

HelpPage help_page(model::AppPage page) {
    switch (page) {
        case model::AppPage::Problems:
            return {kProblemRows.data(), kProblemRows.size(), "PROBLEMS"};
        case model::AppPage::Details:
            return {kDetailRows.data(), kDetailRows.size(), "DETAILS"};
        case model::AppPage::Location:
            return {kLocationRows.data(), kLocationRows.size(), "LOCATION"};
        case model::AppPage::Danger:
        default:
            return {kDangerRows.data(), kDangerRows.size(), "DANGER"};
    }
}

} // namespace

HelpPopup::HelpPopup(lv_obj_t* parent,
                     viewmodel::BaseViewModel& view_model,
                     app::AssetManager& assets)
    : BaseWidgets(parent), view_model_(view_model), assets_(assets) {}

void HelpPopup::build() {
    if (core_obj_ || !parent_) {
        return;
    }

    core_obj_ = lv_obj_create(parent_);
    lv_obj_remove_style_all(core_obj_);
    lv_obj_set_size(core_obj_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(core_obj_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(core_obj_, LV_OPA_50, 0);
    lv_obj_add_flag(core_obj_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(core_obj_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(core_obj_, backdrop_clicked_cb, LV_EVENT_CLICKED, this);

    panel_ = lv_obj_create(core_obj_);
    lv_obj_remove_style_all(panel_);
    lv_obj_set_size(panel_, 292, 146);
    lv_obj_center(panel_);
    lv_obj_set_style_radius(panel_, 6, 0);
    lv_obj_set_style_bg_opa(panel_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(panel_, 1, 0);
    lv_obj_set_style_shadow_width(panel_, 14, 0);
    lv_obj_set_style_shadow_opa(panel_, LV_OPA_20, 0);
    lv_obj_set_style_pad_all(panel_, 0, 0);
    lv_obj_clear_flag(panel_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_CLICKABLE);

    title_ = lv_label_create(panel_);
    lv_label_set_text(title_, "Keyboard help");
    auto* title_font = assets_.load_standard_font(15);
    lv_obj_set_style_text_font(title_, title_font ? title_font : &lv_font_montserrat_14, 0);
    lv_obj_align(title_, LV_ALIGN_TOP_LEFT, 12, 9);

    page_badge_ = lv_label_create(panel_);
    auto* badge_font = assets_.load_standard_font(11);
    lv_obj_set_style_text_font(page_badge_, badge_font ? badge_font : &lv_font_montserrat_12, 0);
    lv_obj_set_style_radius(page_badge_, 3, 0);
    lv_obj_set_style_pad_hor(page_badge_, 6, 0);
    lv_obj_set_style_pad_ver(page_badge_, 2, 0);
    lv_obj_align(page_badge_, LV_ALIGN_TOP_RIGHT, -10, 7);

    content_ = lv_obj_create(panel_);
    auto* rows = content_;
    lv_obj_remove_style_all(rows);
    lv_obj_set_size(rows, 276, 86);
    lv_obj_align(rows, LV_ALIGN_TOP_LEFT, 12, 33);
    lv_obj_set_style_pad_right(rows, 8, 0); // room for the scrollbar
    lv_obj_set_flex_flow(rows, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(rows, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(rows, 0, 0);
    lv_obj_set_scroll_dir(rows, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(rows, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(rows, 2, LV_PART_SCROLLBAR);

    auto* key_font = assets_.load_standard_font(11);
    auto* action_font = assets_.load_standard_font(12, app::StandardFontWeight::Regular);
    for (auto& widgets : rows_) {
        widgets.row = lv_obj_create(rows);
        lv_obj_remove_style_all(widgets.row);
        lv_obj_set_size(widgets.row, LV_PCT(100), 15);
        lv_obj_clear_flag(widgets.row, LV_OBJ_FLAG_SCROLLABLE);

        widgets.key = lv_label_create(widgets.row);
        lv_obj_set_width(widgets.key, 98);
        lv_obj_set_style_text_font(widgets.key, key_font ? key_font : &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_align(widgets.key, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_align(widgets.key, LV_ALIGN_LEFT_MID, 0, 0);

        widgets.action = lv_label_create(widgets.row);
        lv_obj_set_width(widgets.action, 168);
        lv_obj_set_style_text_font(widgets.action,
                                   action_font ? action_font : &lv_font_montserrat_12,
                                   0);
        lv_obj_align(widgets.action, LV_ALIGN_RIGHT_MID, 0, 0);
    }

    auto* text_font = assets_.load_standard_font(11, app::StandardFontWeight::Regular);
    for (std::size_t i = 0; i < kSections.size(); ++i) {
        headings_[i] = lv_label_create(rows);
        lv_label_set_text(headings_[i], kSections[i].heading);
        lv_obj_set_style_text_font(headings_[i], key_font ? key_font : &lv_font_montserrat_12, 0);
        lv_obj_set_style_pad_top(headings_[i], 8, 0);

        paragraphs_[i] = lv_label_create(rows);
        lv_label_set_text(paragraphs_[i], kSections[i].text);
        lv_label_set_long_mode(paragraphs_[i], LV_LABEL_LONG_WRAP);
        lv_obj_set_width(paragraphs_[i], LV_PCT(100));
        lv_obj_set_style_text_font(paragraphs_[i], text_font ? text_font : &lv_font_montserrat_12, 0);
    }

    footer_ = lv_label_create(panel_);
    lv_label_set_text(footer_, "UP/DOWN  More   HELP/ESC  Close   PRSC  Screenshot");
    lv_label_set_long_mode(footer_, LV_LABEL_LONG_CLIP);
    auto* footer_font = assets_.load_standard_font(10);
    lv_obj_set_style_text_font(footer_, footer_font ? footer_font : &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_align(footer_, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_size(footer_, LV_SIZE_CONTENT, 12);
    lv_obj_align(footer_, LV_ALIGN_BOTTOM_LEFT, 12, -7);

    lv_subject_add_observer_obj(view_model_.dark_mode_subject(),
                                theme_observer_cb,
                                core_obj_,
                                this);
    apply_theme();
    hide();
}

void HelpPopup::show(model::AppPage page) {
    if (!core_obj_) {
        build();
    }
    if (!core_obj_) {
        return;
    }
    update_rows(page);
    lv_obj_scroll_to_y(content_, 0, LV_ANIM_OFF);
    apply_theme();
    lv_obj_move_foreground(core_obj_);
    lv_obj_remove_flag(core_obj_, LV_OBJ_FLAG_HIDDEN);
}

void HelpPopup::hide() {
    if (core_obj_ && lv_obj_is_valid(core_obj_)) {
        lv_obj_add_flag(core_obj_, LV_OBJ_FLAG_HIDDEN);
    }
}

bool HelpPopup::visible() const {
    return core_obj_ && lv_obj_is_valid(core_obj_) &&
           !lv_obj_has_flag(core_obj_, LV_OBJ_FLAG_HIDDEN);
}

void HelpPopup::scroll(int direction) {
    if (content_ && visible()) {
        lv_obj_scroll_by_bounded(content_, 0, -direction * kScrollStep, LV_ANIM_ON);
    }
}

void HelpPopup::update_rows(model::AppPage page) {
    const auto help = help_page(page);
    const HelpRow* rows = help.rows;
    lv_label_set_text(page_badge_, help.badge);
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        if (i >= help.count) {
            lv_obj_add_flag(rows_[i].row, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(rows_[i].row, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(rows_[i].key, rows[i].key);
        lv_label_set_text(rows_[i].action, rows[i].action);
    }
}

void HelpPopup::apply_theme() {
    if (!panel_) {
        return;
    }
    const auto colors = view::palette(view_model_.is_dark_mode());
    lv_obj_set_style_bg_color(panel_, colors.surface, 0);
    lv_obj_set_style_border_color(panel_, colors.border, 0);
    lv_obj_set_style_shadow_color(panel_, lv_color_black(), 0);
    lv_obj_set_style_text_color(title_, colors.text, 0);
    lv_obj_set_style_bg_color(page_badge_, colors.primary, 0);
    lv_obj_set_style_bg_opa(page_badge_, LV_OPA_20, 0);
    lv_obj_set_style_text_color(page_badge_, colors.primary, 0);
    lv_obj_set_style_text_color(footer_, colors.text_disabled, 0);
    lv_obj_set_style_bg_color(content_, colors.text_disabled, LV_PART_SCROLLBAR);
    for (std::size_t i = 0; i < headings_.size(); ++i) {
        lv_obj_set_style_text_color(headings_[i], colors.primary, 0);
        lv_obj_set_style_text_color(paragraphs_[i], colors.text, 0);
    }
    for (auto& row : rows_) {
        lv_obj_set_style_text_color(row.key, colors.primary, 0);
        lv_obj_set_style_text_color(row.action, colors.text, 0);
    }
}

void HelpPopup::backdrop_clicked_cb(lv_event_t* event) {
    auto* popup = static_cast<HelpPopup*>(lv_event_get_user_data(event));
    if (popup && lv_event_get_target(event) == popup->core_obj_) {
        popup->hide();
    }
}

void HelpPopup::theme_observer_cb(lv_observer_t* observer, lv_subject_t*) {
    auto* popup = static_cast<HelpPopup*>(lv_observer_get_user_data(observer));
    if (popup) {
        popup->apply_theme();
    }
}

} // namespace view::widgets
