/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "navbar.h"

#include "asset_manager.h"
#include "bindings.h"
#include "linux_input.h"
#include "theme.h"
#include "ui_const.h"

namespace view::widgets {
namespace {

struct IconSpec {
    const char* text;
    lv_event_cb_t click_cb;
    // Page this button opens; highlighted while that page is shown.
    int page;
};

// Lines the buttons up with the 4-8 keys printed on the device below the screen.
constexpr std::array<int32_t, 5> kNavButtonXOffsets = {30, 17, 2, -15, -30};

viewmodel::BaseViewModel* view_model_from(lv_event_t* event) {
    return static_cast<viewmodel::BaseViewModel*>(lv_event_get_user_data(event));
}

} // namespace

NavBar::NavBar(lv_obj_t* parent, viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseWidgets(parent), view_model_(view_model), assets_(assets) {}

NavBar::~NavBar() {
    for (size_t i = 0; i < icon_buttons_.size(); ++i) {
        if (icon_buttons_[i]) {
            platform::unregister_nav_button(i, icon_buttons_[i]->root());
        }
    }

    for (auto** observer : {&theme_observer_, &page_observer_}) {
        if (*observer) {
            lv_observer_remove(*observer);
            *observer = nullptr;
        }
    }
}

void NavBar::build() {
    if (core_obj_) {
        return;
    }

    core_obj_ = lv_obj_create(parent_);
    lv_obj_remove_style_all(core_obj_);
    lv_obj_set_size(core_obj_, LV_PCT(100), kNavBarHeight);
    lv_obj_align(core_obj_, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(core_obj_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(core_obj_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(core_obj_, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_left(core_obj_, 8, 0);
    lv_obj_set_style_pad_right(core_obj_, 8, 0);
    reactive::bind_theme(core_obj_, view_model_.dark_mode_subject(), reactive::ThemeRole::Bar);

    create_icon_buttons();
    theme_observer_ = reactive::observe_obj(core_obj_, view_model_.dark_mode_subject(), update_icons_cb, this);
    page_observer_ = reactive::observe_obj(core_obj_, view_model_.current_page_subject(), update_icons_cb, this);
    update_icon_buttons();
}

void NavBar::create_icon_buttons() {
    const auto light_color = view::palette(false).text;
    const auto dark_color = view::palette(true).text;
    icon_font_ = assets_.load_font("Phosphor-Fill.ttf", 22);

    for (size_t i = 0; i < icon_buttons_.size(); ++i) {
        icon_buttons_[i] = std::make_unique<IconButton>(core_obj_,
                                                        view_model_,
                                                        32,
                                                        kNavBarHeight,
                                                        "",
                                                        icon_font_ ? icon_font_ : &lv_font_montserrat_14,
                                                        light_color,
                                                        dark_color,
                                                        nullptr,
                                                        &view_model_,
                                                        false);
        icon_buttons_[i]->build();
        // Nav buttons are driven by keys 4-8, not focus. Keep them out of the default focus group so
        // ENTER (used to pick a location) never "clicks" whichever button happens to be focused.
        lv_group_remove_obj(icon_buttons_[i]->root());
        lv_obj_set_style_translate_x(icon_buttons_[i]->root(), kNavButtonXOffsets[i], 0);
        platform::register_nav_button(i, icon_buttons_[i]->root());
    }
}

void NavBar::update_icon_buttons() {
    const bool has_location = view_model_.forecast().has_location();
    const int current = static_cast<int>(view_model_.current_page());
    const std::array<IconSpec, 5> icons = {{
        {ICON_MOUNTAINS, has_location ? show_danger_cb : nullptr, static_cast<int>(model::AppPage::Danger)},
        {ICON_WARNING, has_location ? show_problems_cb : nullptr, static_cast<int>(model::AppPage::Problems)},
        {ICON_ARTICLE, has_location ? show_details_cb : nullptr, static_cast<int>(model::AppPage::Details)},
        {ICON_MAP_PIN, show_location_cb, static_cast<int>(model::AppPage::Location)},
        // Shows the theme it switches to. Downloading now is on R.
        {view_model_.is_dark_mode() ? ICON_SUN : ICON_MOON, toggle_theme_cb, -1},
    }};

    const auto light = view::palette(false);
    const auto dark = view::palette(true);
    platform::set_nav_shortcut_mode(false);
    for (size_t i = 0; i < icon_buttons_.size(); ++i) {
        auto& button = icon_buttons_[i];
        if (!button || !button->root()) {
            continue;
        }

        button->set_text(icons[i].text);
        const bool active = icons[i].page == current;
        button->set_colors(active ? light.primary : light.text, active ? dark.primary : dark.text);

        lv_obj_remove_event_cb(button->root(), show_danger_cb);
        lv_obj_remove_event_cb(button->root(), show_problems_cb);
        lv_obj_remove_event_cb(button->root(), show_details_cb);
        lv_obj_remove_event_cb(button->root(), show_location_cb);
        lv_obj_remove_event_cb(button->root(), toggle_theme_cb);
        if (icons[i].click_cb) {
            lv_obj_add_event_cb(button->root(), icons[i].click_cb, LV_EVENT_CLICKED, &view_model_);
            button->set_enabled(true);
        }
        else {
            button->set_enabled(false);
        }
    }
}

void NavBar::show_danger_cb(lv_event_t* event) {
    if (auto* view_model = view_model_from(event)) {
        view_model->show_page(model::AppPage::Danger);
    }
}

void NavBar::show_problems_cb(lv_event_t* event) {
    if (auto* view_model = view_model_from(event)) {
        view_model->show_page(model::AppPage::Problems);
    }
}

void NavBar::show_details_cb(lv_event_t* event) {
    if (auto* view_model = view_model_from(event)) {
        view_model->show_page(model::AppPage::Details);
    }
}

void NavBar::show_location_cb(lv_event_t* event) {
    if (auto* view_model = view_model_from(event)) {
        view_model->show_location_page();
    }
}

void NavBar::toggle_theme_cb(lv_event_t* event) {
    if (auto* view_model = view_model_from(event)) {
        view_model->toggle_dark_mode();
    }
}

void NavBar::update_icons_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);

    auto* nav_bar = static_cast<NavBar*>(lv_observer_get_user_data(observer));
    if (nav_bar) {
        nav_bar->update_icon_buttons();
    }
}

} // namespace view::widgets
