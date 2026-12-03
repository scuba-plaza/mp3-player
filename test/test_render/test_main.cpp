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

#include "core/app.hpp"
#include "core/library.hpp"
#include "platform/fake_audio.hpp"
#include "platform/fake_bluetooth.hpp"
#include "platform/fake_clock.hpp"
#include "platform/folder_card.hpp"
#include "platform/memory_storage.hpp"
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
    view.strip = core::Strip{"Album", "Album, 400 songs", 0, std::nullopt};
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
    RUN_TEST(a_cover_that_stays_on_screen_is_not_evicted_while_others_come_and_go);
    return UNITY_END();
}
