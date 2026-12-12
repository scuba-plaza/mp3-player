#include "ui/scene.hpp"

#include <utility>

#include "ui/text_font.hpp"
#include "ui/theme.hpp"

namespace ui {
namespace {

using theme::color;

void paint(lv_obj_t* parent, const HeaderPart& part, Covers&)
{
    status_header(parent, part.status);
}

void paint(lv_obj_t* parent, const TitlePart& part, Covers&)
{
    title_bar(parent, part.title, part.position);
}

void paint(lv_obj_t* parent, const EmptyPart& part, Covers&)
{
    empty_state(parent, part.y, part.title, part.body, part.icon);
}

void paint(lv_obj_t* parent, const SubjectPart& part, Covers& covers)
{
    subject_strip(parent, theme::strip_top, part.strip.title, part.strip.kind, part.tint, {part.strip.cover, part.strip.mosaic, part.strip.icon}, covers);
}

void paint(lv_obj_t* parent, const PlayingStripPart& part, Covers& covers)
{
    main_menu_strip(parent, part.y, part.song, part.focused, part.tint, {part.cover, std::nullopt, std::nullopt}, covers);
}

void paint(lv_obj_t* parent, const SeparatorPart& part, Covers&)
{
    lv_obj_t* line = box(parent, 0, part.y, theme::screen_width, 1);
    lv_obj_set_style_bg_color(line, theme::ink, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(line, 71, LV_PART_MAIN);
}

void paint(lv_obj_t* parent, const NotePart& part, Covers&)
{
    lv_obj_t* note = text(parent, part.note, plex_14, color(part.tone));
    lv_obj_set_width(note, theme::screen_width - 2 * theme::edge);
    lv_label_set_long_mode(note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(note, theme::edge, part.y);
}

void paint(lv_obj_t* parent, const RowPart& part, Covers& covers)
{
    row_box(parent, part.y, part.height, part.row, part.highlight, covers);
}

void paint(lv_obj_t* parent, const SongPart& part, Covers& covers)
{
    tile(parent, theme::edge, 38, theme::now_playing_cover, part.tint.surface, {part.cover, std::nullopt, std::nullopt}, covers);
    const std::int32_t side = 130;
    const std::int32_t side_width = theme::screen_width - side - theme::edge;
    lv_obj_t* artist = text(parent, part.artist, plex_17_medium, theme::ink);
    lv_obj_set_width(artist, side_width);
    lv_label_set_long_mode(artist, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(artist, side, 38);
    lv_obj_t* genre = text(parent, part.genre, plex_13, color(part.tint.secondary));
    lv_obj_set_width(genre, side_width);
    lv_obj_align_to(genre, artist, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 4);

    const std::int32_t width = theme::screen_width - 2 * theme::edge;
    lv_obj_t* title = text(parent, part.title, plex_32_bold, theme::ink);
    lv_point_t size{};
    lv_text_get_size(&size, part.title.c_str(), &text_font(plex_32_bold, part.title), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (size.x > width) {
        const lv_font_t& smaller = text_font(plex_22_bold, part.title);
        lv_obj_set_style_text_font(title, &smaller, LV_PART_MAIN);
        lv_obj_set_style_text_line_space(title, plex_22_bold.line_height - smaller.line_height, LV_PART_MAIN);
        lv_obj_set_size(title, width, text_height(plex_22_bold, part.title, 2));
        lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_pos(title, theme::edge, 148);
    }
    else {
        lv_obj_set_width(title, width);
        lv_obj_set_pos(title, theme::edge, 152);
    }
    const lv_color_t state_color = color(part.tint.secondary);
    if (part.seeking) {
        lv_obj_t* arrows = icon(parent, core::Icon::Seek, theme::state_icon, state_color);
        lv_obj_set_pos(arrows, theme::edge, 205);
    }
    else {
        lv_obj_t* symbol = text(parent, part.state == "Playing" ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE, lv_font_montserrat_12, state_color);
        lv_obj_set_pos(symbol, theme::edge, 206);
    }
    lv_obj_t* state = text(parent, part.seeking ? std::string{"Seeking"} : part.state, plex_12, state_color);
    lv_obj_set_pos(state, theme::edge + 20, 205);
    if (!part.mode.empty()) {
        lv_obj_t* repeat = icon(parent, core::Icon::Repeat, theme::state_icon, state_color);
        lv_obj_set_pos(repeat, theme::screen_width - theme::edge - theme::state_icon, 205);
        lv_obj_t* mode = text(parent, part.mode, plex_12, state_color);
        lv_obj_align(mode, LV_ALIGN_TOP_RIGHT, -(theme::edge + theme::state_icon + 6), 205);
    }
}

void paint(lv_obj_t* parent, const ProgressPart& part, Covers&)
{
    progress_bar(parent, part.progress, part.tint);
}

void paint(lv_obj_t* parent, const LetterPart& part, Covers&)
{
    constexpr std::int32_t columns = 7;
    constexpr std::int32_t cell_w = 30;
    constexpr std::int32_t cell_h = 28;
    const std::int32_t left = (theme::screen_width - columns * cell_w) / 2;
    const std::int32_t x = left + static_cast<std::int32_t>(part.index % columns) * cell_w;
    const std::int32_t y = 72 + static_cast<std::int32_t>(part.index / columns) * cell_h;
    lv_obj_t* cell = box(parent, x, y, cell_w, cell_h);
    if (part.highlight) {
        lv_obj_set_style_bg_color(cell, color(*part.highlight), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, LV_PART_MAIN);
    }
    const char letter = part.index < 26 ? static_cast<char>('A' + part.index) : '#';
    const lv_color_t tone = part.highlight ? theme::on_tint : (part.enabled ? theme::ink : theme::inactive);
    lv_obj_t* label = text(cell, std::string(1, letter), part.enabled ? plex_18_bold : plex_18_semibold, tone);
    lv_obj_center(label);
}

void paint(lv_obj_t* parent, const LetterFooterPart& part, Covers& covers)
{
    lv_obj_t* rule = box(parent, 0, 186, theme::screen_width, 2);
    lv_obj_set_style_bg_color(rule, theme::ink, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, LV_PART_MAIN);
    const char letter = part.focus < 26 ? static_cast<char>('A' + part.focus) : '#';
    lv_obj_t* big = text(parent, std::string(1, letter), plex_22_bold, theme::ink);
    lv_obj_set_pos(big, theme::edge, 189);
    lv_obj_t* count = text(parent, part.count, plex_13, color(part.tone));
    lv_obj_align(count, LV_ALIGN_TOP_RIGHT, -theme::edge, 196);
    std::int32_t y = 214;
    for (const RowView& row : part.preview_rows) {
        tile(parent, theme::edge, y + 2, 22, std::nullopt, {row.cover, std::nullopt, std::nullopt}, covers);
        lv_obj_t* name = text(parent, row.title, plex_16_medium, theme::ink);
        lv_obj_set_size(name, theme::screen_width - 2 * theme::edge - 30, text_height(plex_16_medium, row.title, 1));
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, theme::edge + 30, y + 4);
        y += 26;
    }
}

void paint(lv_obj_t* parent, const BubblePart& part, Covers&)
{
    letter_bubble(parent, part.letter, part.tint);
}

void paint(lv_obj_t* parent, const VolumePart& part, Covers&)
{
    volume_bar(parent, part.volume, part.tint);
}

void paint(lv_obj_t* parent, const ToastPart& part, Covers&)
{
    toast(parent, part.message, part.icon);
}

void collect_images(lv_obj_t* object, std::vector<const lv_image_dsc_t*>& images)
{
    if (lv_obj_check_type(object, &lv_image_class)) {
        images.push_back(static_cast<const lv_image_dsc_t*>(lv_image_get_src(object)));
    }
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(object); ++i) {
        collect_images(lv_obj_get_child(object, static_cast<std::int32_t>(i)), images);
    }
}

}

Scene::Scene(Covers& covers)
    : covers_{covers}
{
}

void Scene::reset(lv_obj_t* screen)
{
    lv_obj_clean(screen);
    for (Stack& stack : stacks_) {
        stack.root = box(screen, 0, 0, theme::screen_width, theme::screen_height);
        stack.slots.clear();
    }
}

void Scene::begin()
{
    for (Stack& stack : stacks_) {
        stack.used = 0;
    }
}

const std::vector<lv_obj_t*>& Scene::place(Layer layer, Part part)
{
    Stack& stack = stacks_[static_cast<std::size_t>(layer)];
    const std::size_t at = stack.used++;
    if (at == stack.slots.size()) {
        stack.slots.push_back(build(stack.root, std::move(part)));
    }
    else if (stack.slots[at].part == part) {
        for (const lv_image_dsc_t* image : stack.slots[at].images) {
            covers_.keep(image);
        }
    }
    else {
        remove(stack.slots[at]);
        stack.slots[at] = build(stack.root, std::move(part));
    }
    return stack.slots[at].objects;
}

void Scene::end()
{
    for (Stack& stack : stacks_) {
        while (stack.slots.size() > stack.used) {
            remove(stack.slots.back());
            stack.slots.pop_back();
        }
    }
}

Scene::Slot Scene::build(lv_obj_t* root, Part part)
{
    Slot slot{std::move(part), {}, {}};
    const std::uint32_t before = lv_obj_get_child_count(root);
    lv_display_t* display = lv_obj_get_display(root);
    lv_display_enable_invalidation(display, false);
    std::visit([&](const auto& value) { paint(root, value, covers_); }, slot.part);
    lv_obj_update_layout(root);
    lv_display_enable_invalidation(display, true);
    for (std::uint32_t i = before; i < lv_obj_get_child_count(root); ++i) {
        lv_obj_t* object = lv_obj_get_child(root, static_cast<std::int32_t>(i));
        lv_obj_invalidate(object);
        slot.objects.push_back(object);
        collect_images(object, slot.images);
    }
    return slot;
}

void Scene::remove(const Slot& slot)
{
    for (lv_obj_t* object : slot.objects) {
        lv_obj_delete(object);
    }
}

}
