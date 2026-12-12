#include "ui/components.hpp"

#include <algorithm>
#include <cstddef>
#include <format>

#include "ui/text_font.hpp"
#include "ui/theme.hpp"

namespace ui {
namespace {

using theme::color;

lv_color_t secondary_on(const core::Tinted& tint)
{
    return color(tint.secondary);
}

lv_obj_t* line_label(lv_obj_t* parent, const std::string& value, const lv_font_t& font, lv_color_t text_color, std::int32_t width)
{
    lv_obj_t* label = text(parent, value, font, text_color);
    lv_obj_set_size(label, width, text_height(font, value, 1));
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    return label;
}

void tile_box(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t size, std::optional<core::Color> fill)
{
    lv_obj_t* cover = box(parent, x, y, size, size);
    const core::Color base = fill.value_or(core::tinted(core::palette::neutral).surface);
    lv_obj_set_style_bg_color(cover, color(base), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(cover, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(cover, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_border_opa(cover, 36, LV_PART_MAIN);
    lv_obj_set_style_border_width(cover, 1, LV_PART_MAIN);
}

void glyph_tile(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t size, std::optional<core::Color> fill, core::Icon glyph)
{
    lv_obj_t* back = box(parent, x, y, size, size);
    lv_obj_set_style_bg_color(back, color(fill.value_or(core::palette::rule)), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(back, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(back, size / 5, LV_PART_MAIN);
    lv_obj_center(icon(back, glyph, size / 2 + 1, fill ? theme::on_tint : theme::ink));
}

}

void tile(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t size, std::optional<core::Color> fill, Art art, Covers& covers)
{
    const auto side = static_cast<std::uint16_t>(size);
    const lv_image_dsc_t* image = nullptr;
    if (art.mosaic) {
        image = covers.mosaic(*art.mosaic);
    }
    else if (art.cover) {
        image = covers.cover(side, *art.cover);
    }
    if (image == nullptr && art.icon) {
        glyph_tile(parent, x, y, size, fill, *art.icon);
        return;
    }
    if (image == nullptr) {
        tile_box(parent, x, y, size, fill);
        return;
    }
    lv_obj_t* picture = lv_image_create(parent);
    lv_image_set_src(picture, image);
    if (image->header.w != side) {
        lv_image_set_inner_align(picture, LV_IMAGE_ALIGN_STRETCH);
        lv_obj_set_size(picture, size, size);
    }
    lv_obj_set_pos(picture, x, y);
    lv_obj_t* edge = box(parent, x, y, size, size);
    lv_obj_set_style_border_color(edge, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_border_opa(edge, 36, LV_PART_MAIN);
    lv_obj_set_style_border_width(edge, 1, LV_PART_MAIN);
}

namespace {

void ring(lv_obj_t* parent, std::int32_t x, bool selected, lv_color_t stroke)
{
    lv_obj_t* outer = box(parent, x, 0, 14, 14);
    lv_obj_align(outer, LV_ALIGN_RIGHT_MID, -theme::edge, 0);
    lv_obj_set_style_radius(outer, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_color(outer, stroke, LV_PART_MAIN);
    lv_obj_set_style_border_width(outer, 2, LV_PART_MAIN);
    if (selected) {
        lv_obj_t* dot = box(outer, 0, 0, 6, 6);
        lv_obj_center(dot);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(dot, stroke, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, LV_PART_MAIN);
    }
}

void fill_row(lv_obj_t* row, const RowView& view, std::optional<core::Color> highlight, Covers& covers)
{
    const bool focused = highlight.has_value();
    const lv_color_t main = focused ? theme::on_tint : theme::ink;
    const lv_color_t second = focused ? theme::on_tint : theme::secondary;
    const lv_color_t value = focused ? theme::on_tint : secondary_on(core::tinted(core::palette::ground));
    const std::int32_t width = theme::screen_width - 2 * theme::edge;
    switch (view.look) {
    case RowLook::Cover: {
        const std::optional<core::Color> tile_fill = focused && view.icon ? std::optional{core::mix(*highlight, core::palette::on_tint, 0.85)} : view.tile;
        tile(row, theme::edge, (theme::large_row - theme::list_cover) / 2, theme::list_cover, tile_fill, {view.cover, view.mosaic, view.icon}, covers);
        const std::int32_t x = theme::edge + theme::list_cover + 10;
        lv_obj_t* title = line_label(row, view.title, plex_16_medium, main, theme::screen_width - x - theme::edge);
        lv_obj_align(title, LV_ALIGN_LEFT_MID, x, -9);
        lv_obj_t* detail = line_label(row, view.detail, focused ? plex_13 : plex_12, second, theme::screen_width - x - theme::edge);
        lv_obj_align(detail, LV_ALIGN_LEFT_MID, x, 11);
        break;
    }
    case RowLook::Track: {
        lv_obj_t* number = text(row, view.number == 0 ? std::string{} : std::format("{}", view.number), plex_13, second);
        lv_obj_align(number, LV_ALIGN_LEFT_MID, theme::edge, 0);
        lv_obj_t* duration = text(row, view.trailing, plex_13, second);
        lv_obj_align(duration, LV_ALIGN_RIGHT_MID, -theme::edge, 0);
        lv_obj_t* title = line_label(row, view.title, plex_16_medium, main, width - 22 - 48);
        lv_obj_align(title, LV_ALIGN_LEFT_MID, theme::edge + 22, 0);
        break;
    }
    case RowLook::MainMenu: {
        lv_obj_t* title = text(row, view.title, plex_20_medium, main);
        lv_obj_align(title, LV_ALIGN_LEFT_MID, theme::edge, 0);
        lv_obj_t* count = text(row, view.trailing, plex_14, second);
        lv_obj_align(count, LV_ALIGN_RIGHT_MID, -theme::edge, 0);
        break;
    }
    case RowLook::Menu: {
        std::int32_t right = theme::edge;
        if (view.chevron) {
            lv_obj_t* chevron = text(row, LV_SYMBOL_RIGHT, lv_font_montserrat_12, value);
            lv_obj_align(chevron, LV_ALIGN_RIGHT_MID, -right, 0);
            right += 14;
        }
        lv_obj_t* trailing = text(row, view.trailing, plex_13, value);
        lv_obj_align(trailing, LV_ALIGN_RIGHT_MID, -right, 0);
        const std::int32_t reserved = view.trailing.empty() && !view.chevron ? 0 : 90;
        lv_obj_t* title = line_label(row, view.title, plex_16_medium, main, width - reserved);
        if (!view.detail.empty()) {
            lv_obj_align(title, LV_ALIGN_LEFT_MID, theme::edge, -9);
            lv_obj_t* hint = line_label(row, view.detail, plex_12, value, width - 30);
            lv_obj_align(hint, LV_ALIGN_LEFT_MID, theme::edge, 11);
        }
        else {
            lv_obj_align(title, LV_ALIGN_LEFT_MID, theme::edge, 0);
        }
        break;
    }
    case RowLook::Choice: {
        ring(row, 0, view.selected, focused ? theme::on_tint : value);
        lv_obj_t* title = line_label(row, view.title, plex_16_medium, main, width - 30);
        if (view.detail.empty()) {
            lv_obj_align(title, LV_ALIGN_LEFT_MID, theme::edge, 0);
            break;
        }
        lv_obj_align(title, LV_ALIGN_LEFT_MID, theme::edge, -9);
        lv_obj_t* hint = line_label(row, view.detail, plex_12, value, width - 30);
        lv_obj_align(hint, LV_ALIGN_LEFT_MID, theme::edge, 11);
        break;
    }
    case RowLook::Details: {
        lv_obj_t* label = text(row, view.title, plex_13, second);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, theme::edge, 0);
        lv_obj_t* detail = line_label(row, view.detail, plex_16_medium, main, width - 88);
        lv_obj_align(detail, LV_ALIGN_LEFT_MID, theme::edge + 88, 0);
        break;
    }
    case RowLook::Device: {
        if (view.icon) {
            lv_obj_t* mark = icon(row, *view.icon, theme::device_icon, second);
            lv_obj_align(mark, LV_ALIGN_LEFT_MID, theme::edge + 4, 0);
        }
        const std::int32_t x = theme::edge + theme::device_column;
        lv_obj_t* title = line_label(row, view.title, plex_16_medium, view.dimmed ? second : main, theme::screen_width - x - theme::edge);
        if (view.detail.empty()) {
            lv_obj_align(title, LV_ALIGN_LEFT_MID, x, 0);
            break;
        }
        lv_obj_align(title, LV_ALIGN_LEFT_MID, x, -9);
        lv_obj_t* detail = line_label(row, view.detail, focused ? plex_13 : plex_12, second, theme::screen_width - x - theme::edge);
        lv_obj_align(detail, LV_ALIGN_LEFT_MID, x, 11);
        break;
    }
    case RowLook::Label: {
        lv_obj_t* label = text(row, view.title, plex_12, theme::secondary);
        lv_obj_align(label, LV_ALIGN_BOTTOM_LEFT, theme::edge, -3);
        break;
    }
    }
}

}

std::int32_t row_height(RowSize size)
{
    switch (size) {
    case RowSize::Small:
        return theme::small_row;
    case RowSize::Medium:
        return theme::medium_row;
    case RowSize::Large:
        return theme::large_row;
    }
    return theme::large_row;
}

lv_obj_t* box(lv_obj_t* parent, std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h)
{
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    return obj;
}

lv_obj_t* text(lv_obj_t* parent, const std::string& value, const lv_font_t& font, lv_color_t text_color)
{
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, value.c_str());
    const lv_font_t& chosen = text_font(font, value);
    lv_obj_set_style_text_font(label, &chosen, LV_PART_MAIN);
    lv_obj_set_style_text_line_space(label, font.line_height - chosen.line_height, LV_PART_MAIN);
    lv_obj_set_style_base_dir(label, LV_BASE_DIR_AUTO, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, text_color, LV_PART_MAIN);
    return label;
}

void status_header(lv_obj_t* screen, const Status& status)
{
    lv_obj_t* bar = box(screen, theme::edge, theme::header_top, theme::screen_width - 2 * theme::edge, theme::header_height);
    const lv_color_t tone = status.battery <= 10 ? theme::ink : theme::secondary;
    lv_obj_t* icon = text(bar, LV_SYMBOL_BLUETOOTH, lv_font_montserrat_12, status.connected ? theme::secondary : theme::inactive);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t* device = line_label(bar, status.connected ? status.device : std::string{"No headphones"}, plex_12, theme::secondary, 130);
    lv_obj_align(device, LV_ALIGN_LEFT_MID, 15, 0);

    lv_obj_t* battery = box(bar, 0, 0, 17, 10);
    lv_obj_align(battery, LV_ALIGN_RIGHT_MID, -3, 0);
    lv_obj_set_style_border_color(battery, tone, LV_PART_MAIN);
    lv_obj_set_style_border_width(battery, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(battery, 2, LV_PART_MAIN);
    lv_obj_t* level = box(battery, 2, 2, std::max<std::int32_t>(1, 13 * status.battery / 100), 6);
    lv_obj_set_style_bg_color(level, tone, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(level, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_t* nub = box(bar, 0, 0, 2, 4);
    lv_obj_align(nub, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(nub, tone, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(nub, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_t* percent = text(bar, std::format("{}%", status.battery), plex_12, tone);
    lv_obj_align(percent, LV_ALIGN_RIGHT_MID, -26, 0);
}

void title_bar(lv_obj_t* screen, const std::string& title, const std::string& position)
{
    lv_obj_t* bar = box(screen, 0, theme::title_top, theme::screen_width, theme::title_height);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_border_width(bar, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(bar, theme::ink, LV_PART_MAIN);
    lv_obj_t* right = text(bar, position, plex_12, theme::secondary);
    lv_obj_align(right, LV_ALIGN_BOTTOM_RIGHT, -theme::edge, -6);
    lv_obj_t* left = line_label(bar, title, plex_20_bold, theme::ink, 150);
    lv_obj_align(left, LV_ALIGN_BOTTOM_LEFT, theme::edge, -3);
}

void subject_strip(lv_obj_t* screen, std::int32_t y, const std::string& title, const std::string& kind, const core::Tinted& tint, Art art, Covers& covers)
{
    lv_obj_t* strip = box(screen, 0, y, theme::screen_width, theme::strip_height);
    lv_obj_set_style_bg_color(strip, color(tint.surface), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(strip, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_side(strip, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_border_width(strip, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(strip, color(tint.tint), LV_PART_MAIN);
    tile(strip, theme::edge, (theme::strip_height - 2 - theme::strip_cover) / 2, theme::strip_cover, art.icon ? std::optional{tint.tint} : std::nullopt, art, covers);
    const std::int32_t x = theme::edge + theme::strip_cover + 10;
    lv_obj_t* name = line_label(strip, title, plex_18_semibold, theme::ink, theme::screen_width - x - theme::edge);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, x, -9);
    lv_obj_t* what = line_label(strip, kind, plex_13, secondary_on(tint), theme::screen_width - x - theme::edge);
    lv_obj_align(what, LV_ALIGN_LEFT_MID, x, 11);
}

void main_menu_strip(lv_obj_t* screen, std::int32_t y, const std::string& song, bool focused, const core::Tinted& tint, Art art, Covers& covers)
{
    lv_obj_t* strip = box(screen, 0, y, theme::screen_width, theme::main_strip_height);
    lv_obj_set_style_bg_color(strip, color(focused ? tint.tint : tint.surface), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(strip, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_side(strip, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
    lv_obj_set_style_border_width(strip, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(strip, theme::rule, LV_PART_MAIN);
    tile(strip, theme::edge, (theme::main_strip_height - theme::main_strip_cover) / 2, theme::main_strip_cover, std::nullopt, art, covers);
    const std::int32_t x = theme::edge + theme::main_strip_cover + 10;
    lv_obj_t* label = text(strip, "Now playing", plex_20_medium, focused ? theme::on_tint : theme::ink);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, x, -9);
    lv_obj_t* name = line_label(strip, song, plex_13, focused ? theme::on_tint : secondary_on(tint), theme::screen_width - x - 36);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, x, 13);
    lv_obj_t* play = text(strip, LV_SYMBOL_PLAY, lv_font_montserrat_12, focused ? theme::on_tint : color(tint.tint));
    lv_obj_align(play, LV_ALIGN_RIGHT_MID, -theme::edge, 0);
}

void row_box(lv_obj_t* screen, std::int32_t y, std::int32_t height, const RowView& view, std::optional<core::Color> highlight, Covers& covers)
{
    lv_obj_t* row = box(screen, 0, y, theme::screen_width, height);
    if (highlight) {
        lv_obj_set_style_bg_color(row, color(*highlight), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_PART_MAIN);
    }
    if (view.look != RowLook::Label && view.look != RowLook::Menu && view.look != RowLook::Choice) {
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN);
        lv_obj_set_style_border_width(row, 1, LV_PART_MAIN);
        lv_obj_set_style_border_color(row, theme::rule, LV_PART_MAIN);
    }
    fill_row(row, view, highlight, covers);
}

void empty_state(lv_obj_t* screen, std::int32_t y, const std::string& title, const std::string& body, std::optional<core::Icon> glyph)
{
    lv_obj_t* area = box(screen, theme::edge, y, theme::screen_width - 2 * theme::edge, theme::screen_height - y);
    if (glyph) {
        lv_obj_t* mark = icon(area, *glyph, theme::message_icon, theme::secondary);
        lv_obj_set_pos(mark, 0, theme::message_gap);
    }
    lv_obj_t* heading = text(area, title, plex_18_semibold, theme::ink);
    lv_obj_set_pos(heading, 0, theme::message_gap + theme::message_icon + 14);
    lv_obj_t* note = text(area, body, plex_13, theme::secondary);
    lv_obj_set_width(note, lv_pct(100));
    lv_label_set_long_mode(note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align_to(note, heading, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 8);
}

void toast(lv_obj_t* screen, const std::string& message, std::optional<core::Icon> glyph)
{
    lv_obj_t* pill = box(screen, 0, 0, LV_SIZE_CONTENT, theme::toast_height);
    lv_obj_set_style_bg_color(pill, theme::rule, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(pill, 14, LV_PART_MAIN);
    lv_obj_set_style_pad_column(pill, 8, LV_PART_MAIN);
    lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pill, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (glyph) {
        icon(pill, *glyph, theme::toast_icon, theme::ink);
    }
    lv_obj_t* label = lv_label_create(pill);
    lv_label_set_text(label, message.c_str());
    lv_obj_set_style_text_font(label, &plex_13, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, theme::ink, LV_PART_MAIN);
    lv_obj_align(pill, LV_ALIGN_BOTTOM_MID, 0, -theme::edge);
}

void volume_bar(lv_obj_t* screen, std::uint8_t volume, const core::Tinted& tint)
{
    const std::int32_t width = theme::screen_width - 2 * theme::edge;
    lv_obj_t* panel = box(screen, theme::edge, theme::screen_height - 16 - theme::volume_height, width, theme::volume_height);
    lv_obj_set_style_bg_color(panel, theme::rule, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(panel, 10, LV_PART_MAIN);
    lv_obj_t* icon = text(panel, LV_SYMBOL_VOLUME_MAX, lv_font_montserrat_12, theme::ink);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 10, 0);
    lv_obj_t* number = text(panel, std::format("{}", volume), plex_13, theme::ink);
    lv_obj_align(number, LV_ALIGN_RIGHT_MID, -10, 0);
    const std::int32_t track_width = width - 70;
    lv_obj_t* track = box(panel, 32, (theme::volume_height - 4) / 2, track_width, 4);
    lv_obj_set_style_bg_color(track, color(tint.progress_track), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(track, 2, LV_PART_MAIN);
    lv_obj_t* fill = box(track, 0, 0, track_width * volume / 100, 4);
    lv_obj_set_style_bg_color(fill, color(tint.tint), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(fill, 2, LV_PART_MAIN);
}

Progress progress_of(std::uint32_t position_ms, std::uint32_t length_ms, bool seeking)
{
    const std::int32_t width = theme::screen_width - 2 * theme::edge;
    const std::int32_t filled = length_ms == 0 ? 0 : static_cast<std::int32_t>(static_cast<std::int64_t>(width) * std::min(position_ms, length_ms) / length_ms);
    return {filled, seeking, core::clock(position_ms), "−" + core::clock(length_ms - std::min(position_ms, length_ms))};
}

void progress_bar(lv_obj_t* screen, const Progress& progress, const core::Tinted& tint)
{
    const std::int32_t width = theme::screen_width - 2 * theme::edge;
    const std::int32_t height = progress.seeking ? 8 : 4;
    lv_obj_t* track = box(screen, theme::edge, theme::progress_y - height / 2 + 2, width, height);
    lv_obj_set_style_bg_color(track, color(tint.progress_track), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(track, height / 2, LV_PART_MAIN);
    lv_obj_t* fill = box(track, 0, 0, progress.filled, height);
    lv_obj_set_style_bg_color(fill, color(tint.tint), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(fill, height / 2, LV_PART_MAIN);
    if (progress.seeking) {
        lv_obj_t* knob = box(screen, theme::edge + progress.filled - 7, theme::progress_y - 5, 14, 14);
        lv_obj_set_style_radius(knob, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(knob, color(tint.tint), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(knob, LV_OPA_COVER, LV_PART_MAIN);
    }
    lv_obj_t* elapsed = text(screen, progress.elapsed, plex_12, theme::secondary);
    lv_obj_set_pos(elapsed, theme::edge, theme::progress_y + 10);
    lv_obj_t* left = text(screen, progress.remaining, plex_12, theme::secondary);
    lv_obj_align(left, LV_ALIGN_TOP_RIGHT, -theme::edge, theme::progress_y + 10);
}

void letter_bubble(lv_obj_t* screen, char letter, const core::Tinted& tint)
{
    lv_obj_t* bubble = box(screen, 0, 0, theme::bubble_size, theme::bubble_size);
    lv_obj_align(bubble, LV_ALIGN_BOTTOM_RIGHT, -theme::edge, -theme::edge);
    lv_obj_set_style_bg_color(bubble, color(tint.tint), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bubble, 10, LV_PART_MAIN);
    lv_obj_t* label = text(bubble, std::string(1, letter), plex_28_bold, theme::on_tint);
    lv_obj_center(label);
}

}
