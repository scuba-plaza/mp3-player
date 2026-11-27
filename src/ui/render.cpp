#include "ui/render.hpp"

#include <cstddef>
#include <string>

#include "ui/components.hpp"
#include "ui/text_font.hpp"
#include "ui/theme.hpp"

namespace ui {
namespace {

using theme::color;

void menu_rows(lv_obj_t* screen, std::int32_t y, const core::View& view, Covers& covers)
{
    std::int32_t top = y;
    const std::int32_t height = row_height(view.size);
    for (std::size_t i = 0; i < view.rows.size(); ++i) {
        if (view.group_at == i && i > 0) {
            lv_obj_t* line = box(screen, 0, top + 5, theme::screen_width, 1);
            lv_obj_set_style_bg_color(line, theme::ink, LV_PART_MAIN);
            lv_obj_set_style_bg_opa(line, 71, LV_PART_MAIN);
            top += 10;
        }
        const std::optional<std::size_t> focus = view.focus == i ? std::optional<std::size_t>{0} : std::nullopt;
        row_list(screen, top, view.size, {view.rows[i]}, focus, view.tint, covers);
        top += height;
    }
}

void now_playing(lv_obj_t* screen, const core::View& view, Covers& covers)
{
    const core::NowPlayingView& now = view.now_playing;
    lv_obj_set_style_bg_color(screen, color(view.tint.now_playing), LV_PART_MAIN);
    tile(screen, theme::edge, 38, theme::now_playing_cover, view.tint.surface, {now.cover, std::nullopt}, covers);
    const std::int32_t side = 130;
    const std::int32_t side_width = theme::screen_width - side - theme::edge;
    lv_obj_t* artist = text(screen, now.artist, plex_17_medium, theme::ink);
    lv_obj_set_width(artist, side_width);
    lv_label_set_long_mode(artist, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(artist, side, 38);
    lv_obj_t* genre = text(screen, now.genre, plex_13, color(view.tint.secondary));
    lv_obj_set_width(genre, side_width);
    lv_obj_align_to(genre, artist, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 4);

    const std::int32_t width = theme::screen_width - 2 * theme::edge;
    lv_obj_t* title = text(screen, now.title, plex_32_bold, theme::ink);
    lv_point_t size{};
    lv_text_get_size(&size, now.title.c_str(), &text_font(plex_32_bold, now.title), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (size.x > width) {
        const lv_font_t& smaller = text_font(plex_22_bold, now.title);
        lv_obj_set_style_text_font(title, &smaller, LV_PART_MAIN);
        lv_obj_set_style_text_line_space(title, plex_22_bold.line_height - smaller.line_height, LV_PART_MAIN);
        lv_obj_set_size(title, width, text_height(plex_22_bold, now.title, 2));
        lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_pos(title, theme::edge, 148);
    }
    else {
        lv_obj_set_width(title, width);
        lv_obj_set_pos(title, theme::edge, 152);
    }
    const lv_color_t state_color = color(view.tint.secondary);
    const char* symbol = now.seeking ? LV_SYMBOL_NEXT : (now.state == "Playing" ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
    lv_obj_t* icon = text(screen, symbol, lv_font_montserrat_12, state_color);
    lv_obj_set_pos(icon, theme::edge, 206);
    lv_obj_t* state = text(screen, now.seeking ? std::string{"Seeking"} : now.state, plex_12, state_color);
    lv_obj_set_pos(state, theme::edge + 20, 205);
    if (!now.mode.empty()) {
        lv_obj_t* mode = text(screen, now.mode, plex_12, state_color);
        lv_obj_align(mode, LV_ALIGN_TOP_RIGHT, -theme::edge, 205);
    }
    if (!view.volume) {
        progress_bar(screen, now.position_ms, now.length_ms, now.seeking, view.tint);
    }
}

void letter_jump(lv_obj_t* screen, const core::View& view, Covers& covers)
{
    const core::LetterGridView& grid = view.letters;
    title_bar(screen, "Jump to letter", grid.list);
    constexpr std::int32_t columns = 7;
    constexpr std::int32_t cell_w = 30;
    constexpr std::int32_t cell_h = 28;
    const std::int32_t left = (theme::screen_width - columns * cell_w) / 2;
    for (std::size_t i = 0; i < grid.enabled.size(); ++i) {
        const std::int32_t x = left + static_cast<std::int32_t>(i % columns) * cell_w;
        const std::int32_t y = 72 + static_cast<std::int32_t>(i / columns) * cell_h;
        lv_obj_t* cell = box(screen, x, y, cell_w, cell_h);
        const bool focused = grid.focus == i;
        if (focused) {
            lv_obj_set_style_bg_color(cell, color(view.tint.tint), LV_PART_MAIN);
            lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, LV_PART_MAIN);
        }
        const char letter = i < 26 ? static_cast<char>('A' + i) : '#';
        const lv_color_t tone = focused ? theme::on_tint : (grid.enabled[i] ? theme::ink : theme::inactive);
        lv_obj_t* label = text(cell, std::string(1, letter), grid.enabled[i] ? plex_18_bold : plex_18_semibold, tone);
        lv_obj_center(label);
    }
    lv_obj_t* rule = box(screen, 0, 186, theme::screen_width, 2);
    lv_obj_set_style_bg_color(rule, theme::ink, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, LV_PART_MAIN);
    const char letter = grid.focus < 26 ? static_cast<char>('A' + grid.focus) : '#';
    lv_obj_t* big = text(screen, std::string(1, letter), plex_22_bold, theme::ink);
    lv_obj_set_pos(big, theme::edge, 189);
    lv_obj_t* count = text(screen, grid.count, plex_13, color(view.tint.secondary));
    lv_obj_align(count, LV_ALIGN_TOP_RIGHT, -theme::edge, 196);
    std::int32_t y = 214;
    for (const core::ViewRow& row : grid.preview_rows) {
        tile(screen, theme::edge, y + 2, 22, std::nullopt, {row.cover, std::nullopt}, covers);
        lv_obj_t* name = text(screen, row.title, plex_16_medium, theme::ink);
        lv_obj_set_size(name, theme::screen_width - 2 * theme::edge - 30, text_height(plex_16_medium, row.title, 1));
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, theme::edge + 30, y + 4);
        y += 26;
    }
}

}

void render(lv_obj_t* screen, const core::View& view, Covers& covers)
{
    lv_obj_clean(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, theme::ground, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    if (view.layout == core::Layout::Off) {
        lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
        return;
    }
    switch (view.layout) {
    case core::Layout::Message:
        if (view.empty) {
            empty_state(screen, theme::list_top, view.empty->title, view.empty->body);
        }
        break;
    case core::Layout::MainMenu: {
        std::int32_t y = theme::strip_top;
        if (view.playing_strip) {
            main_menu_strip(screen, y, *view.playing_strip, view.playing_strip_focused, view.tint, {view.playing_cover, std::nullopt}, covers);
            y += theme::main_strip_height;
        }
        row_list(screen, y, view.size, view.rows, view.focus, view.tint, covers);
        break;
    }
    case core::Layout::List:
        title_bar(screen, view.title, view.position);
        if (view.empty) {
            empty_state(screen, theme::list_top, view.empty->title, view.empty->body);
        }
        row_list(screen, theme::list_top, view.size, view.rows, view.focus, view.tint, covers);
        break;
    case core::Layout::Page:
    case core::Layout::MenuPage: {
        const std::int32_t below = theme::strip_top + theme::strip_height;
        if (view.strip) {
            subject_strip(screen, theme::strip_top, view.strip->title, view.strip->kind, view.tint, {view.strip->cover, view.strip->mosaic}, covers);
        }
        if (view.empty) {
            empty_state(screen, below, view.empty->title, view.empty->body);
        }
        if (view.layout == core::Layout::MenuPage) {
            std::int32_t top = below;
            if (!view.note.empty()) {
                lv_obj_t* note = text(screen, view.note, plex_14, color(view.tint.secondary));
                lv_obj_set_width(note, theme::screen_width - 2 * theme::edge);
                lv_label_set_long_mode(note, LV_LABEL_LONG_MODE_WRAP);
                lv_obj_set_pos(note, theme::edge, top + 12);
                lv_obj_update_layout(note);
                top += lv_obj_get_height(note) + 24;
            }
            menu_rows(screen, top, view, covers);
        }
        else {
            row_list(screen, below, view.size, view.rows, view.focus, view.tint, covers);
        }
        break;
    }
    case core::Layout::NowPlaying:
        now_playing(screen, view, covers);
        break;
    case core::Layout::LetterJump:
        letter_jump(screen, view, covers);
        break;
    case core::Layout::Off:
        break;
    }
    status_header(screen, view.status);
    if (view.bubble) {
        letter_bubble(screen, *view.bubble, view.tint);
    }
    if (view.volume) {
        volume_bar(screen, *view.volume, view.tint);
    }
    if (view.toast) {
        toast(screen, *view.toast);
    }
}

}
