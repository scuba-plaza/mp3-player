#include <unity.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/menu.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Action;
using core::Command;
using core::Menu;
using core::MenuState;
using core::Subject;
using core::Topic;

const core::PlayerGroup group{core::Repeat::Off, core::Sleep::Off};

std::vector<std::string> labels(const core::MenuPage& page)
{
    std::vector<std::string> out;
    for (const core::MenuRow& row : page.rows) {
        out.push_back(row.label + (row.value.empty() ? "" : "=" + row.value));
    }
    return out;
}

void assert_labels(const std::vector<std::string>& expected, const core::MenuPage& page)
{
    const std::vector<std::string> actual = labels(page);
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_EQUAL_STRING(expected[i].c_str(), actual[i].c_str());
    }
}

void assert_icon(std::optional<core::Icon> expected, const core::MenuPage& page)
{
    TEST_ASSERT_EQUAL_INT(expected.has_value(), page.icon.has_value());
    if (expected) {
        TEST_ASSERT_EQUAL_UINT8(static_cast<std::uint8_t>(*expected), static_cast<std::uint8_t>(*page.icon));
    }
}

void each_subject_lists_its_actions_then_the_player_group()
{
    const core::MenuPage song = core::context_page({Topic::Song, "Coming Home"}, group);
    TEST_ASSERT_EQUAL_STRING("Coming Home", song.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Song", song.subtitle.c_str());
    assert_labels({"Play next", "Add to queue", "Go to album", "Go to artist", "Repeat=Off", "Sleep timer=Off"}, song);
    assert_labels({"Play next", "Add to queue", "Go to artist", "Repeat=Off", "Sleep timer=Off"}, core::context_page({.topic = Topic::Song, .title = "Brooklyn", .has_album = false}, group));
    assert_labels({"Play album", "Play next", "Add to queue", "Go to artist", "Repeat=Off", "Sleep timer=Off"}, core::context_page({Topic::Album, "Static"}, group));
    assert_labels({"Play all", "Play next", "Add to queue", "Repeat=Off", "Sleep timer=Off"}, core::context_page({Topic::Artist, "Cora Vale"}, group));
    assert_labels({"Play", "Play next", "Add to queue", "Repeat=Off", "Sleep timer=Off"}, core::context_page({Topic::Playlist, "Road trip"}, group));
    assert_labels({"Go to album", "Go to artist", "Details", "Queue", "Repeat=Off", "Sleep timer=Off"}, core::context_page({Topic::PlayingSong, "Static"}, group));
    assert_labels({"Remove from queue", "Go to album", "Go to artist", "Clear queue", "Repeat=Off", "Sleep timer=Off"}, core::context_page({Topic::QueuedSong, "Wires"}, group));
    assert_labels({"Repeat=Off", "Sleep timer=Off"}, core::context_page({Topic::PlaylistsList, "Playlists"}, group));
    assert_labels({"Repeat=Off", "Sleep timer=Off"}, core::context_page({Topic::LetterJump, "Jump to letter"}, group));
}

void list_rows_offer_sort_with_its_current_value()
{
    const core::MenuPage songs = core::context_page({.topic = Topic::SongsList, .title = "Songs", .detail = "30 songs", .sort = core::Sort::Added}, group);
    TEST_ASSERT_EQUAL_STRING("List, 30 songs", songs.subtitle.c_str());
    assert_labels({"Sort=Recently added", "Play all", "Repeat=Off", "Sleep timer=Off"}, songs);
    assert_labels({"Sort=A to Z", "Repeat=Off", "Sleep timer=Off"}, core::context_page({.topic = Topic::AlbumsList, .title = "Albums", .detail = "7 albums"}, group));
}

void repeat_is_always_context_up_up_center()
{
    Menu menu{{Topic::Song, "Coming Home"}, group};
    menu.handle(Command::RowUp);
    menu.handle(Command::RowUp);
    TEST_ASSERT_TRUE(menu.handle(Command::Activate).state == MenuState::Open);
    TEST_ASSERT_EQUAL_STRING("Repeat", menu.page().title.c_str());
    TEST_ASSERT_EQUAL_STRING("Applies to every list", menu.page().subtitle.c_str());
    assert_labels({"Repeat off", "Repeat 1", "Repeat all", "Shuffle"}, menu.page());
    TEST_ASSERT_EQUAL_STRING("Loop the current song", menu.page().rows[1].hint.c_str());
    TEST_ASSERT_EQUAL_size_t(0, menu.page().focus);
    TEST_ASSERT_TRUE(menu.page().rows[0].selected);
    menu.handle(Command::RowDown);
    const core::MenuResult result = menu.handle(Command::Activate);
    TEST_ASSERT_TRUE(result.state == MenuState::Closed);
    TEST_ASSERT_TRUE(result.action == Action::Repeat);
    TEST_ASSERT_EQUAL(static_cast<int>(core::Repeat::One), result.value);
}

void back_goes_up_one_page_then_closes_and_context_closes_at_once()
{
    Menu menu{{Topic::Song, "Coming Home"}, group};
    menu.handle(Command::RowUp);
    menu.handle(Command::Activate);
    TEST_ASSERT_EQUAL_STRING("Sleep timer", menu.page().title.c_str());
    assert_labels({"Off", "15 minutes", "30 minutes", "45 minutes", "1 hour", "End of song"}, menu.page());
    TEST_ASSERT_TRUE(menu.handle(Command::Back).state == MenuState::Open);
    TEST_ASSERT_EQUAL_STRING("Coming Home", menu.page().title.c_str());
    TEST_ASSERT_EQUAL_size_t(5, menu.page().focus);
    const core::MenuResult closed = menu.handle(Command::Back);
    TEST_ASSERT_TRUE(closed.state == MenuState::Closed);
    TEST_ASSERT_FALSE(closed.action.has_value());

    Menu other{{Topic::Song, "Coming Home"}, group};
    other.handle(Command::RowUp);
    other.handle(Command::Activate);
    TEST_ASSERT_TRUE(other.handle(Command::CloseMenu).state == MenuState::Closed);
}

void running_an_action_closes_the_whole_menu()
{
    Menu menu{{Topic::Song, "Coming Home"}, group};
    const core::MenuResult result = menu.handle(Command::Activate);
    TEST_ASSERT_TRUE(result.state == MenuState::Closed);
    TEST_ASSERT_TRUE(result.action == Action::PlayNext);
}

void menu_pages_wrap_at_both_ends()
{
    Menu menu{{Topic::Artist, "Cora Vale"}, group};
    menu.handle(Command::RowUp);
    TEST_ASSERT_EQUAL_size_t(4, menu.page().focus);
    menu.handle(Command::RowDown);
    TEST_ASSERT_EQUAL_size_t(0, menu.page().focus);
}

void clear_queue_asks_first_with_focus_on_cancel()
{
    Menu menu{{.topic = Topic::QueuedSong, .title = "Wires", .detail = "7 songs after this one"}, group};
    menu.handle(Command::RowDown);
    menu.handle(Command::RowDown);
    menu.handle(Command::RowDown);
    TEST_ASSERT_TRUE(menu.handle(Command::Activate).state == MenuState::Open);
    TEST_ASSERT_EQUAL_STRING("Clear queue?", menu.page().title.c_str());
    TEST_ASSERT_EQUAL_STRING("7 songs after this one", menu.page().subtitle.c_str());
    TEST_ASSERT_EQUAL_STRING("Everything after the current song is removed.", menu.page().message.c_str());
    assert_labels({"Cancel", "Clear queue"}, menu.page());
    TEST_ASSERT_EQUAL_size_t(0, menu.page().focus);
    menu.handle(Command::Activate);
    TEST_ASSERT_EQUAL_STRING("Wires", menu.page().title.c_str());
    menu.handle(Command::Activate);
    menu.handle(Command::RowDown);
    const core::MenuResult result = menu.handle(Command::Activate);
    TEST_ASSERT_TRUE(result.state == MenuState::Closed);
    TEST_ASSERT_TRUE(result.action == Action::ClearQueue);
}

void sort_pages_offer_the_choices_of_their_list()
{
    Menu menu{{.topic = Topic::ArtistsList, .title = "Artists", .detail = "6 artists", .sort = core::Sort::Most}, group};
    menu.handle(Command::Activate);
    TEST_ASSERT_EQUAL_STRING("Sort artists", menu.page().title.c_str());
    TEST_ASSERT_EQUAL_STRING("Artists list", menu.page().subtitle.c_str());
    assert_labels({"A to Z", "Most songs"}, menu.page());
    TEST_ASSERT_EQUAL_size_t(1, menu.page().focus);
    menu.handle(Command::RowUp);
    const core::MenuResult result = menu.handle(Command::Activate);
    TEST_ASSERT_TRUE(result.action == Action::Sort);
    TEST_ASSERT_EQUAL(static_cast<int>(core::Sort::AZ), result.value);
}

void forget_device_asks_first()
{
    Menu menu{{Topic::PairedDevice, "Car speaker"}, group};
    TEST_ASSERT_EQUAL_STRING("Device, paired", menu.page().subtitle.c_str());
    menu.handle(Command::RowDown);
    menu.handle(Command::Activate);
    TEST_ASSERT_EQUAL_STRING("Forget device?", menu.page().title.c_str());
    TEST_ASSERT_EQUAL_STRING("Car speaker", menu.page().subtitle.c_str());
    assert_labels({"Cancel", "Forget device"}, menu.page());
}

void pages_carry_the_glyph_of_what_they_are_about()
{
    using core::Icon;
    assert_icon(Icon::Note, core::context_page({Topic::Genre, "Soul"}, group));
    assert_icon(Icon::List, core::context_page({Topic::SongsList, "Songs"}, group));
    assert_icon(Icon::Record, core::context_page({Topic::AlbumsList, "Albums"}, group));
    assert_icon(Icon::List, core::context_page({Topic::PlaylistsList, "Playlists"}, group));
    assert_icon(Icon::Sun, core::context_page({Topic::Brightness, "Brightness"}, group));
    assert_icon(Icon::Bluetooth, core::context_page({Topic::PairedDevice, "Car speaker"}, group));
    assert_icon(Icon::Bluetooth, core::context_page({Topic::ConnectedDevice, "Aria Buds 2"}, group));
    assert_icon(std::nullopt, core::context_page({Topic::Song, "Coming Home"}, group));
    assert_icon(std::nullopt, core::context_page({Topic::Setting, "Screen off"}, group));
    assert_icon(std::nullopt, core::context_page({Topic::ArtistsList, "Artists"}, group));
    assert_icon(Icon::Repeat, core::repeat_page(core::Repeat::Off));
    assert_icon(Icon::Moon, core::sleep_page(core::Sleep::Off));
    assert_icon(Icon::Sort, core::sort_page(core::Kind::Song, core::Sort::AZ));
    assert_icon(Icon::Sort, core::sort_page(core::Kind::Genre, core::Sort::AZ));
    assert_icon(Icon::Queue, core::confirm_page(Action::ClearQueue, {Topic::QueuedSong, "Wires"}));
    assert_icon(Icon::Bluetooth, core::confirm_page(Action::ForgetDevice, {Topic::PairedDevice, "Car speaker"}));
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(each_subject_lists_its_actions_then_the_player_group);
    RUN_TEST(list_rows_offer_sort_with_its_current_value);
    RUN_TEST(repeat_is_always_context_up_up_center);
    RUN_TEST(back_goes_up_one_page_then_closes_and_context_closes_at_once);
    RUN_TEST(running_an_action_closes_the_whole_menu);
    RUN_TEST(menu_pages_wrap_at_both_ends);
    RUN_TEST(clear_queue_asks_first_with_focus_on_cancel);
    RUN_TEST(sort_pages_offer_the_choices_of_their_list);
    RUN_TEST(forget_device_asks_first);
    RUN_TEST(pages_carry_the_glyph_of_what_they_are_about);
    return UNITY_END();
}
