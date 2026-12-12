#include <unity.h>

#include <lvgl.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/app.hpp"
#include "core/icon.hpp"
#include "core/library.hpp"
#include "platform/fake_audio.hpp"
#include "platform/fake_bluetooth.hpp"
#include "platform/fake_clock.hpp"
#include "platform/folder_card.hpp"
#include "platform/memory_storage.hpp"
#include "ui/components.hpp"
#include "ui/covers.hpp"
#include "ui/render.hpp"
#include "ui/theme.hpp"

namespace {

using core::Key;
using core::Layout;
using core::Press;

constexpr std::int32_t width = ui::theme::screen_width;
constexpr std::int32_t height = ui::theme::screen_height;
constexpr std::size_t screen_pixels = static_cast<std::size_t>(width) * height;

struct Panel {
    lv_display_t* display = nullptr;
    std::array<std::uint16_t, screen_pixels> pixels{};
    alignas(4) std::array<std::uint8_t, static_cast<std::size_t>(width) * 40 * 2> buffer{};
    std::size_t sent = 0;

    void create()
    {
        display = lv_display_create(width, height);
        lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
        lv_display_set_buffers(display, buffer.data(), nullptr, buffer.size(), LV_DISPLAY_RENDER_MODE_PARTIAL);
        lv_display_set_user_data(display, this);
        lv_display_set_flush_cb(display, [](lv_display_t* target, const lv_area_t* area, std::uint8_t* data) {
            Panel& panel = *static_cast<Panel*>(lv_display_get_user_data(target));
            const auto* source = reinterpret_cast<const std::uint16_t*>(data);
            for (std::int32_t y = area->y1; y <= area->y2; ++y) {
                std::copy_n(source, lv_area_get_width(area), panel.pixels.begin() + y * width + area->x1);
                source += lv_area_get_width(area);
            }
            panel.sent += static_cast<std::size_t>(lv_area_get_size(area));
            lv_display_flush_ready(target);
        });
    }

    [[nodiscard]] lv_obj_t* screen() const
    {
        return lv_display_get_screen_active(display);
    }

    std::size_t refresh()
    {
        sent = 0;
        lv_refr_now(display);
        return sent;
    }
};

Panel live;
Panel reference;

const platform::FolderCard plain_card{"fixtures/card"};
const platform::FolderCard arabic_card{"fixtures/arabic-card"};

struct Rig {
    explicit Rig(const platform::Card& card = plain_card)
        : card_{card}
    {
        app.load();
    }

    const platform::Card& card_;
    std::optional<core::Library> library;
    platform::FakeClock clock;
    platform::FakeAudio audio{clock, [](core::TrackId) { return 200'000U; }};
    core::Player player{audio, clock};
    platform::MemoryStorage storage;
    platform::FakeBluetooth bluetooth{clock, {"Aria Buds 2", "Car speaker", "Kitchen speaker"}, "Aria Buds 2", {"Aria Buds 2", "Car speaker", "Desk headset"}, {"Desk headset"}};
    core::App app{player, clock, storage, bluetooth, [this]() {
        std::expected<core::Library, core::LibraryError> opened = core::Library::open(card_);
        library.reset();
        if (opened) {
            library.emplace(*opened);
        }
        return core::Card{true, std::move(opened)};
    }};
    ui::Covers covers{[this]() { return library ? &*library : nullptr; }};
    ui::Renderer renderer{live.screen(), covers};

    void press(Key key, Press press = Press::Short)
    {
        app.handle({key, press});
    }

    void pass(std::uint32_t ms)
    {
        clock.advance(ms);
        app.tick();
    }

    std::size_t draw()
    {
        renderer.render(app.view());
        return live.refresh();
    }
};

void drawing_an_unchanged_view_sends_nothing()
{
    Rig rig;
    TEST_ASSERT_EQUAL_size_t(screen_pixels, rig.draw());
    rig.pass(250);
    TEST_ASSERT_EQUAL_size_t(0, rig.draw());
}

void moving_the_cursor_in_a_list_sends_only_the_two_rows_and_the_title_bar()
{
    Rig rig;
    rig.press(Key::Center);
    rig.draw();
    rig.press(Key::Down);
    const std::size_t sent = rig.draw();
    TEST_ASSERT_GREATER_THAN_size_t(0, sent);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(static_cast<std::size_t>(width) * (2 * ui::theme::large_row + ui::theme::title_height), sent);
}

void moving_the_cursor_on_the_main_menu_sends_only_the_two_rows()
{
    Rig rig;
    rig.draw();
    rig.press(Key::Down);
    const std::size_t sent = rig.draw();
    TEST_ASSERT_GREATER_THAN_size_t(0, sent);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(static_cast<std::size_t>(width) * 2 * ui::theme::small_row, sent);
}

void a_second_of_playback_sends_only_the_progress_line()
{
    Rig rig;
    rig.press(Key::Center);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.app.view().layout == Layout::NowPlaying);
    rig.pass(5000);
    rig.draw();
    rig.pass(1000);
    const std::size_t sent = rig.draw();
    TEST_ASSERT_GREATER_THAN_size_t(0, sent);
    TEST_ASSERT_LESS_OR_EQUAL_size_t(static_cast<std::size_t>(width) * 30, sent);
}

void playback_that_moves_nothing_visible_sends_nothing()
{
    Rig rig;
    rig.press(Key::Center);
    rig.press(Key::Center);
    rig.pass(5200);
    rig.draw();
    rig.pass(10);
    TEST_ASSERT_EQUAL_size_t(0, rig.draw());
}

void a_toast_appearing_and_leaving_sends_only_its_own_area()
{
    Rig rig;
    rig.draw();
    rig.app.set_battery(9);
    const std::size_t shown = rig.draw();
    TEST_ASSERT_LESS_THAN_size_t(screen_pixels / 3, shown);
    rig.pass(core::App::overlay_ms);
    const std::size_t gone = rig.draw();
    TEST_ASSERT_GREATER_THAN_size_t(0, gone);
    TEST_ASSERT_LESS_THAN_size_t(screen_pixels / 3, gone);
}

void assert_matches_a_drawing_from_scratch(Rig& rig, ui::Covers& covers, int step)
{
    rig.draw();
    ui::Renderer fresh{reference.screen(), covers};
    fresh.render(rig.app.view());
    reference.refresh();
    const auto [left, right] = std::ranges::mismatch(live.pixels, reference.pixels);
    if (left != live.pixels.end()) {
        const auto at = left - live.pixels.begin();
        const std::string message = std::format("step {}: pixel {},{} differs on layout {}", step, at % width, at / width, static_cast<int>(rig.app.view().layout));
        lv_obj_clean(reference.screen());
        TEST_FAIL_MESSAGE(message.c_str());
    }
    lv_obj_clean(reference.screen());
}

void walk(const platform::Card& card, std::uint32_t seed, int steps)
{
    constexpr std::array keys{Key::Up, Key::Down, Key::Down, Key::Down, Key::Left, Key::Right, Key::Center, Key::Center, Key::Center, Key::Back, Key::Context, Key::VolumeUp};
    std::minstd_rand random{seed};
    Rig rig{card};
    ui::Covers covers{[&rig]() { return rig.library ? &*rig.library : nullptr; }};
    for (int step = 0; step < steps; ++step) {
        const std::uint32_t choice = random() % 40;
        if (choice == 0) {
            rig.bluetooth.disconnect();
        }
        else if (choice == 1) {
            rig.app.set_battery(static_cast<std::uint8_t>(random() % 101));
        }
        else if (choice < 5) {
            rig.pass(random() % 4000);
        }
        else if (choice < 9) {
            const Key key = keys[random() % keys.size()];
            rig.press(key, Press::Long);
            assert_matches_a_drawing_from_scratch(rig, covers, step);
            for (std::uint32_t i = random() % 8; i > 0; --i) {
                rig.pass(125);
                rig.press(key, Press::Repeat);
                assert_matches_a_drawing_from_scratch(rig, covers, step);
            }
            rig.press(key, Press::LongRelease);
        }
        else {
            rig.press(keys[random() % keys.size()]);
            rig.pass(random() % 300);
        }
        assert_matches_a_drawing_from_scratch(rig, covers, step);
    }
}

void drawing_step_by_step_matches_drawing_from_scratch()
{
    walk(plain_card, 1, 600);
    walk(plain_card, 2, 600);
}

void drawing_arabic_step_by_step_matches_drawing_from_scratch()
{
    walk(arabic_card, 3, 600);
}

void drawing_playback_seeking_and_screen_off_matches_drawing_from_scratch()
{
    Rig rig;
    ui::Covers covers{[&rig]() { return rig.library ? &*rig.library : nullptr; }};
    int step = 0;
    const auto check = [&]() {
        assert_matches_a_drawing_from_scratch(rig, covers, step++);
    };
    rig.press(Key::Center);
    rig.press(Key::Center);
    for (int i = 0; i < 40; ++i) {
        rig.pass(250);
        check();
    }
    rig.press(Key::Right, Press::Long);
    check();
    for (int i = 0; i < 40; ++i) {
        rig.pass(125);
        rig.press(Key::Right, Press::Repeat);
        check();
    }
    rig.press(Key::Right, Press::LongRelease);
    check();
    rig.press(Key::Center);
    check();
    rig.press(Key::VolumeUp);
    check();
    rig.pass(core::App::overlay_ms);
    check();
    rig.pass(31'000);
    TEST_ASSERT_TRUE(rig.app.view().layout == Layout::Off);
    check();
    rig.press(Key::Power);
    check();
}

struct Box {
    std::int32_t x;
    std::int32_t y;
    std::int32_t w;
    std::int32_t h;
};

std::size_t ink_in(const Panel& panel, Box box)
{
    const std::uint16_t ground = panel.pixels[0];
    std::size_t count = 0;
    for (std::int32_t y = box.y; y < box.y + box.h; ++y) {
        for (std::int32_t x = box.x; x < box.x + box.w; ++x) {
            if (panel.pixels[static_cast<std::size_t>(y * width + x)] != ground) {
                ++count;
            }
        }
    }
    return count;
}

std::vector<std::uint16_t> picture_of(const Panel& panel, Box box)
{
    std::vector<std::uint16_t> out;
    for (std::int32_t y = box.y; y < box.y + box.h; ++y) {
        for (std::int32_t x = box.x; x < box.x + box.w; ++x) {
            out.push_back(panel.pixels[static_cast<std::size_t>(y * width + x)]);
        }
    }
    return out;
}

void clear_to_ground()
{
    lv_obj_clean(live.screen());
    lv_obj_set_style_bg_color(live.screen(), ui::theme::ground, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(live.screen(), LV_OPA_COVER, LV_PART_MAIN);
    live.refresh();
}

void every_icon_draws_ink_inside_its_own_box_and_differs_from_the_others()
{
    constexpr Box box{100, 100, 24, 24};
    std::vector<std::vector<std::uint16_t>> pictures;
    for (std::uint8_t i = 0; i < core::icon_count; ++i) {
        clear_to_ground();
        lv_obj_t* glyph = ui::icon(live.screen(), static_cast<core::Icon>(i), box.w, ui::theme::ink);
        lv_obj_set_pos(glyph, box.x, box.y);
        live.refresh();
        TEST_ASSERT_GREATER_THAN_size_t(25, ink_in(live, box));
        TEST_ASSERT_EQUAL_size_t(ink_in(live, {0, 0, width, height}), ink_in(live, box));
        for (const auto& other : pictures) {
            TEST_ASSERT_TRUE(other != picture_of(live, box));
        }
        pictures.push_back(picture_of(live, box));
    }
}

void a_message_puts_its_glyph_above_a_left_aligned_heading()
{
    clear_to_ground();
    ui::Covers covers{[]() { return nullptr; }};
    ui::Renderer renderer{live.screen(), covers};
    core::View view;
    view.layout = Layout::Message;
    view.empty = core::Empty{"Loading library", "Reading songs from the card", core::Icon::Note};
    renderer.render(view);
    live.refresh();
    TEST_ASSERT_GREATER_THAN_size_t(25, ink_in(live, {14, 98, 24, 24}));
    TEST_ASSERT_EQUAL_size_t(0, ink_in(live, {60, 98, 160, 24}));
    TEST_ASSERT_GREATER_THAN_size_t(10, ink_in(live, {14, 136, 20, 24}));
    TEST_ASSERT_GREATER_THAN_size_t(10, ink_in(live, {14, 168, 20, 20}));
}

std::uint16_t pixel_of(core::Color color)
{
    return lv_color_to_u16(ui::theme::color(color));
}

std::uint16_t pixel_at(const Panel& panel, std::int32_t x, std::int32_t y)
{
    return panel.pixels[static_cast<std::size_t>(y * width + x)];
}

std::size_t other_than(const Panel& panel, Box box, std::uint16_t color)
{
    std::size_t count = 0;
    for (std::int32_t y = box.y; y < box.y + box.h; ++y) {
        for (std::int32_t x = box.x; x < box.x + box.w; ++x) {
            if (pixel_at(panel, x, y) != color) {
                ++count;
            }
        }
    }
    return count;
}

std::size_t count_of(const Panel& panel, Box box, std::uint16_t color)
{
    return static_cast<std::size_t>(box.w * box.h) - other_than(panel, box, color);
}

void draw_view(const core::View& view)
{
    clear_to_ground();
    ui::Covers covers{[]() { return nullptr; }};
    ui::Renderer renderer{live.screen(), covers};
    renderer.render(view);
    live.refresh();
    lv_obj_clean(live.screen());
}

void a_strip_without_a_cover_draws_its_glyph_on_a_tinted_tile()
{
    core::View view;
    view.layout = Layout::Page;
    view.strip = core::Strip{"Soul", "Genre, 23 songs", std::nullopt, std::nullopt, core::Icon::Note};
    draw_view(view);
    const Box tile{14, 40, 32, 32};
    TEST_ASSERT_EQUAL_UINT16(pixel_of(view.tint.tint), pixel_at(live, tile.x + 16, tile.y + 2));
    TEST_ASSERT_GREATER_THAN_size_t(20, other_than(live, tile, pixel_of(view.tint.tint)));
    view.strip->icon.reset();
    draw_view(view);
    TEST_ASSERT_NOT_EQUAL_UINT16(pixel_of(view.tint.tint), pixel_at(live, tile.x + 16, tile.y + 2));
}

void a_list_row_without_a_cover_draws_its_glyph_on_a_tile_that_follows_the_focus()
{
    core::View view;
    view.layout = Layout::List;
    view.title = "Genres";
    view.size = core::RowSize::Large;
    core::ViewRow row;
    row.title = "Soul";
    row.detail = "23 songs";
    row.icon = core::Icon::Note;
    view.rows = {row, row};
    view.focus = 1;
    draw_view(view);
    const Box idle{14, 73, 38, 38};
    TEST_ASSERT_EQUAL_UINT16(pixel_of(core::palette::rule), pixel_at(live, idle.x + 19, idle.y + 2));
    TEST_ASSERT_GREATER_THAN_size_t(20, other_than(live, idle, pixel_of(core::palette::rule)));
    const Box focused{14, 121, 38, 38};
    const std::uint16_t fill = pixel_at(live, 4, focused.y);
    TEST_ASSERT_EQUAL_UINT16(pixel_of(view.tint.tint), fill);
    TEST_ASSERT_NOT_EQUAL_UINT16(fill, pixel_at(live, focused.x + 19, focused.y + 2));
    TEST_ASSERT_GREATER_THAN_size_t(20, other_than(live, focused, pixel_at(live, focused.x + 19, focused.y + 2)));
}

void draw_view_from(const core::View& view, const core::Library& library)
{
    clear_to_ground();
    ui::Covers covers{[&library]() { return &library; }};
    ui::Renderer renderer{live.screen(), covers};
    renderer.render(view);
    live.refresh();
    lv_obj_clean(live.screen());
}

std::size_t pixels_differing_from_mosaic(const core::Library& library, core::Mosaic mosaic, std::int32_t x, std::int32_t y)
{
    std::vector<std::uint8_t> bytes(2 * 38 * 38);
    TEST_ASSERT_TRUE(library.mosaic_pixels(mosaic, bytes));
    std::size_t differing = 0;
    for (std::int32_t row = 1; row < 37; ++row) {
        for (std::int32_t column = 1; column < 37; ++column) {
            const auto at = static_cast<std::size_t>(2 * (row * 38 + column));
            const auto expected = static_cast<std::uint16_t>(bytes[at] | (bytes[at + 1] << 8));
            if (pixel_at(live, x + column, y + row) != expected) {
                ++differing;
            }
        }
    }
    return differing;
}

void a_genre_row_draws_its_mosaic_instead_of_the_note_and_the_note_only_when_the_mosaic_is_missing()
{
    const std::expected<core::Library, core::LibraryError> library = core::Library::open(plain_card);
    TEST_ASSERT_TRUE(library.has_value());
    core::View view;
    view.layout = Layout::List;
    view.title = "Genres";
    view.size = core::RowSize::Large;
    core::ViewRow row;
    row.title = "Soul";
    row.detail = "23 songs";
    row.mosaic = core::Mosaic{core::Kind::Genre, 0};
    row.icon = core::Icon::Note;
    view.rows = {row, row};
    view.focus = 1;
    draw_view_from(view, *library);
    TEST_ASSERT_EQUAL_size_t(0, pixels_differing_from_mosaic(*library, *row.mosaic, 14, 73));
    TEST_ASSERT_EQUAL_size_t(0, pixels_differing_from_mosaic(*library, *row.mosaic, 14, 121));
    view.rows[0].mosaic = core::Mosaic{core::Kind::Genre, 99};
    draw_view_from(view, *library);
    const Box idle{14, 73, 38, 38};
    TEST_ASSERT_EQUAL_UINT16(pixel_of(core::palette::rule), pixel_at(live, idle.x + 19, idle.y + 2));
    TEST_ASSERT_GREATER_THAN_size_t(20, other_than(live, idle, pixel_of(core::palette::rule)));
}

void an_all_songs_row_draws_the_list_glyph_without_a_mosaic()
{
    core::View view;
    view.layout = Layout::Page;
    view.size = core::RowSize::Large;
    view.strip = core::Strip{"Leon Bridges", "Artist, 12 songs", std::nullopt, core::Mosaic{core::Kind::Artist, 0}, std::nullopt};
    core::ViewRow row;
    row.title = "All songs";
    row.detail = "12 songs";
    row.icon = core::Icon::List;
    view.rows = {row, row};
    view.focus = 1;
    draw_view(view);
    const Box idle{14, 103, 38, 38};
    TEST_ASSERT_EQUAL_UINT16(pixel_of(core::palette::rule), pixel_at(live, idle.x + 19, idle.y + 2));
    TEST_ASSERT_GREATER_THAN_size_t(20, other_than(live, idle, pixel_of(core::palette::rule)));
}

void a_cover_row_without_a_glyph_keeps_its_neutral_tile_when_focused()
{
    core::View view;
    view.layout = Layout::List;
    view.title = "Songs";
    view.size = core::RowSize::Large;
    core::ViewRow row;
    row.title = "Coming Home";
    row.detail = "Leon Bridges";
    view.rows = {row, row};
    view.focus = 1;
    draw_view(view);
    const std::uint16_t neutral = pixel_of(core::tinted(core::palette::neutral).surface);
    TEST_ASSERT_EQUAL_UINT16(neutral, pixel_at(live, 14 + 19, 73 + 19));
    TEST_ASSERT_EQUAL_UINT16(neutral, pixel_at(live, 14 + 19, 121 + 19));
}

void a_dimmed_device_row_draws_its_title_in_the_secondary_colour()
{
    core::View view;
    view.layout = Layout::List;
    view.title = "Bluetooth";
    core::ViewRow row;
    row.look = core::RowLook::Device;
    row.title = "Scanning…";
    row.icon = core::Icon::Bluetooth;
    view.rows = {row, row};
    view.focus = 1;
    draw_view(view);
    const Box title{46, 74, 120, 24};
    const std::uint16_t ink = lv_color_to_u16(ui::theme::ink);
    TEST_ASSERT_GREATER_THAN_size_t(0, count_of(live, title, ink));
    view.rows[0].dimmed = true;
    draw_view(view);
    TEST_ASSERT_EQUAL_size_t(0, count_of(live, title, ink));
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, {18, 84, 16, 16}));
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, title));
}

void device_rows_draw_a_bare_glyph_left_of_the_title()
{
    core::View view;
    view.layout = Layout::List;
    view.title = "Bluetooth";
    core::ViewRow device;
    device.look = core::RowLook::Device;
    device.title = "Aria Buds 2";
    device.detail = "Connected";
    device.icon = core::Icon::Bluetooth;
    core::ViewRow scan;
    scan.look = core::RowLook::Device;
    scan.title = "Scan for new devices";
    scan.icon = core::Icon::Plus;
    view.rows = {device, scan};
    draw_view(view);
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, {18, 84, 16, 16}));
    TEST_ASSERT_EQUAL_size_t(0, ink_in(live, {14, 70, 4, 44}));
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, {46, 74, 100, 20}));
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, {18, 132, 16, 16}));
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, {46, 124, 150, 24}));
}

std::int32_t pill_left(const Panel& panel)
{
    for (std::int32_t x = 0; x < width; ++x) {
        if (pixel_at(panel, x, 252) == pixel_of(core::palette::rule)) {
            return x;
        }
    }
    return -1;
}

void a_toast_draws_its_glyph_before_the_text_and_grows_to_hold_it()
{
    core::View view;
    view.layout = Layout::List;
    view.title = "Songs";
    view.toast = "Added to queue";
    draw_view(view);
    const std::int32_t plain = pill_left(live);
    TEST_ASSERT_GREATER_THAN_INT32(0, plain);
    view.toast_icon = core::Icon::QueueAdd;
    draw_view(view);
    const std::int32_t with_icon = pill_left(live);
    TEST_ASSERT_LESS_THAN_INT32(plain - 10, with_icon);
    TEST_ASSERT_GREATER_THAN_size_t(15, other_than(live, {with_icon + 12, 244, 16, 16}, pixel_of(core::palette::rule)));
}

core::View now_playing_view()
{
    core::View view;
    view.layout = Layout::NowPlaying;
    view.now_playing.title = "Coming Home";
    view.now_playing.artist = "Leon Bridges";
    view.now_playing.genre = "Soul";
    view.now_playing.state = "Playing";
    view.now_playing.length_ms = 200'000;
    return view;
}

void now_playing_draws_a_repeat_glyph_at_the_right_of_the_state_line_when_a_mode_is_set()
{
    core::View view = now_playing_view();
    draw_view(view);
    TEST_ASSERT_EQUAL_size_t(0, ink_in(live, {208, 202, 20, 20}));
    view.now_playing.mode = "Repeat all";
    draw_view(view);
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, {208, 202, 20, 20}));
}

void now_playing_draws_the_double_arrow_while_seeking()
{
    core::View view = now_playing_view();
    view.now_playing.seeking = true;
    draw_view(view);
    constexpr Box arrows{14, 205, ui::theme::state_icon, ui::theme::state_icon};
    const std::vector<std::uint16_t> seeking = picture_of(live, arrows);
    clear_to_ground();
    lv_obj_set_style_bg_color(live.screen(), ui::theme::color(view.tint.now_playing), LV_PART_MAIN);
    lv_obj_t* glyph = ui::icon(live.screen(), core::Icon::Seek, ui::theme::state_icon, ui::theme::color(view.tint.secondary));
    lv_obj_set_pos(glyph, arrows.x, arrows.y);
    live.refresh();
    TEST_ASSERT_GREATER_THAN_size_t(15, ink_in(live, arrows));
    TEST_ASSERT_TRUE(picture_of(live, arrows) == seeking);
}

class CountingCard final : public platform::Card {
public:
    [[nodiscard]] bool read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) const override
    {
        std::ranges::fill(out, std::uint8_t{0});
        if (file == "PLAYER/HEADER.BIN") {
            std::ranges::copy(std::string_view{"PKPL"}, out.begin());
            out[4] = 1;
        }
        if (file == "PLAYER/COV32.BIN" && offset == 0) {
            ++strip_cover_reads;
        }
        return true;
    }

    mutable int strip_cover_reads = 0;
};

void a_cover_that_stays_on_screen_is_not_evicted_while_others_come_and_go()
{
    const CountingCard card;
    const std::expected<core::Library, core::LibraryError> library = core::Library::open(card);
    TEST_ASSERT_TRUE(library.has_value());
    ui::Covers covers{[&library]() { return &*library; }};
    ui::Renderer renderer{live.screen(), covers};
    core::View view;
    view.layout = Layout::Page;
    view.strip = core::Strip{"Album", "Album, 400 songs", 0, std::nullopt, std::nullopt};
    for (std::uint16_t row = 0; row < 4; ++row) {
        view.rows.push_back(core::ViewRow{});
    }
    for (std::uint16_t step = 0; step < ui::Covers::capacity; ++step) {
        for (std::uint16_t row = 0; row < 4; ++row) {
            view.rows[row].cover = static_cast<std::uint16_t>(1 + 4 * step + row);
        }
        renderer.render(view);
        live.refresh();
    }
    TEST_ASSERT_NOT_NULL(covers.cover(ui::theme::strip_cover, 0));
    TEST_ASSERT_EQUAL_INT(1, card.strip_cover_reads);
    lv_obj_clean(live.screen());
}

}

void setUp()
{
}

void tearDown()
{
    lv_obj_clean(live.screen());
    lv_obj_clean(reference.screen());
}

int main()
{
    lv_init();
    live.create();
    reference.create();
    UNITY_BEGIN();
    RUN_TEST(drawing_an_unchanged_view_sends_nothing);
    RUN_TEST(moving_the_cursor_in_a_list_sends_only_the_two_rows_and_the_title_bar);
    RUN_TEST(moving_the_cursor_on_the_main_menu_sends_only_the_two_rows);
    RUN_TEST(a_second_of_playback_sends_only_the_progress_line);
    RUN_TEST(playback_that_moves_nothing_visible_sends_nothing);
    RUN_TEST(a_toast_appearing_and_leaving_sends_only_its_own_area);
    RUN_TEST(drawing_step_by_step_matches_drawing_from_scratch);
    RUN_TEST(drawing_arabic_step_by_step_matches_drawing_from_scratch);
    RUN_TEST(drawing_playback_seeking_and_screen_off_matches_drawing_from_scratch);
    RUN_TEST(every_icon_draws_ink_inside_its_own_box_and_differs_from_the_others);
    RUN_TEST(a_message_puts_its_glyph_above_a_left_aligned_heading);
    RUN_TEST(a_strip_without_a_cover_draws_its_glyph_on_a_tinted_tile);
    RUN_TEST(a_list_row_without_a_cover_draws_its_glyph_on_a_tile_that_follows_the_focus);
    RUN_TEST(a_genre_row_draws_its_mosaic_instead_of_the_note_and_the_note_only_when_the_mosaic_is_missing);
    RUN_TEST(an_all_songs_row_draws_the_list_glyph_without_a_mosaic);
    RUN_TEST(a_cover_row_without_a_glyph_keeps_its_neutral_tile_when_focused);
    RUN_TEST(a_dimmed_device_row_draws_its_title_in_the_secondary_colour);
    RUN_TEST(device_rows_draw_a_bare_glyph_left_of_the_title);
    RUN_TEST(a_toast_draws_its_glyph_before_the_text_and_grows_to_hold_it);
    RUN_TEST(now_playing_draws_a_repeat_glyph_at_the_right_of_the_state_line_when_a_mode_is_set);
    RUN_TEST(now_playing_draws_the_double_arrow_while_seeking);
    RUN_TEST(a_cover_that_stays_on_screen_is_not_evicted_while_others_come_and_go);
    return UNITY_END();
}
