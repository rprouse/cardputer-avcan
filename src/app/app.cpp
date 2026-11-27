/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "app.h"

#include "application_config.h"
#include "asset_manager.h"
#include "help_popup.h"
#include "logger.h"
#include "linux_input.h"
#include "screenshot_service.h"
#include "screen_manager.h"
#include "base_viewmodel.h"
#include "theme.h"
#include "toast.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#if USE_DESKTOP
#include "desktop_simulator_frame.h"
#endif

#if !USE_DESKTOP
#if APP_USE_DRM
#include "src/drivers/display/drm/lv_linux_drm.h"
#else
#include "src/drivers/display/fb/lv_linux_fbdev.h"
#endif
#endif

#ifndef APP_FRAMEBUFFER_DEVICE
#define APP_FRAMEBUFFER_DEVICE "/dev/fb0"
#endif

#ifndef APP_DRM_DEVICE
#define APP_DRM_DEVICE "/dev/dri/card0"
#endif

#ifndef APP_DRM_CONNECTOR_ID
#define APP_DRM_CONNECTOR_ID -1
#endif

#ifndef APP_CONFIG_FILE
#define APP_CONFIG_FILE "avalanche-forecast.conf"
#endif

namespace app {
namespace {

void quit_requested_observer(lv_observer_t* observer, lv_subject_t* subject) {
    auto* running = static_cast<bool*>(lv_observer_get_user_data(observer));
    if (running && lv_subject_get_int(subject)) {
        *running = false;
    }
}

// Saves the theme and location whenever either changes.
struct SettingsPersistence {
    viewmodel::BaseViewModel& view_model;
    std::string config_path;
    bool last_dark_mode;
    int last_location_revision;
};

std::string writable_config_path() {
#if USE_DESKTOP
    return APP_CONFIG_FILE;
#else
    if (const char* xdg_config_home = std::getenv("XDG_CONFIG_HOME")) {
        const std::filesystem::path root(xdg_config_home);
        if (!root.empty() && root.is_absolute()) {
            return (root / "avalanche-forecast" / "avalanche-forecast.conf").string();
        }
    }
    if (const char* home = std::getenv("HOME")) {
        const std::filesystem::path root(home);
        if (!root.empty() && root.is_absolute()) {
            return (root / ".config" / "avalanche-forecast" / "avalanche-forecast.conf").string();
        }
    }
    return APP_CONFIG_FILE;
#endif
}

void persist_settings_observer(lv_observer_t* observer, lv_subject_t*) {
    auto* persistence = static_cast<SettingsPersistence*>(lv_observer_get_user_data(observer));
    if (!persistence) {
        return;
    }
    auto& view_model = persistence->view_model;
    const bool dark_mode = view_model.is_dark_mode();
    const int location_revision = lv_subject_get_int(view_model.location_revision_subject());
    if (dark_mode == persistence->last_dark_mode && location_revision == persistence->last_location_revision) {
        return;
    }
    persistence->last_dark_mode = dark_mode;
    persistence->last_location_revision = location_revision;

    ApplicationConfig config;
    config.dark_mode = dark_mode;
    const auto& forecast = view_model.forecast();
    if (forecast.has_location()) {
        config.has_location = true;
        const auto& location = forecast.location();
        config.location_name = location.name;
        config.country = location.country;
        config.provider = location.provider;
        config.service = location.service;
        config.region = location.region;
        config.latitude = location.latitude;
        config.longitude = location.longitude;
        config.language = location.language;
    }
    std::string error;
    if (save_application_config(persistence->config_path, config, error)) {
        LOG_INFO("saved config: {} (dark_mode={}, location={})",
                 persistence->config_path,
                 config.dark_mode ? "yes" : "no",
                 config.has_location ? config.location_name : "none");
    } else {
        LOG_WARN("failed to save config {}: {}", persistence->config_path, error);
    }
}

// The saved location, with its languages taken from the location table (a custom Canadian point
// gets Avalanche Canada's English and French).
model::Location location_from_config(const ApplicationConfig& config) {
    model::Location location;
    location.name = config.location_name;
    location.country = config.country;
    location.provider = config.provider;
    location.service = config.service;
    location.region = config.region;
    location.latitude = config.latitude;
    location.longitude = config.longitude;
    if (const auto* known = model::find_known(location)) {
        location.languages = known->languages;
    }
    else if (location.provider == "avcan") {
        location.languages = {"en", "fr"};
    }
    else {
        location.languages = {config.language.empty() ? "en" : config.language};
    }
    const auto& languages = location.languages;
    location.language = std::find(languages.begin(), languages.end(), config.language) != languages.end()
                            ? config.language
                            : languages.front();
    return location;
}

// The last downloaded forecast lives next to the writable config file.
std::string forecast_cache_path(const std::string& config_path) {
    const std::filesystem::path path(config_path);
    return (path.parent_path() / "forecast-cache.json").string();
}

class ShortcutController {
public:
    ShortcutController(viewmodel::BaseViewModel& view_model, AssetManager& assets)
        : view_model_(view_model),
          toast_(std::make_unique<view::widgets::Toast>(lv_layer_top(), view_model, assets)),
          help_popup_(std::make_unique<view::widgets::HelpPopup>(lv_layer_top(), view_model, assets)) {
        toast_->build();
        help_popup_->build();
        platform::set_global_key_listener(global_key_listener, this);
        platform::set_key_release_listener(key_release_listener, this);
    }

    ~ShortcutController() {
        platform::clear_key_release_listener(key_release_listener, this);
        platform::clear_global_key_listener(global_key_listener, this);
    }

private:
    bool handle_key(uint32_t key, bool long_pressed) {
        if (key == platform::kKeyPrintScreen) {
            if (!long_pressed) {
                const auto result = platform::screenshot::capture_active_screen();
                if (result.success) {
                    LOG_INFO("screenshot saved: {}", result.path);
                    toast_->show_highlighted("Saved to ",
                                             result.path,
                                             "",
                                             view::widgets::ToastTone::Success,
                                             5200,
                                             true);
                }
                else {
                    LOG_WARN("screenshot failed: {}", result.error);
                    toast_->show("Screenshot failed: " + result.error,
                                 view::widgets::ToastTone::Error,
                                 3200);
                }
            }
            return true;
        }

        if (key == platform::kKeyHelp) {
            if (!long_pressed) {
                toast_->hide();
                if (help_popup_->visible()) {
                    help_popup_->hide();
                }
                else {
                    help_popup_->show(view_model_.current_page());
                }
            }
            return true;
        }

        if (help_popup_->visible()) {
            if (key == LV_KEY_ESC && !long_pressed) {
                help_popup_->hide();
            }
            else if (key == LV_KEY_UP) {
                help_popup_->scroll(-1);
            }
            else if (key == LV_KEY_DOWN) {
                help_popup_->scroll(1);
            }
            return true;
        }

        const auto page = view_model_.current_page();
        const bool has_location = view_model_.forecast().has_location();
        if (!long_pressed && page == model::AppPage::Location) {
            // Letters jump through the list, so here only the real arrow keys (Fn+Z/X/C/F) move.
            if (key < 128 && std::isalpha(static_cast<int>(key))) {
                view_model_.location_jump(static_cast<char>(key));
                return true;
            }
            switch (key) {
                case LV_KEY_UP:
                    view_model_.location_move(-1);
                    return true;
                case LV_KEY_DOWN:
                    view_model_.location_move(1);
                    return true;
                case LV_KEY_LEFT:
                    view_model_.location_move(-6); // page up
                    return true;
                case LV_KEY_RIGHT:
                    view_model_.location_move(6);
                    return true;
                case LV_KEY_ENTER:
                    view_model_.location_enter();
                    return true;
                default:
                    break;
            }
        }

        if (!long_pressed) {
            // Arrow keys are Fn+Z/X/C/F on the CardputerZero; plain Z/X/C/F work too (no text entry here).
            int horizontal = 0;
            int vertical = 0;
            switch (key) {
                case LV_KEY_LEFT:
                case 'z':
                case 'Z':
                    horizontal = -1;
                    break;
                case LV_KEY_RIGHT:
                case 'c':
                case 'C':
                    horizontal = 1;
                    break;
                case LV_KEY_UP:
                case 'f':
                case 'F':
                    vertical = -1;
                    break;
                case LV_KEY_DOWN:
                case 'x':
                case 'X':
                    vertical = 1;
                    break;
                case 'r':
                case 'R':
                    view_model_.refresh();
                    return true;
                case 't':
                case 'T':
                    view_model_.toggle_dark_mode();
                    return true;
                case LV_KEY_ENTER:
                    return true;
                default:
                    break;
            }

            if (horizontal != 0 || vertical != 0) {
                switch (page) {
                    case model::AppPage::Problems:
                        horizontal != 0 ? view_model_.select_problem(horizontal) : view_model_.scroll(vertical);
                        break;
                    case model::AppPage::Details:
                        horizontal != 0 ? view_model_.select_detail(horizontal) : view_model_.scroll(vertical);
                        break;
                    case model::AppPage::Danger:
                    default:
                        break;
                }
                return true;
            }
        }

        if (key != LV_KEY_ESC) {
            return false;
        }

        if (long_pressed) {
            if (exit_key_pressed_ == key && exit_armed_) {
                toast_->hide();
                view_model_.request_quit();
            }
        }
        else {
            exit_key_pressed_ = key;
            // On the location page ESC first steps back (language -> region -> country).
            if (page == model::AppPage::Location && view_model_.location_back()) {
                exit_armed_ = false;
                return true;
            }
            // ESC goes back to the danger page; there (or before a location is chosen), holding it exits.
            exit_armed_ = page == model::AppPage::Danger || !has_location;
            if (exit_armed_) {
                toast_->show_persistent_highlighted("Hold ",
                                                    "ESC",
                                                    " to exit",
                                                    view::widgets::ToastTone::Warning);
            }
            else {
                view_model_.show_page(model::AppPage::Danger);
            }
        }
        return true;
    }

    void handle_release(uint32_t key) {
        if (key != exit_key_pressed_) {
            return;
        }

        if (exit_armed_) {
            toast_->hide();
        }
        exit_key_pressed_ = 0;
        exit_armed_ = false;
    }

    static bool global_key_listener(uint32_t key,
                                    const char*,
                                    bool long_pressed,
                                    void* user_data) {
        auto* controller = static_cast<ShortcutController*>(user_data);
        return controller && controller->handle_key(key, long_pressed);
    }

    static void key_release_listener(uint32_t key, const char*, void* user_data) {
        auto* controller = static_cast<ShortcutController*>(user_data);
        if (controller) {
            controller->handle_release(key);
        }
    }

    viewmodel::BaseViewModel& view_model_;
    std::unique_ptr<view::widgets::Toast> toast_;
    std::unique_ptr<view::widgets::HelpPopup> help_popup_;
    uint32_t exit_key_pressed_{0};
    bool exit_armed_{false};
};

#if !USE_DESKTOP
lv_display_t* init_device_display() {
#if APP_USE_DRM
    auto* display = lv_linux_drm_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_drm_set_file(display, APP_DRM_DEVICE, APP_DRM_CONNECTOR_ID) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#else
    auto* display = lv_linux_fbdev_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_fbdev_set_file(display, APP_FRAMEBUFFER_DEVICE) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#endif
}
#endif

} // namespace

int Application::run() {
    logger::Logger::init();
    logger::Logger::set_tag("avalanche");

    lv_init();

    AssetManager assets;
    for (const auto& root : assets.roots()) {
        LOG_INFO("asset root: {}", root.string());
    }

    viewmodel::BaseViewModel view_model;
    const std::string user_config_path = writable_config_path();
    std::string loaded_config_path = APP_CONFIG_FILE;
    if (user_config_path != APP_CONFIG_FILE) {
        std::error_code filesystem_error;
        if (std::filesystem::is_regular_file(user_config_path, filesystem_error)) {
            loaded_config_path = user_config_path;
        }
    }

    ApplicationConfig config;
    std::string config_error;
    if (load_application_config(loaded_config_path, config, config_error)) {
        view_model.set_dark_mode(config.dark_mode);
        if (config.has_location) {
            view_model.set_initial_location(location_from_config(config));
        }
        LOG_INFO("loaded config: {} (dark_mode={}, location={})",
                 loaded_config_path,
                 config.dark_mode ? "yes" : "no",
                 config.has_location ? config.location_name : "none");
    } else {
        LOG_WARN("failed to load config {}: {}; using defaults", loaded_config_path, config_error);
    }

#if USE_DESKTOP
    DesktopSimulatorFrame simulator_frame(assets);
    auto* display = simulator_frame.display();
#else
    auto* display = init_device_display();
#endif
    if (!display) {
        LOG_ERROR("failed to initialize display");
        return 1;
    }

    auto* standard_font = assets.load_standard_font(14);
    view::apply_lvgl_theme(display,
                           view_model.is_dark_mode(),
                           standard_font ? standard_font : LV_FONT_DEFAULT);

#if USE_DESKTOP
    simulator_frame.bind_dark_mode(view_model.dark_mode_subject());
#endif

    ScreenManager screen_manager(view_model, assets);
    screen_manager.start();
    view_model.start(forecast_cache_path(user_config_path));
    ShortcutController shortcuts(view_model, assets);

    SettingsPersistence settings_persistence{view_model,
                                             user_config_path,
                                             view_model.is_dark_mode(),
                                             lv_subject_get_int(view_model.location_revision_subject())};
    auto* dark_mode_observer = lv_subject_add_observer(view_model.dark_mode_subject(),
                                                        persist_settings_observer,
                                                        &settings_persistence);
    auto* location_observer = lv_subject_add_observer(view_model.location_revision_subject(),
                                                       persist_settings_observer,
                                                       &settings_persistence);

    bool running = true;
    auto* quit_observer = lv_subject_add_observer(view_model.quit_requested_subject(),
                                                  quit_requested_observer,
                                                  &running);

    LOG_INFO("LVGL app started at {}x{}", lv_display_get_horizontal_resolution(display),
             lv_display_get_vertical_resolution(display));
    while (running
#if USE_DESKTOP
           && simulator_frame.process_events()
#endif
    ) {
        lv_timer_handler();
        lv_delay_ms(5);
    }

    if (quit_observer) {
        lv_observer_remove(quit_observer);
    }
    if (dark_mode_observer) {
        lv_observer_remove(dark_mode_observer);
    }
    if (location_observer) {
        lv_observer_remove(location_observer);
    }

    return 0;
}

} // namespace app
