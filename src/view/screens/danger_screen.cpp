/*
 * SPDX-FileCopyrightText: 2026 Rob Prouse
 *
 * SPDX-License-Identifier: MIT
 */

#include "danger_screen.h"

#include "asset_manager.h"
#include "bindings.h"
#include "theme.h"

#include <algorithm>
#include <ctime>
#include <string>

namespace screen {
namespace {

constexpr int32_t kPadX = 8;
constexpr int32_t kInfoY = 2;
constexpr int32_t kHeaderY = 18;
constexpr int32_t kRowsTop = 33;
constexpr int32_t kRowHeight = 23;
constexpr int32_t kRowGap = 2;
// Band labels get at least this much room, more for long ones such as "1000-1300m".
constexpr int32_t kBandLabelWidth = 60;
constexpr int32_t kMaxBandLabelWidth = 96;
constexpr int32_t kCellGap = 2;

int32_t cell_left(int32_t label_width) {
    return kPadX + label_width + 2;
}

int32_t cell_width(std::size_t columns, int32_t label_width) {
    const auto count = static_cast<int32_t>(columns == 0 ? 1 : columns);
    const int32_t grid_width = view::kScreenWidth - cell_left(label_width) - kPadX;
    return (grid_width - (count - 1) * kCellGap) / count;
}

int32_t cell_x(std::size_t column, std::size_t columns, int32_t label_width) {
    return cell_left(label_width) + static_cast<int32_t>(column) * (cell_width(columns, label_width) + kCellGap);
}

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

std::string rating_text(const model::Rating& rating) {
    // The source's own wording: "Early Season", "No snow", "Very high", ... when short enough.
    if (!rating.display.empty() && rating.display.size() <= 13) {
        return rating.display;
    }
    if (rating.danger != model::Danger::NoRating) {
        return model::danger_name(rating.danger);
    }
    return "No rating";
}

} // namespace

DangerScreen::DangerScreen(viewmodel::BaseViewModel& view_model, app::AssetManager& assets)
    : BaseScreen(view_model, assets) {
    init();
}

void DangerScreen::build_content(lv_obj_t* content) {
    const auto* small_font =
        font_or(assets().load_standard_font(11, app::StandardFontWeight::Regular), &lv_font_montserrat_12);
    const auto* header_font = font_or(assets().load_standard_font(12), &lv_font_montserrat_12);
    const auto* cell_font = font_or(assets().load_standard_font(12), &lv_font_montserrat_12);

    issued_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(issued_label_, small_font, 0);
    lv_label_set_long_mode(issued_label_, LV_LABEL_LONG_DOT);
    lv_obj_set_size(issued_label_, 186, 14);
    lv_obj_set_pos(issued_label_, kPadX, kInfoY);

    status_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(status_label_, small_font, 0);
    lv_obj_set_style_text_align(status_label_, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(status_label_, LV_LABEL_LONG_DOT);
    lv_obj_set_size(status_label_, 116, 14);
    lv_obj_align(status_label_, LV_ALIGN_TOP_RIGHT, -kPadX, kInfoY);

    grid_ = lv_obj_create(content);
    lv_obj_remove_style_all(grid_);
    lv_obj_set_size(grid_, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(grid_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(grid_, LV_OBJ_FLAG_CLICKABLE);

    for (std::size_t day = 0; day < day_labels_.size(); ++day) {
        auto* label = lv_label_create(grid_);
        lv_obj_set_style_text_font(label, header_font, 0);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_obj_set_height(label, 15);
        day_labels_[day] = label;
    }

    for (std::size_t band = 0; band < kMaxBands; ++band) {
        const int32_t y = kRowsTop + static_cast<int32_t>(band) * (kRowHeight + kRowGap);
        auto* band_label = lv_label_create(grid_);
        lv_obj_set_style_text_font(band_label, header_font, 0);
        lv_label_set_long_mode(band_label, LV_LABEL_LONG_DOT);
        lv_obj_set_size(band_label, kBandLabelWidth, 15);
        lv_obj_set_pos(band_label, kPadX, y + (kRowHeight - 15) / 2);
        band_labels_[band] = band_label;

        for (std::size_t day = 0; day < kMaxDays; ++day) {
            auto& cell = cells_[band][day];
            cell.box = lv_obj_create(grid_);
            lv_obj_remove_style_all(cell.box);
            lv_obj_clear_flag(cell.box, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_clear_flag(cell.box, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_y(cell.box, y);
            lv_obj_set_height(cell.box, kRowHeight);
            lv_obj_set_style_radius(cell.box, 4, 0);
            lv_obj_set_style_bg_opa(cell.box, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(cell.box, 1, 0);

            cell.label = lv_label_create(cell.box);
            lv_obj_set_style_text_font(cell.label, cell_font, 0);
            lv_label_set_long_mode(cell.label, LV_LABEL_LONG_CLIP);
            lv_obj_set_style_text_align(cell.label, LV_TEXT_ALIGN_CENTER, 0);
        }
    }

    message_label_ = lv_label_create(content);
    lv_obj_set_style_text_font(message_label_, small_font, 0);
    lv_obj_set_style_text_align(message_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(message_label_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(message_label_, view::kScreenWidth - 4 * kPadX);
    lv_obj_align(message_label_, LV_ALIGN_TOP_MID, 0, 40);

    reactive::observe_obj(content, view_model().forecast_revision_subject(), refresh_cb, this);
    reactive::observe_obj(content, view_model().dark_mode_subject(), refresh_cb, this);
    render();
}

void DangerScreen::render() {
    const auto& fm = view_model().forecast();
    const auto& forecast = fm.forecast();
    const auto colors = view::palette(view_model().is_dark_mode());
    const std::time_t now = std::time(nullptr);
    const auto freshness = model::forecast_freshness(forecast, now);

    // Status (right): download state. Issued (left): forecast age, flagged when out of date.
    const auto status = view_model().status_text();
    lv_label_set_text(status_label_, status.c_str());
    lv_obj_set_style_text_color(
        status_label_,
        fm.fetch_state() == model::FetchState::Error ? colors.warning : colors.muted,
        0);

    if (!fm.has_forecast()) {
        lv_label_set_text(issued_label_, "");
        set_hidden(grid_, true);
        set_hidden(message_label_, false);
        std::string message;
        lv_color_t color = colors.text;
        if (!fm.has_location()) {
            message = "Press 7 to choose a location.";
        }
        else if (fm.fetch_state() == model::FetchState::Error) {
            message = fm.error() + "\n\nPress R to try again, or 7 for another location.";
            color = colors.error;
        }
        else {
            message = "Downloading avalanche forecast...";
        }
        lv_label_set_text(message_label_, message.c_str());
        lv_obj_set_style_text_color(message_label_, color, 0);
        return;
    }
    set_hidden(grid_, false);
    set_hidden(message_label_, true);

    const std::string issued = model::format_local_time(forecast.issued, "%a %b %d, %H:%M");
    std::string issued_text = "Issued " + issued;
    lv_color_t issued_color = colors.muted;
    switch (freshness) {
        case model::Freshness::Overdue:
            issued_text = "Not yet updated, issued " + issued;
            issued_color = colors.warning;
            break;
        case model::Freshness::Expired:
            issued_text = "Expired, issued " + issued;
            issued_color = colors.error;
            break;
        case model::Freshness::Unknown:
            issued_text = "Clock not set, issued " + issued;
            issued_color = colors.warning;
            break;
        case model::Freshness::Fresh:
        default:
            break;
    }
    lv_label_set_text(issued_label_, issued_text.c_str());
    lv_obj_set_style_text_color(issued_label_, issued_color, 0);

    const bool clock_set = freshness != model::Freshness::Unknown;
    const long today = clock_set ? model::local_day_number(now) : 0;
    const std::size_t columns = std::min(forecast.days.size(), kMaxDays);
    const std::size_t rows = std::min(forecast.band_labels.size(), kMaxBands);
    int32_t label_width = kBandLabelWidth;
    for (std::size_t band = 0; band < rows; ++band) {
        const auto& text = forecast.band_labels[band];
        const lv_font_t* font = lv_obj_get_style_text_font(band_labels_[band], LV_PART_MAIN);
        lv_point_t size{};
        lv_text_get_size(&size, text.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        label_width = std::min(kMaxBandLabelWidth, std::max(label_width, size.x + 4));
    }
    const int32_t width = cell_width(columns, label_width);

    for (std::size_t band = 0; band < kMaxBands; ++band) {
        set_hidden(band_labels_[band], band >= rows);
        lv_obj_set_width(band_labels_[band], label_width);
        if (band < rows) {
            lv_label_set_text(band_labels_[band], forecast.band_labels[band].c_str());
            lv_obj_set_style_text_color(band_labels_[band], colors.text, 0);
        }
    }

    for (std::size_t day = 0; day < kMaxDays; ++day) {
        const bool shown = day < columns;
        set_hidden(day_labels_[day], !shown);
        for (std::size_t band = 0; band < kMaxBands; ++band) {
            set_hidden(cells_[band][day].box, !shown || band >= rows);
        }
        if (!shown) {
            continue;
        }

        const auto& column = forecast.days[day];
        // Fade days that are already over so they aren't mistaken for today.
        const bool past = clock_set && column.date != 0 && model::local_day_number(column.date) < today;
        const lv_opa_t opa = past ? LV_OPA_40 : LV_OPA_COVER;

        lv_label_set_text(day_labels_[day], column.label.empty() ? "-" : column.label.c_str());
        lv_obj_set_style_text_color(day_labels_[day], colors.primary, 0);
        lv_obj_set_style_opa(day_labels_[day], opa, 0);
        lv_obj_set_width(day_labels_[day], width);
        lv_obj_set_pos(day_labels_[day], cell_x(day, columns, label_width), kHeaderY);

        for (std::size_t band = 0; band < rows; ++band) {
            const model::Rating rating = band < column.ratings.size() ? column.ratings[band] : model::Rating{};
            auto& cell = cells_[band][day];
            lv_obj_set_x(cell.box, cell_x(day, columns, label_width));
            lv_obj_set_width(cell.box, width);
            lv_obj_set_width(cell.label, width - 4);
            lv_obj_center(cell.label);
            lv_obj_set_style_bg_color(cell.box, lv_color_hex(model::danger_color(rating.danger)), 0);
            lv_obj_set_style_border_color(cell.box, colors.border, 0);
            lv_obj_set_style_opa(cell.box, opa, 0);
            lv_label_set_text(cell.label, rating_text(rating).c_str());
            lv_obj_set_style_text_color(cell.label, lv_color_hex(model::danger_text_color(rating.danger)), 0);
        }
    }
}

void DangerScreen::refresh_cb(lv_observer_t* observer, lv_subject_t* subject) {
    LV_UNUSED(subject);
    auto* screen = static_cast<DangerScreen*>(lv_observer_get_user_data(observer));
    if (screen && screen->message_label_) {
        screen->render();
    }
}

} // namespace screen
