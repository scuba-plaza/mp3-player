#include <unity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "core/app.hpp"
#include "core/key_recognizer.hpp"
#include "platform/fake_audio.hpp"
#include "platform/fake_bluetooth.hpp"
#include "platform/fake_clock.hpp"
#include "platform/folder_card.hpp"
#include "platform/memory_storage.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Key;
using core::Layout;
using core::Press;

const platform::FolderCard card{"fixtures/card"};

struct Rig {
    platform::FakeClock clock;
    platform::FakeAudio audio{clock, [](core::TrackId) { return 200'000U; }};
    core::Player player{audio, clock};
    platform::MemoryStorage storage;
    platform::FakeBluetooth bluetooth{clock, {"Aria Buds 2", "Car speaker", "Kitchen speaker"}, "Aria Buds 2", {"Aria Buds 2", "Car speaker", "Desk headset"}, {"Desk headset"}};
    bool card_present = true;
    const platform::Card* library_card = &card;
    core::App app{player, clock, storage, bluetooth, [this]() { return core::Card{card_present, core::Library::open(*library_card)}; }};

    Rig()
    {
        app.load();
    }

    void press(Key key, Press press = Press::Short)
    {
        app.handle({key, press});
    }

    void pass(std::uint32_t ms)
    {
        clock.advance(ms);
        app.tick();
    }

    core::View view() const
    {
        return app.view();
    }
};

void assert_text(const char* expected, const std::string& actual)
{
    TEST_ASSERT_EQUAL_STRING(expected, actual.c_str());
}

void assert_icon(core::Icon expected, const std::optional<core::Icon>& actual)
{
    TEST_ASSERT_TRUE(actual.has_value());
    TEST_ASSERT_EQUAL_UINT8(static_cast<std::uint8_t>(expected), static_cast<std::uint8_t>(*actual));
}

void main_menu_lists_the_library_with_counts_and_no_strip_when_nothing_plays()
{
    Rig rig;
    const core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::MainMenu);
    TEST_ASSERT_FALSE(view.playing_strip.has_value());
    TEST_ASSERT_EQUAL_size_t(6, view.rows.size());
    assert_text("Songs", view.rows[0].title);
    assert_text("30", view.rows[0].trailing);
    assert_text("Playlists", view.rows[4].title);
    assert_text("3", view.rows[4].trailing);
    assert_text("Settings", view.rows[5].title);
    assert_text("", view.rows[5].trailing);
    TEST_ASSERT_TRUE(view.focus == 0);
    rig.press(Key::Up);
    TEST_ASSERT_TRUE(rig.view().focus == 0);
    TEST_ASSERT_FALSE(rig.view().playing_strip_focused);
}

void center_opens_a_list_and_back_returns_to_the_same_row()
{
    Rig rig;
    rig.press(Key::Down);
    rig.press(Key::Center);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::List);
    assert_text("Artists", view.title);
    assert_text("1 / 6", view.position);
    assert_text("Amber Lanes", view.rows[0].title);
    assert_text("5 songs", view.rows[0].detail);
    rig.press(Key::Down);
    assert_text("2 / 6", rig.view().position);
    rig.press(Key::Back);
    view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::MainMenu);
    TEST_ASSERT_TRUE(view.focus == 1);
}

void lists_stop_at_their_ends_and_scroll_to_keep_the_focus_in_view()
{
    Rig rig;
    rig.press(Key::Center);
    rig.press(Key::Up);
    assert_text("1 / 30", rig.view().position);
    for (int i = 0; i < 6; ++i) {
        rig.press(Key::Down);
    }
    const core::View view = rig.view();
    assert_text("7 / 30", view.position);
    TEST_ASSERT_TRUE(view.focus.has_value());
    TEST_ASSERT_TRUE(*view.focus < 4);
    assert_text("Drift", view.rows[*view.focus].title);
}

void starting_a_song_plays_it_and_the_main_menu_gains_the_strip()
{
    Rig rig;
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Playing);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::NowPlaying);
    assert_text("Blue Station", rig.view().now_playing.title);
    TEST_ASSERT_EQUAL_size_t(28, rig.player.queue().upcoming().size());
    rig.press(Key::Back, Press::Long);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::MainMenu);
    TEST_ASSERT_TRUE(view.playing_strip.has_value());
    assert_text("Blue Station", *view.playing_strip);
    rig.press(Key::Up);
    TEST_ASSERT_TRUE(rig.view().playing_strip_focused);
    TEST_ASSERT_FALSE(rig.view().focus.has_value());
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::NowPlaying);
}

void without_a_card_or_library_center_checks_again()
{
    Rig rig;
    rig.card_present = false;
    rig.app.load();
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Message);
    assert_text("No memory card", rig.view().empty->title);
    assert_text("Insert the microSD card with your music.", rig.view().empty->body);
    assert_text("Aria Buds 2", rig.view().status.device);
    rig.press(Key::Down);
    rig.press(Key::Back, Press::Long);
    assert_text("No memory card", rig.view().empty->title);
    const platform::FolderCard empty{"fixtures"};
    rig.card_present = true;
    rig.library_card = &empty;
    rig.press(Key::Center);
    assert_text("No library found", rig.view().empty->title);
    assert_text("Copy your music library to the card.", rig.view().empty->body);
    rig.library_card = &card;
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::MainMenu);
}

void message_screens_carry_a_glyph_above_their_heading()
{
    {
        platform::FakeClock clock;
        platform::FakeAudio audio{clock, [](core::TrackId) { return 200'000U; }};
        core::Player player{audio, clock};
        platform::MemoryStorage storage;
        platform::FakeBluetooth bluetooth{clock, {}, std::nullopt, {}, {}};
        core::App app{player, clock, storage, bluetooth, []() { return core::Card{true, core::Library::open(card)}; }};
        assert_icon(core::Icon::Note, app.view().empty->icon);
    }
    Rig rig;
    rig.card_present = false;
    rig.app.load();
    assert_icon(core::Icon::Card, rig.view().empty->icon);
    const platform::FolderCard none{"fixtures"};
    rig.card_present = true;
    rig.library_card = &none;
    rig.press(Key::Center);
    assert_icon(core::Icon::Note, rig.view().empty->icon);
    rig.library_card = &card;
    rig.press(Key::Center);
    rig.press(Key::Power, Press::Long);
    assert_icon(core::Icon::Power, rig.view().empty->icon);
}

void the_screen_goes_off_after_30_s_and_power_wakes_it()
{
    Rig rig;
    rig.pass(29'900);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::MainMenu);
    rig.pass(100);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Off);
    rig.press(Key::Down);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Off);
    rig.press(Key::Power);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::MainMenu);
    TEST_ASSERT_TRUE(rig.view().focus == 0);
    rig.press(Key::Power);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Off);
}

void the_backlight_is_off_whenever_the_screen_is()
{
    Rig rig;
    TEST_ASSERT_EQUAL_UINT8(60, rig.app.brightness());
    rig.pass(30'000);
    TEST_ASSERT_EQUAL_UINT8(0, rig.app.brightness());
    rig.press(Key::VolumeUp);
    TEST_ASSERT_EQUAL_UINT8(0, rig.app.brightness());
    rig.press(Key::Power);
    TEST_ASSERT_EQUAL_UINT8(60, rig.app.brightness());
    rig.press(Key::Power);
    TEST_ASSERT_EQUAL_UINT8(0, rig.app.brightness());
    rig.press(Key::Power, Press::Long);
    TEST_ASSERT_EQUAL_UINT8(60, rig.app.brightness());
}

void with_the_screen_off_volume_keys_still_work_and_holding_them_skips()
{
    Rig rig;
    rig.press(Key::Center);
    rig.press(Key::Center);
    rig.press(Key::Power);
    rig.press(Key::VolumeUp);
    TEST_ASSERT_EQUAL_UINT8(65, rig.player.volume());
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Off);
    rig.press(Key::VolumeUp, Press::Long);
    TEST_ASSERT_EQUAL_UINT8(65, rig.player.volume());
    TEST_ASSERT_EQUAL_size_t(28, rig.player.queue().upcoming().size());
}

struct Boot {
    explicit Boot(platform::MemoryStorage& storage, bool present = true)
        : app{player, clock, storage, bluetooth, [present]() { return core::Card{present, core::Library::open(card)}; }}
    {
        app.load();
    }

    platform::FakeClock clock;
    platform::FakeAudio audio{clock, [](core::TrackId) { return 200'000U; }};
    core::Player player{audio, clock};
    platform::FakeBluetooth bluetooth{clock, {"Aria Buds 2"}, "Aria Buds 2", {"Aria Buds 2"}, {}};
    core::App app;
};

void open(Rig& rig, int main_row, int row)
{
    for (int i = 0; i < main_row; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    for (int i = 0; i < row; ++i) {
        rig.press(Key::Down);
    }
}

void an_artist_page_offers_all_songs_then_the_albums()
{
    Rig rig;
    open(rig, 1, 1);
    rig.press(Key::Center);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::Page);
    assert_text("Bruno Castell", view.strip->title);
    assert_text("Artist, 5 songs", view.strip->kind);
    assert_text("All songs", view.rows[0].title);
    assert_text("5 songs", view.rows[0].detail);
    assert_text("Night Train", view.rows[1].title);
    assert_text("4 songs", view.rows[1].detail);
    rig.press(Key::Center);
    view = rig.view();
    assert_text("Bruno Castell", view.strip->title);
    TEST_ASSERT_EQUAL_size_t(5, view.rows.size());
    assert_text("Night Train", view.rows[0].title);
    rig.press(Key::Back);
    rig.press(Key::Down);
    rig.press(Key::Center);
    view = rig.view();
    assert_text("Night Train", view.strip->title);
    assert_text("Album, 4 songs", view.strip->kind);
    TEST_ASSERT_TRUE(view.size == core::RowSize::Medium);
    TEST_ASSERT_TRUE(view.rows[0].look == core::RowLook::Track);
    TEST_ASSERT_EQUAL(1, view.rows[0].number);
    assert_text("2:35", view.rows[0].trailing);
}

void center_in_an_album_plays_from_that_track_and_the_album_follows()
{
    Rig rig;
    open(rig, 2, 2);
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Center);
    assert_text("Blue Station", rig.view().now_playing.title);
    TEST_ASSERT_EQUAL_size_t(2, rig.player.queue().upcoming().size());
}

void an_empty_playlist_says_so()
{
    Rig rig;
    open(rig, 4, 2);
    rig.press(Key::Center);
    const core::View view = rig.view();
    assert_text("Night drive", view.strip->title);
    assert_text("Playlist, 0 songs", view.strip->kind);
    TEST_ASSERT_TRUE(view.rows.empty());
    assert_text("No songs yet", view.empty->title);
    assert_text("Add songs to this playlist on your computer, then copy the library again.", view.empty->body);
    assert_icon(core::Icon::Note, view.empty->icon);
}

void letter_jump_moves_over_the_grid_and_center_jumps_to_the_first_name()
{
    Rig rig;
    open(rig, 0, 0);
    rig.press(Key::Left);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::LetterJump);
    assert_text("Songs", view.letters.list);
    TEST_ASSERT_EQUAL_size_t(1, view.letters.focus);
    TEST_ASSERT_FALSE(view.letters.enabled[0]);
    TEST_ASSERT_TRUE(view.letters.enabled[1]);
    assert_text("5 songs", view.letters.count);
    assert_text("Barn Dance", view.letters.preview_rows[0].title);
    TEST_ASSERT_TRUE(view.letters.preview_rows[0].cover == 2);
    rig.press(Key::Down);
    TEST_ASSERT_EQUAL_size_t(8, rig.view().letters.focus);
    rig.press(Key::Up);
    rig.press(Key::Right);
    rig.press(Key::Right);
    rig.press(Key::Right);
    TEST_ASSERT_EQUAL_size_t(4, rig.view().letters.focus);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::LetterJump);
    rig.press(Key::Left);
    rig.press(Key::Center);
    view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::List);
    assert_text("7 / 30", view.position);
    rig.press(Key::Left);
    rig.press(Key::Back);
    assert_text("7 / 30", rig.view().position);
}

void holding_down_scrolls_fast_with_a_letter_bubble_until_release()
{
    Rig rig;
    open(rig, 0, 0);
    rig.press(Key::Down, Press::Long);
    for (int i = 0; i < 9; ++i) {
        rig.press(Key::Down, Press::Repeat);
    }
    core::View view = rig.view();
    assert_text("11 / 30", view.position);
    TEST_ASSERT_TRUE(view.bubble == 'K');
    rig.press(Key::Down, Press::LongRelease);
    TEST_ASSERT_FALSE(rig.view().bubble.has_value());
}

void right_opens_the_details_of_the_row()
{
    Rig rig;
    open(rig, 1, 1);
    rig.press(Key::Right);
    const core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::Page);
    assert_text("Bruno Castell", view.strip->title);
    assert_text("Artist details", view.strip->kind);
    TEST_ASSERT_TRUE(view.size == core::RowSize::Small);
    TEST_ASSERT_TRUE(view.rows[0].look == core::RowLook::Details);
    assert_text("Songs", view.rows[0].title);
    assert_text("5", view.rows[0].detail);
    TEST_ASSERT_FALSE(view.focus.has_value());
    rig.press(Key::Back);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::List);
}

void play_first_song(Rig& rig)
{
    rig.press(Key::Center);
    rig.press(Key::Center);
}

void the_next_start_keeps_volume_and_repeat_but_has_nothing_playing()
{
    Rig rig;
    play_first_song(rig);
    rig.press(Key::VolumeDown);
    rig.player.queue().set_repeat(core::Repeat::Shuffle);
    rig.press(Key::Power, Press::Long);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Message);
    assert_text("Powering off", rig.view().empty->title);
    assert_text("", rig.view().empty->body);
    TEST_ASSERT_TRUE(rig.app.powered_off());

    Boot boot{rig.storage};
    TEST_ASSERT_FALSE(boot.app.view().playing_strip.has_value());
    TEST_ASSERT_TRUE(boot.player.state() == core::PlayState::Stopped);
    TEST_ASSERT_EQUAL_UINT8(55, boot.player.volume());
    TEST_ASSERT_TRUE(boot.player.queue().repeat() == core::Repeat::Shuffle);
}

void run(Rig& rig, core::KeyRecognizer& keys, std::uint32_t ms)
{
    for (std::uint32_t passed = 0; passed < ms; passed += 5) {
        rig.pass(5);
        for (const core::KeyEvent event : keys.take(rig.clock.now_ms())) {
            rig.app.handle(event);
        }
    }
}

std::string position_after(Rig& rig, core::KeyRecognizer& keys, std::uint32_t ms)
{
    run(rig, keys, ms);
    return rig.view().position;
}

void a_held_down_key_keeps_scrolling_while_the_volume_is_tapped_and_held()
{
    Rig rig;
    rig.press(Key::Center);
    core::KeyRecognizer keys;
    keys.press(Key::Down, rig.clock.now_ms());
    const std::string started = position_after(rig, keys, 700);
    const std::uint8_t volume = rig.player.volume();

    keys.press(Key::VolumeUp, rig.clock.now_ms());
    run(rig, keys, 80);
    keys.release(Key::VolumeUp, rig.clock.now_ms());
    const std::string after_tap = position_after(rig, keys, 300);
    const std::uint8_t tapped = rig.player.volume();
    TEST_ASSERT_TRUE(tapped > volume);
    TEST_ASSERT_TRUE(after_tap != started);

    keys.press(Key::VolumeDown, rig.clock.now_ms());
    const std::string during_hold = position_after(rig, keys, 900);
    TEST_ASSERT_TRUE(rig.player.volume() < tapped);
    TEST_ASSERT_TRUE(during_hold != after_tap);
    keys.release(Key::VolumeDown, rig.clock.now_ms());
    const std::string after_hold = position_after(rig, keys, 300);
    TEST_ASSERT_TRUE(after_hold != during_hold);

    keys.release(Key::Down, rig.clock.now_ms());
    const std::string released = position_after(rig, keys, 0);
    assert_text(released.c_str(), position_after(rig, keys, 1000));
}

void holding_right_seeks_forward_then_faster_and_release_plays_from_there()
{
    Rig rig;
    play_first_song(rig);
    rig.press(Key::Right, Press::Long);
    TEST_ASSERT_TRUE(rig.view().now_playing.seeking);
    TEST_ASSERT_EQUAL_UINT32(1250, rig.player.position_ms());
    for (int i = 0; i < 23; ++i) {
        rig.press(Key::Right, Press::Repeat);
    }
    TEST_ASSERT_EQUAL_UINT32(30'000, rig.player.position_ms());
    rig.press(Key::Right, Press::Repeat);
    TEST_ASSERT_EQUAL_UINT32(33'750, rig.player.position_ms());
    rig.press(Key::Right, Press::LongRelease);
    TEST_ASSERT_FALSE(rig.view().now_playing.seeking);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Playing);
}

void now_playing_shows_the_mode_only_when_repeat_is_not_off()
{
    Rig rig;
    play_first_song(rig);
    assert_text("", rig.view().now_playing.mode);
    rig.player.queue().set_repeat(core::Repeat::All);
    assert_text("Repeat all", rig.view().now_playing.mode);
    assert_text("Cora Vale", rig.view().now_playing.artist);
    assert_text("Folk", rig.view().now_playing.genre);
}

void up_and_down_on_now_playing_show_the_volume_bar_for_a_moment()
{
    Rig rig;
    play_first_song(rig);
    rig.press(Key::Up);
    TEST_ASSERT_TRUE(rig.view().volume == 65);
    rig.pass(1600);
    TEST_ASSERT_FALSE(rig.view().volume.has_value());
}

void a_volume_change_from_the_headphones_shows_the_volume_bar_for_a_moment()
{
    Rig rig;
    play_first_song(rig);
    rig.player.volume_from_headphones(40);
    rig.pass(0);
    TEST_ASSERT_TRUE(rig.view().volume == 40);
    rig.pass(1600);
    TEST_ASSERT_FALSE(rig.view().volume.has_value());
    rig.player.volume_from_headphones(40);
    rig.pass(0);
    TEST_ASSERT_FALSE(rig.view().volume.has_value());
}

void losing_the_headphones_pauses_with_a_toast_and_play_is_refused_until_they_return()
{
    Rig rig;
    play_first_song(rig);
    rig.bluetooth.disconnect();
    rig.pass(25);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Paused);
    assert_text("Headphones disconnected", *rig.view().toast);
    assert_icon(core::Icon::Bluetooth, rig.view().toast_icon);
    TEST_ASSERT_FALSE(rig.view().status.connected);
    rig.pass(1600);
    TEST_ASSERT_FALSE(rig.view().toast.has_value());
    rig.press(Key::Back);
    rig.press(Key::Down);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::List);
    assert_text("Connect headphones to play", *rig.view().toast);
    assert_icon(core::Icon::Bluetooth, rig.view().toast_icon);
    rig.bluetooth.connect("Aria Buds 2");
    rig.pass(2000);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Playing);
}

void low_battery_warns_once_at_10_and_once_at_5()
{
    Rig rig;
    rig.app.set_battery(11);
    TEST_ASSERT_FALSE(rig.view().toast.has_value());
    rig.app.set_battery(10);
    assert_text("Battery low: 10%", *rig.view().toast);
    assert_icon(core::Icon::Power, rig.view().toast_icon);
    rig.pass(1600);
    rig.app.set_battery(10);
    rig.app.set_battery(9);
    TEST_ASSERT_FALSE(rig.view().toast.has_value());
    rig.app.set_battery(5);
    assert_text("Battery low: 5%", *rig.view().toast);
    TEST_ASSERT_EQUAL_UINT8(5, rig.view().status.battery);
}

void the_sleep_timer_ending_pauses_with_a_toast_then_powers_off()
{
    Rig rig;
    play_first_song(rig);
    rig.player.set_sleep(core::Sleep::Minutes15);
    rig.pass(15 * 60'000);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Paused);
    assert_text("Sleep timer ended", *rig.view().toast);
    assert_icon(core::Icon::Moon, rig.view().toast_icon);
    TEST_ASSERT_FALSE(rig.app.powered_off());
    rig.press(Key::VolumeDown);
    rig.pass(1600);
    TEST_ASSERT_TRUE(rig.app.powered_off());
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Message);
    assert_text("Powering off", rig.view().empty->title);
    Boot boot{rig.storage};
    TEST_ASSERT_EQUAL_UINT8(55, boot.player.volume());
}

void context_on_a_song_opens_its_page_and_add_to_queue_closes_with_a_toast()
{
    Rig rig;
    play_first_song(rig);
    rig.press(Key::Back);
    rig.press(Key::Down);
    rig.press(Key::Context);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::MenuPage);
    assert_text("Blue Station", view.strip->title);
    assert_text("Song", view.strip->kind);
    assert_text("Play next", view.rows[0].title);
    TEST_ASSERT_TRUE(view.group_at == 4);
    assert_text("Off", view.rows[4].trailing);
    TEST_ASSERT_TRUE(view.rows[4].chevron);
    TEST_ASSERT_FALSE(view.rows[0].chevron);
    rig.press(Key::Down);
    rig.press(Key::Center);
    view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::List);
    assert_text("Added to queue", *view.toast);
    assert_icon(core::Icon::QueueAdd, view.toast_icon);
    TEST_ASSERT_EQUAL_UINT32(6, rig.player.queue().upcoming()[0].track);
    TEST_ASSERT_TRUE(rig.player.queue().upcoming()[0].by_hand);
}

void repeat_is_context_up_up_center_on_any_screen()
{
    Rig rig;
    play_first_song(rig);
    rig.press(Key::Center, Press::Long);
    rig.press(Key::Up);
    rig.press(Key::Up);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().size == core::RowSize::Large);
    TEST_ASSERT_TRUE(rig.view().rows[0].look == core::RowLook::Choice);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::NowPlaying);
    assert_text("Repeat all", rig.view().now_playing.mode);
}

void choosing_a_sort_reorders_the_list_and_turns_off_the_letter_jump()
{
    Rig rig;
    rig.press(Key::Context);
    assert_text("List, 30 songs", rig.view().strip->kind);
    rig.press(Key::Center);
    assert_text("Sort songs", rig.view().strip->title);
    TEST_ASSERT_TRUE(rig.view().size == core::RowSize::Small);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::MainMenu);
    rig.press(Key::Center);
    assert_text("Brooklyn", rig.view().rows[0].title);
    rig.press(Key::Left);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::List);
}

void go_to_artist_from_now_playing_opens_the_artist_page()
{
    Rig rig;
    play_first_song(rig);
    rig.press(Key::Context);
    assert_text("Song, now playing", rig.view().strip->kind);
    rig.press(Key::Down);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::Page);
    assert_text("Cora Vale", rig.view().strip->title);
}

void the_queue_lists_the_song_then_hand_queued_songs_then_the_rest_of_the_list()
{
    Rig rig;
    play_first_song(rig);
    rig.player.queue().add_to_queue(15);
    rig.press(Key::Context);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Center);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::List);
    assert_text("Queue", view.title);
    assert_text("1 / 31", view.position);
    assert_text("Barn Dance", view.rows[0].title);
    assert_text("Playing now", view.rows[0].detail);
    assert_text("Static", view.rows[1].title);
    assert_text("Queued", view.rows[1].detail);
    TEST_ASSERT_TRUE(view.rows[2].look == core::RowLook::Label);
    assert_text("Next from Songs", view.rows[2].title);
    assert_text("Blue Station", view.rows[3].title);
    rig.press(Key::Down);
    rig.press(Key::Down);
    assert_text("3 / 31", rig.view().position);
    assert_text("Blue Station", rig.view().rows[*rig.view().focus].title);
    rig.press(Key::Context);
    assert_text("Song, in the queue", rig.view().strip->kind);
    rig.press(Key::Center);
    TEST_ASSERT_EQUAL_size_t(29, rig.player.queue().upcoming().size());
    rig.press(Key::Up);
    rig.press(Key::Center);
    assert_text("Static", rig.view().now_playing.title);
}

void clearing_the_queue_asks_first_and_leaves_nothing_next()
{
    Rig rig;
    play_first_song(rig);
    rig.press(Key::Context);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Context);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    core::View view = rig.view();
    assert_text("Clear queue?", view.strip->title);
    assert_text("29 songs after this one", view.strip->kind);
    assert_text("Everything after the current song is removed.", view.note);
    rig.press(Key::Down);
    rig.press(Key::Center);
    view = rig.view();
    assert_text("Queue", view.title);
    TEST_ASSERT_EQUAL_size_t(1, view.rows.size());
    assert_text("Nothing is next", view.empty->title);
    assert_text("", view.empty->body);
    assert_icon(core::Icon::Queue, view.empty->icon);
}

void open_settings(Rig& rig)
{
    for (int i = 0; i < 5; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
}

void a_burst_of_volume_changes_is_written_once_after_it_settles()
{
    Rig rig;
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::VolumeDown);
        rig.pass(10);
        rig.pass(4'000);
    }
    TEST_ASSERT_EQUAL_size_t(0, rig.storage.writes());
    rig.pass(1'000);
    TEST_ASSERT_EQUAL_size_t(1, rig.storage.writes());
    {
        Boot boot{rig.storage};
        TEST_ASSERT_EQUAL_UINT8(45, boot.player.volume());
    }
    rig.pass(60'000);
    rig.press(Key::Power, Press::Long);
    TEST_ASSERT_EQUAL_size_t(1, rig.storage.writes());
}

void a_failed_write_is_tried_again_after_the_next_settle_time()
{
    Rig rig;
    rig.storage.fail_writes(true);
    rig.press(Key::VolumeDown);
    rig.pass(10);
    rig.pass(5'000);
    TEST_ASSERT_EQUAL_size_t(1, rig.storage.attempts());
    rig.pass(4'000);
    TEST_ASSERT_EQUAL_size_t(1, rig.storage.attempts());
    rig.storage.fail_writes(false);
    rig.pass(1'100);
    TEST_ASSERT_EQUAL_size_t(1, rig.storage.writes());
    Boot boot{rig.storage};
    TEST_ASSERT_EQUAL_UINT8(55, boot.player.volume());
}

void nothing_is_written_when_nothing_changed()
{
    Rig rig;
    rig.press(Key::VolumeDown);
    rig.pass(1'000);
    rig.press(Key::VolumeUp);
    rig.pass(10'000);
    rig.pass(10'000);
    open_settings(rig);
    rig.press(Key::Down);
    rig.press(Key::Center);
    rig.press(Key::Center);
    rig.press(Key::Power, Press::Long);
    TEST_ASSERT_EQUAL_size_t(0, rig.storage.writes());
}

void without_a_card_the_saved_volume_is_left_alone()
{
    Rig rig;
    rig.press(Key::VolumeDown);
    rig.press(Key::Power, Press::Long);
    {
        Boot without{rig.storage, false};
        without.app.handle({Key::VolumeDown, Press::Short});
        without.clock.advance(10'000);
        without.app.tick();
        without.clock.advance(10'000);
        without.app.tick();
        without.app.handle({Key::Power, Press::Long});
    }
    Boot with{rig.storage};
    TEST_ASSERT_EQUAL_UINT8(55, with.player.volume());
}

void saved_values_out_of_range_are_held_within_it()
{
    platform::MemoryStorage storage;
    storage.write("SETTINGS", std::array<std::uint8_t, 8>{2, 1, 0, 0, 0, 0, 200, 9});
    Boot boot{storage};
    TEST_ASSERT_EQUAL_UINT8(100, boot.player.volume());
    TEST_ASSERT_TRUE(boot.player.queue().repeat() == core::Repeat::Shuffle);
}

void settings_lists_bluetooth_first_and_shows_each_value()
{
    Rig rig;
    open_settings(rig);
    const core::View view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::List);
    assert_text("Settings", view.title);
    TEST_ASSERT_TRUE(view.size == core::RowSize::Medium);
    assert_text("Bluetooth", view.rows[0].title);
    assert_text("Aria Buds 2", view.rows[0].trailing);
    TEST_ASSERT_TRUE(view.rows[0].chevron);
    assert_text("Brightness", view.rows[1].title);
    assert_text("60%", view.rows[1].trailing);
    assert_text("Screen off", view.rows[2].title);
    assert_text("30 s", view.rows[2].trailing);
    assert_text("Library", view.rows[3].title);
    assert_text("30 songs", view.rows[3].trailing);
    assert_text("About", view.rows[4].title);
}

void brightness_changes_only_when_a_value_is_chosen()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Down);
    rig.press(Key::Center);
    core::View view = rig.view();
    assert_text("Brightness", view.title);
    TEST_ASSERT_TRUE(view.rows[0].look == core::RowLook::Choice);
    TEST_ASSERT_TRUE(view.focus == 2);
    rig.press(Key::Down);
    TEST_ASSERT_EQUAL_UINT8(60, rig.app.brightness());
    TEST_ASSERT_TRUE(rig.view().rows[2].selected);
    rig.press(Key::Back);
    TEST_ASSERT_EQUAL_UINT8(60, rig.app.brightness());
    rig.press(Key::Center);
    rig.press(Key::Up);
    TEST_ASSERT_EQUAL_UINT8(60, rig.app.brightness());
    rig.press(Key::Center);
    TEST_ASSERT_EQUAL_UINT8(40, rig.app.brightness());
    assert_text("Settings", rig.view().title);
    assert_text("40%", rig.view().rows[1].trailing);
}

void screen_off_never_keeps_the_screen_on_and_is_remembered()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Center);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    assert_text("Never", rig.view().rows[2].trailing);
    rig.pass(120'000);
    TEST_ASSERT_TRUE(rig.view().layout == Layout::List);

    platform::FakeClock clock;
    platform::FakeAudio audio{clock, [](core::TrackId) { return 200'000U; }};
    core::Player player{audio, clock};
    platform::FakeBluetooth bluetooth{clock, {}, std::nullopt, {}, {}};
    core::App next{player, clock, rig.storage, bluetooth, []() { return core::Card{true, core::Library::open(card)}; }};
    next.load();
    clock.advance(120'000);
    next.tick();
    TEST_ASSERT_TRUE(next.view().layout == Layout::MainMenu);
}

void a_setting_can_be_reset_to_its_default_from_its_menu()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Down);
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Center);
    rig.press(Key::Context);
    assert_text("Setting, 80%", rig.view().strip->kind);
    rig.press(Key::Center);
    assert_text("60%", rig.view().rows[1].trailing);
    assert_text("Brightness reset to 60%", *rig.view().toast);
    TEST_ASSERT_FALSE(rig.view().toast_icon.has_value());
}

void library_and_about_are_read_only_details()
{
    Rig rig;
    open_settings(rig);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    core::View view = rig.view();
    assert_text("Library", view.title);
    assert_text("Songs", view.rows[0].title);
    assert_text("30", view.rows[0].detail);
    assert_text("Playlists", view.rows[4].title);
    rig.press(Key::Back);
    rig.press(Key::Down);
    rig.press(Key::Center);
    view = rig.view();
    assert_text("About", view.title);
    assert_text("Version", view.rows[0].title);
    assert_text("0.1", view.rows[0].detail);
}

void rows_and_strips_carry_a_glyph_where_the_design_has_one()
{
    Rig rig;
    open(rig, 3, 0);
    assert_icon(core::Icon::Note, rig.view().rows[0].icon);
    rig.press(Key::Center);
    assert_icon(core::Icon::Note, rig.view().strip->icon);
    rig.press(Key::Back);
    rig.press(Key::Right);
    assert_icon(core::Icon::Note, rig.view().strip->icon);

    Rig artist;
    open(artist, 1, 0);
    TEST_ASSERT_FALSE(artist.view().rows[0].icon.has_value());
    artist.press(Key::Center);
    assert_text("All songs", artist.view().rows[0].title);
    assert_icon(core::Icon::List, artist.view().rows[0].icon);
    TEST_ASSERT_FALSE(artist.view().rows[1].icon.has_value());
    TEST_ASSERT_FALSE(artist.view().strip->icon.has_value());

    Rig songs;
    open(songs, 0, 0);
    TEST_ASSERT_FALSE(songs.view().rows[0].icon.has_value());
}

void an_empty_playlist_shows_a_list_glyph_instead_of_a_mosaic()
{
    Rig rig;
    open(rig, 4, 2);
    rig.press(Key::Center);
    const core::View view = rig.view();
    assert_icon(core::Icon::List, view.strip->icon);
    TEST_ASSERT_FALSE(view.strip->mosaic.has_value());
}

void context_menus_show_the_glyph_of_their_subject()
{
    const auto strip_icon = [](int main_row, int focus_row) {
        Rig rig;
        for (int i = 0; i < main_row; ++i) {
            rig.press(Key::Down);
        }
        if (focus_row >= 0) {
            rig.press(Key::Center);
            for (int i = 0; i < focus_row; ++i) {
                rig.press(Key::Down);
            }
        }
        rig.press(Key::Context);
        return rig.view().strip->icon;
    };
    assert_icon(core::Icon::Note, strip_icon(0, -1));
    TEST_ASSERT_FALSE(strip_icon(1, -1).has_value());
    assert_icon(core::Icon::Record, strip_icon(2, -1));
    assert_icon(core::Icon::List, strip_icon(4, -1));
    assert_icon(core::Icon::Note, strip_icon(3, 0));
    TEST_ASSERT_FALSE(strip_icon(0, 0).has_value());

    Rig settings;
    open_settings(settings);
    settings.press(Key::Down);
    settings.press(Key::Center);
    settings.press(Key::Context);
    assert_icon(core::Icon::Sun, settings.view().strip->icon);
    settings.press(Key::Context);
    settings.press(Key::Back);
    settings.press(Key::Down);
    settings.press(Key::Center);
    settings.press(Key::Context);
    TEST_ASSERT_FALSE(settings.view().strip->icon.has_value());
}

void choice_and_confirm_pages_show_their_glyph_on_the_strip()
{
    Rig rig;
    rig.press(Key::Context);
    rig.press(Key::Center);
    assert_icon(core::Icon::Sort, rig.view().strip->icon);
    rig.press(Key::Back);
    rig.press(Key::Up);
    rig.press(Key::Up);
    rig.press(Key::Center);
    assert_icon(core::Icon::Repeat, rig.view().strip->icon);
    rig.press(Key::Back);
    rig.press(Key::Down);
    rig.press(Key::Center);
    assert_icon(core::Icon::Moon, rig.view().strip->icon);
}

void the_device_menu_shows_a_bluetooth_glyph()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Center);
    rig.press(Key::Context);
    assert_icon(core::Icon::Bluetooth, rig.view().strip->icon);
}

void bluetooth_lists_devices_and_connects_a_paired_one()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Center);
    core::View view = rig.view();
    assert_text("Bluetooth", view.title);
    assert_text("Aria Buds 2", view.rows[0].title);
    assert_text("Connected", view.rows[0].detail);
    assert_text("Car speaker", view.rows[1].title);
    assert_text("Paired", view.rows[1].detail);
    assert_text("Scan for new devices", view.rows[3].title);
    for (std::size_t i = 0; i < 3; ++i) {
        TEST_ASSERT_TRUE(view.rows[i].look == core::RowLook::Device);
        assert_icon(core::Icon::Bluetooth, view.rows[i].icon);
    }
    TEST_ASSERT_TRUE(view.rows[3].look == core::RowLook::Device);
    assert_icon(core::Icon::Plus, view.rows[3].icon);
    rig.press(Key::Down);
    assert_text("Paired", rig.view().rows[1].detail);
    rig.press(Key::Center);
    rig.pass(1000);
    view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::Message);
    assert_text("Connecting", view.empty->title);
    assert_text("Car speaker", view.empty->body);
    assert_icon(core::Icon::Bluetooth, view.empty->icon);
    assert_text("Connecting…", view.status.device);
    TEST_ASSERT_TRUE(view.status.connected);
    rig.pass(1000);
    view = rig.view();
    assert_text("Bluetooth", view.title);
    assert_text("Car speaker", view.status.device);
    assert_text("Connected", view.rows[1].detail);
}

void a_device_out_of_reach_gives_up_after_15_s()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Center);
    rig.pass(15'000);
    core::View view = rig.view();
    assert_text("Couldn't connect", view.empty->title);
    assert_text("Check that the headphones are on and close by.", view.empty->body);
    assert_icon(core::Icon::Bluetooth, view.empty->icon);
    TEST_ASSERT_FALSE(view.status.connected);
    rig.press(Key::Back);
    assert_text("Bluetooth", rig.view().title);
}

void scanning_finds_new_devices_and_center_pairs_one()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Center);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    rig.pass(1000);
    core::View view = rig.view();
    assert_text("Desk headset", view.rows[3].title);
    assert_text("New", view.rows[3].detail);
    TEST_ASSERT_TRUE(view.rows[4].look == core::RowLook::Device);
    assert_text("Scanning…", view.rows[4].title);
    assert_icon(core::Icon::Bluetooth, view.rows[3].icon);
    assert_icon(core::Icon::Bluetooth, view.rows[4].icon);
    TEST_ASSERT_TRUE(view.rows[4].dimmed);
    TEST_ASSERT_FALSE(view.rows[3].dimmed);
    rig.press(Key::Center);
    rig.pass(2000);
    assert_text("Desk headset", rig.view().status.device);
}

void forgetting_a_device_asks_first()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Context);
    assert_text("Device, paired", rig.view().strip->kind);
    rig.press(Key::Down);
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Center);
    const core::View view = rig.view();
    assert_text("Bluetooth", view.title);
    assert_text("Scan for new devices", view.rows[2].title);
}

void the_focus_bar_takes_the_tint_of_the_focused_cover()
{
    Rig rig;
    const auto library = core::Library::open(card);
    rig.press(Key::Center);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.rows[0].cover == 2);
    TEST_ASSERT_TRUE(view.tint.tint == library->tint(2));
    rig.press(Key::Back);
    rig.press(Key::Down);
    rig.press(Key::Center);
    view = rig.view();
    TEST_ASSERT_FALSE(view.rows[0].cover.has_value());
    TEST_ASSERT_TRUE(view.tint.tint == core::palette::neutral);
}

void rows_without_a_cover_take_the_tint_of_the_playing_song()
{
    Rig rig;
    const auto library = core::Library::open(card);
    play_first_song(rig);
    core::View view = rig.view();
    TEST_ASSERT_TRUE(view.now_playing.cover == 2);
    TEST_ASSERT_TRUE(view.tint.tint == library->tint(2));
    rig.press(Key::Back, Press::Long);
    view = rig.view();
    TEST_ASSERT_TRUE(view.playing_cover == 2);
    TEST_ASSERT_TRUE(view.tint.tint == library->tint(2));
    rig.press(Key::Down);
    rig.press(Key::Center);
    TEST_ASSERT_TRUE(rig.view().tint.tint == library->tint(2));
}

void playlists_show_their_mosaic_and_pages_their_cover()
{
    Rig rig;
    const auto library = core::Library::open(card);
    open(rig, 4, 0);
    TEST_ASSERT_TRUE((rig.view().rows[1].mosaic == core::Mosaic{core::Kind::Playlist, 1}));
    rig.press(Key::Back);
    rig.press(Key::Up);
    rig.press(Key::Up);
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Center);
    const core::View view = rig.view();
    assert_text("Harbor Lights", view.strip->title);
    TEST_ASSERT_TRUE(view.strip->cover == 0);
    TEST_ASSERT_TRUE(view.tint.tint == library->tint(0));
}

void artists_and_genres_show_their_mosaic_in_lists_and_on_their_page()
{
    const auto library = core::Library::open(card);
    for (const auto& [main_row, kind] : {std::pair{1, core::Kind::Artist}, std::pair{3, core::Kind::Genre}}) {
        Rig rig;
        open(rig, main_row, 1);
        const std::uint16_t second = core::List::all(*library, kind, core::Sort::AZ).index(*library, 1);
        TEST_ASSERT_TRUE((rig.view().rows[1].mosaic == core::Mosaic{kind, second}));
        TEST_ASSERT_FALSE(rig.view().rows[1].cover.has_value());
        rig.press(Key::Context);
        TEST_ASSERT_TRUE((rig.view().strip->mosaic == core::Mosaic{kind, second}));
        rig.press(Key::Context);
        rig.press(Key::Center);
        TEST_ASSERT_TRUE((rig.view().strip->mosaic == core::Mosaic{kind, second}));
        if (kind == core::Kind::Artist) {
            assert_text("All songs", rig.view().rows[0].title);
            TEST_ASSERT_FALSE(rig.view().rows[0].mosaic.has_value());
            assert_icon(core::Icon::List, rig.view().rows[0].icon);
        }
    }
}

void a_genre_keeps_its_note_for_a_tile_whose_mosaic_cannot_be_read()
{
    Rig genres;
    open(genres, 3, 1);
    assert_icon(core::Icon::Note, genres.view().rows[1].icon);
    genres.press(Key::Center);
    assert_icon(core::Icon::Note, genres.view().strip->icon);
}

void the_header_shows_the_headphones_before_and_without_a_card()
{
    platform::FakeClock clock;
    platform::FakeAudio audio{clock, [](core::TrackId) { return 200'000U; }};
    core::Player player{audio, clock};
    platform::MemoryStorage storage;
    platform::FakeBluetooth bluetooth{clock, {"Aria Buds 2"}, "Aria Buds 2", {"Aria Buds 2"}, {}};
    core::App app{player, clock, storage, bluetooth, []() { return core::Card{false, core::Library::open(card)}; }};
    assert_text("Connecting…", app.view().status.device);
    TEST_ASSERT_TRUE(app.view().status.connected);
    app.load();
    assert_text("No memory card", app.view().empty->title);
    assert_text("Aria Buds 2", app.view().status.device);
    TEST_ASSERT_TRUE(app.view().status.connected);
}


void adding_to_the_queue_without_headphones_and_nothing_playing_is_refused()
{
    Rig rig;
    rig.bluetooth.disconnect();
    rig.pass(100);
    open(rig, 0, 0);
    rig.press(Key::Context);
    rig.press(Key::Down);
    rig.press(Key::Center);
    assert_text("Connect headphones to play", *rig.view().toast);
    TEST_ASSERT_FALSE(rig.player.queue().current().has_value());
}


void open_queue(Rig& rig)
{
    play_first_song(rig);
    rig.press(Key::Context);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Center);
}

bool queued(const Rig& rig, core::TrackId track)
{
    return std::ranges::any_of(rig.player.queue().upcoming(), [track](const core::QueueEntry& entry) { return entry.track == track; });
}

void removing_the_last_queued_song_keeps_the_focus_on_a_real_row()
{
    Rig rig;
    open_queue(rig);
    for (int i = 0; i < 29; ++i) {
        rig.press(Key::Down);
    }
    assert_text("30 / 30", rig.view().position);
    rig.press(Key::Context);
    rig.press(Key::Center);
    core::View view = rig.view();
    assert_text("29 / 29", view.position);
    const std::string last = view.rows[*view.focus].title;
    rig.press(Key::Center);
    view = rig.view();
    TEST_ASSERT_TRUE(view.layout == Layout::NowPlaying);
    assert_text(last.c_str(), view.now_playing.title);
}

void a_song_ending_keeps_the_queue_focus_on_a_real_row()
{
    Rig rig;
    open_queue(rig);
    for (int i = 0; i < 29; ++i) {
        rig.press(Key::Down);
    }
    rig.pass(600'000);
    rig.press(Key::Power);
    assert_text("29 / 29", rig.view().position);
}

void removing_from_the_queue_removes_the_song_the_menu_was_opened_on()
{
    Rig rig;
    open_queue(rig);
    rig.press(Key::Down);
    rig.press(Key::Down);
    const core::TrackId target = rig.player.queue().upcoming()[1].track;
    rig.press(Key::Context);
    rig.pass(600'000);
    const core::TrackId other = rig.player.queue().upcoming()[1].track;
    rig.press(Key::Power);
    rig.press(Key::Center);
    TEST_ASSERT_FALSE(queued(rig, target));
    TEST_ASSERT_TRUE(queued(rig, other));
}


void adding_an_album_with_nothing_playing_names_it_in_the_queue()
{
    Rig rig;
    open(rig, 2, 0);
    rig.press(Key::Context);
    rig.press(Key::Down);
    rig.press(Key::Down);
    rig.press(Key::Center);
    rig.press(Key::Back, Press::Long);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Up);
    }
    rig.press(Key::Center);
    rig.press(Key::Context);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    const core::View view = rig.view();
    assert_text("Queue", view.title);
    TEST_ASSERT_TRUE(view.rows.size() > 1);
    assert_text("Next from Early Days", view.rows[1].title);
}


void holding_down_moves_through_menus_that_are_not_lists()
{
    Rig rig;
    rig.press(Key::Down, Press::Long);
    TEST_ASSERT_EQUAL_size_t(1, *rig.view().focus);
    rig.press(Key::Down, Press::Repeat);
    TEST_ASSERT_EQUAL_size_t(2, *rig.view().focus);
    rig.press(Key::Up, Press::Long);
    TEST_ASSERT_EQUAL_size_t(1, *rig.view().focus);
}

void forget_every_device(Rig& rig)
{
    for (const std::string& name : rig.bluetooth.paired()) {
        rig.bluetooth.forget(name);
    }
    rig.pass(25);
}

void with_no_paired_devices_the_bluetooth_focus_stays_on_a_row()
{
    Rig rig;
    forget_every_device(rig);
    open_settings(rig);
    rig.press(Key::Center);
    rig.press(Key::Center);
    for (int i = 0; i < 4; ++i) {
        rig.press(Key::Down);
    }
    rig.pass(1000);
    core::View view = rig.view();
    TEST_ASSERT_EQUAL_size_t(0, *view.focus);
    assert_text("Desk headset", view.rows[0].title);
    rig.press(Key::Down);
    rig.press(Key::Back);
    view = rig.view();
    TEST_ASSERT_TRUE(*view.focus < view.rows.size());
}

void going_home_stops_a_scan_and_cancels_a_connection()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Center);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    rig.press(Key::Back, Press::Long);
    rig.pass(1000);
    TEST_ASSERT_TRUE(rig.bluetooth.found().empty());
    open_settings(rig);
    rig.press(Key::Center);
    rig.press(Key::Down);
    rig.press(Key::Center);
    rig.press(Key::Back, Press::Long);
    rig.pass(3000);
    TEST_ASSERT_FALSE(rig.bluetooth.connected().has_value());
}

void a_newly_found_device_offers_to_pair_not_to_forget()
{
    Rig rig;
    open_settings(rig);
    rig.press(Key::Center);
    for (int i = 0; i < 3; ++i) {
        rig.press(Key::Down);
    }
    rig.press(Key::Center);
    rig.pass(1000);
    rig.press(Key::Context);
    const core::View view = rig.view();
    assert_text("Desk headset", view.strip->title);
    assert_text("Device, new", view.strip->kind);
    assert_text("Pair", view.rows[0].title);
    assert_text("Repeat", view.rows[1].title);
}

void two_views_are_equal_until_something_on_the_screen_changes()
{
    Rig rig;
    const core::View menu = rig.view();
    rig.pass(250);
    TEST_ASSERT_TRUE(menu == rig.view());
    rig.press(Key::Down);
    TEST_ASSERT_FALSE(menu == rig.view());
    rig.press(Key::Up);
    TEST_ASSERT_TRUE(menu == rig.view());
    rig.app.set_battery(50);
    TEST_ASSERT_FALSE(menu == rig.view());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(main_menu_lists_the_library_with_counts_and_no_strip_when_nothing_plays);
    RUN_TEST(center_opens_a_list_and_back_returns_to_the_same_row);
    RUN_TEST(lists_stop_at_their_ends_and_scroll_to_keep_the_focus_in_view);
    RUN_TEST(starting_a_song_plays_it_and_the_main_menu_gains_the_strip);
    RUN_TEST(without_a_card_or_library_center_checks_again);
    RUN_TEST(message_screens_carry_a_glyph_above_their_heading);
    RUN_TEST(rows_and_strips_carry_a_glyph_where_the_design_has_one);
    RUN_TEST(an_empty_playlist_shows_a_list_glyph_instead_of_a_mosaic);
    RUN_TEST(context_menus_show_the_glyph_of_their_subject);
    RUN_TEST(choice_and_confirm_pages_show_their_glyph_on_the_strip);
    RUN_TEST(the_device_menu_shows_a_bluetooth_glyph);
    RUN_TEST(the_screen_goes_off_after_30_s_and_power_wakes_it);
    RUN_TEST(the_backlight_is_off_whenever_the_screen_is);
    RUN_TEST(with_the_screen_off_volume_keys_still_work_and_holding_them_skips);
    RUN_TEST(the_next_start_keeps_volume_and_repeat_but_has_nothing_playing);
    RUN_TEST(a_burst_of_volume_changes_is_written_once_after_it_settles);
    RUN_TEST(a_failed_write_is_tried_again_after_the_next_settle_time);
    RUN_TEST(nothing_is_written_when_nothing_changed);
    RUN_TEST(without_a_card_the_saved_volume_is_left_alone);
    RUN_TEST(saved_values_out_of_range_are_held_within_it);
    RUN_TEST(an_artist_page_offers_all_songs_then_the_albums);
    RUN_TEST(center_in_an_album_plays_from_that_track_and_the_album_follows);
    RUN_TEST(an_empty_playlist_says_so);
    RUN_TEST(letter_jump_moves_over_the_grid_and_center_jumps_to_the_first_name);
    RUN_TEST(holding_down_scrolls_fast_with_a_letter_bubble_until_release);
    RUN_TEST(a_held_down_key_keeps_scrolling_while_the_volume_is_tapped_and_held);
    RUN_TEST(right_opens_the_details_of_the_row);
    RUN_TEST(holding_right_seeks_forward_then_faster_and_release_plays_from_there);
    RUN_TEST(now_playing_shows_the_mode_only_when_repeat_is_not_off);
    RUN_TEST(up_and_down_on_now_playing_show_the_volume_bar_for_a_moment);
    RUN_TEST(a_volume_change_from_the_headphones_shows_the_volume_bar_for_a_moment);
    RUN_TEST(losing_the_headphones_pauses_with_a_toast_and_play_is_refused_until_they_return);
    RUN_TEST(low_battery_warns_once_at_10_and_once_at_5);
    RUN_TEST(the_sleep_timer_ending_pauses_with_a_toast_then_powers_off);
    RUN_TEST(context_on_a_song_opens_its_page_and_add_to_queue_closes_with_a_toast);
    RUN_TEST(repeat_is_context_up_up_center_on_any_screen);
    RUN_TEST(choosing_a_sort_reorders_the_list_and_turns_off_the_letter_jump);
    RUN_TEST(go_to_artist_from_now_playing_opens_the_artist_page);
    RUN_TEST(the_queue_lists_the_song_then_hand_queued_songs_then_the_rest_of_the_list);
    RUN_TEST(clearing_the_queue_asks_first_and_leaves_nothing_next);
    RUN_TEST(settings_lists_bluetooth_first_and_shows_each_value);
    RUN_TEST(brightness_changes_only_when_a_value_is_chosen);
    RUN_TEST(screen_off_never_keeps_the_screen_on_and_is_remembered);
    RUN_TEST(a_setting_can_be_reset_to_its_default_from_its_menu);
    RUN_TEST(library_and_about_are_read_only_details);
    RUN_TEST(bluetooth_lists_devices_and_connects_a_paired_one);
    RUN_TEST(a_device_out_of_reach_gives_up_after_15_s);
    RUN_TEST(scanning_finds_new_devices_and_center_pairs_one);
    RUN_TEST(forgetting_a_device_asks_first);
    RUN_TEST(the_focus_bar_takes_the_tint_of_the_focused_cover);
    RUN_TEST(rows_without_a_cover_take_the_tint_of_the_playing_song);
    RUN_TEST(playlists_show_their_mosaic_and_pages_their_cover);
    RUN_TEST(artists_and_genres_show_their_mosaic_in_lists_and_on_their_page);
    RUN_TEST(a_genre_keeps_its_note_for_a_tile_whose_mosaic_cannot_be_read);
    RUN_TEST(the_header_shows_the_headphones_before_and_without_a_card);
    RUN_TEST(adding_to_the_queue_without_headphones_and_nothing_playing_is_refused);
    RUN_TEST(removing_the_last_queued_song_keeps_the_focus_on_a_real_row);
    RUN_TEST(a_song_ending_keeps_the_queue_focus_on_a_real_row);
    RUN_TEST(removing_from_the_queue_removes_the_song_the_menu_was_opened_on);
    RUN_TEST(adding_an_album_with_nothing_playing_names_it_in_the_queue);
    RUN_TEST(holding_down_moves_through_menus_that_are_not_lists);
    RUN_TEST(with_no_paired_devices_the_bluetooth_focus_stays_on_a_row);
    RUN_TEST(going_home_stops_a_scan_and_cancels_a_connection);
    RUN_TEST(a_newly_found_device_offers_to_pair_not_to_forget);
    RUN_TEST(two_views_are_equal_until_something_on_the_screen_changes);
    return UNITY_END();
}
