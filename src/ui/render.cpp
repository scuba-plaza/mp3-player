#include "ui/render.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

#include "ui/components.hpp"
#include "ui/theme.hpp"

namespace ui {
namespace {

using theme::color;

core::Color background(const core::View& view)
{
    if (view.layout == core::Layout::Off) {
        return core::hex(0x000000);
    }
    if (view.layout == core::Layout::NowPlaying) {
        return view.tint.now_playing;
    }
    return core::palette::ground;
}

std::optional<core::Color> highlight(bool focused, const core::View& view)
{
    if (!focused) {
        return std::nullopt;
    }
    return view.tint.tint;
}

std::int32_t place_row(Scene& scene, std::int32_t y, const core::View& view, std::size_t index)
{
    const RowView& row = view.rows[index];
    const std::int32_t height = row.look == RowLook::Label ? theme::label_row : row_height(view.size);
    scene.place(Layer::Content, RowPart{y, height, row, highlight(view.focus == index, view)});
    return height;
}

std::int32_t rows_end(const core::View& view, std::int32_t y)
{
    for (const RowView& row : view.rows) {
        y += row.look == RowLook::Label ? theme::label_row : row_height(view.size);
    }
    return y;
}

void rows(Scene& scene, std::int32_t y, const core::View& view)
{
    std::int32_t top = y;
    for (std::size_t i = 0; i < view.rows.size() && top < theme::screen_height; ++i) {
        top += place_row(scene, top, view, i);
    }
}

void menu_rows(Scene& scene, std::int32_t y, const core::View& view)
{
    std::int32_t top = y;
    for (std::size_t i = 0; i < view.rows.size(); ++i) {
        if (view.group_at == i && i > 0) {
            scene.place(Layer::Content, SeparatorPart{top + 5});
            top += 10;
        }
        if (top < theme::screen_height) {
            place_row(scene, top, view, i);
        }
        top += row_height(view.size);
    }
}

void page(Scene& scene, const core::View& view)
{
    const std::int32_t below = theme::strip_top + theme::strip_height;
    if (view.strip) {
        scene.place(Layer::Content, SubjectPart{*view.strip, view.tint});
    }
    if (view.empty) {
        scene.place(Layer::Content, EmptyPart{below, view.empty->title, view.empty->body, view.empty->icon});
    }
    if (view.layout != core::Layout::MenuPage) {
        rows(scene, below, view);
        return;
    }
    std::int32_t top = below;
    if (!view.note.empty()) {
        lv_obj_t* note = scene.place(Layer::Content, NotePart{top + 12, view.note, view.tint.secondary}).front();
        lv_obj_update_layout(note);
        top += lv_obj_get_height(note) + 24;
    }
    menu_rows(scene, top, view);
}

void now_playing(Scene& scene, const core::View& view)
{
    const core::NowPlayingView& now = view.now_playing;
    scene.place(Layer::Content, SongPart{now.title, now.artist, now.genre, now.state, now.mode, now.seeking, now.cover, view.tint});
    if (!view.volume) {
        scene.place(Layer::Content, ProgressPart{progress_of(now.position_ms, now.length_ms, now.seeking), view.tint});
    }
}

void letter_jump(Scene& scene, const core::View& view)
{
    const core::LetterGridView& grid = view.letters;
    scene.place(Layer::Content, TitlePart{"Jump to letter", grid.list});
    for (std::size_t i = 0; i < grid.enabled.size(); ++i) {
        scene.place(Layer::Content, LetterPart{i, grid.enabled[i], highlight(grid.focus == i, view)});
    }
    scene.place(Layer::Content, LetterFooterPart{grid.focus, grid.count, view.tint.secondary, grid.preview_rows});
}

void compose(Scene& scene, const core::View& view)
{
    switch (view.layout) {
    case core::Layout::Message:
        if (view.empty) {
            scene.place(Layer::Content, EmptyPart{theme::message_top, view.empty->title, view.empty->body, view.empty->icon});
        }
        break;
    case core::Layout::MainMenu: {
        std::int32_t y = theme::strip_top;
        if (view.playing_strip) {
            scene.place(Layer::Content, PlayingStripPart{y, *view.playing_strip, view.playing_strip_focused, view.tint, view.playing_cover});
            y += theme::main_strip_height;
        }
        rows(scene, y, view);
        break;
    }
    case core::Layout::List:
        scene.place(Layer::Content, TitlePart{view.title, view.position});
        if (view.empty) {
            scene.place(Layer::Content, EmptyPart{rows_end(view, theme::list_top), view.empty->title, view.empty->body, view.empty->icon});
        }
        rows(scene, theme::list_top, view);
        break;
    case core::Layout::Page:
    case core::Layout::MenuPage:
        page(scene, view);
        break;
    case core::Layout::NowPlaying:
        now_playing(scene, view);
        break;
    case core::Layout::LetterJump:
        letter_jump(scene, view);
        break;
    case core::Layout::Off:
        return;
    }
    scene.place(Layer::Header, HeaderPart{view.status});
    if (view.bubble) {
        scene.place(Layer::Bubble, BubblePart{*view.bubble, view.tint});
    }
    if (view.volume) {
        scene.place(Layer::Volume, VolumePart{*view.volume, view.tint});
    }
    if (view.toast) {
        scene.place(Layer::Toast, ToastPart{*view.toast, view.toast_icon});
    }
}

}

Renderer::Renderer(lv_obj_t* screen, Covers& covers)
    : screen_{screen}
    , scene_{covers}
{
}

void Renderer::render(const core::View& view)
{
    if (shown_ == view) {
        return;
    }
    if (!shown_ || shown_->layout != view.layout) {
        scene_.reset(screen_);
        lv_obj_set_scrollable(screen_, false);
        lv_obj_set_style_bg_opa(screen_, LV_OPA_COVER, LV_PART_MAIN);
    }
    if (!shown_ || background(*shown_) != background(view)) {
        lv_obj_set_style_bg_color(screen_, color(background(view)), LV_PART_MAIN);
    }
    scene_.begin();
    compose(scene_, view);
    scene_.end();
    shown_ = view;
}

}
