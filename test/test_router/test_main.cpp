#include <unity.h>

#include <cstddef>
#include <cstdio>
#include <vector>

#include "core/router.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Command;
using core::Key;
using core::Press;
using core::Screen;

struct Cell {
    Screen screen;
    Key key;
    Press press;
    Command command;
};

constexpr Screen browsing = Screen::Browsing;
constexpr Screen playing = Screen::NowPlaying;
constexpr Screen menu = Screen::MenuPage;
constexpr Screen letters = Screen::LetterJump;

const std::vector<Cell> key_map{
    {browsing, Key::Up, Press::Short, Command::RowUp},
    {browsing, Key::Up, Press::Long, Command::FastScrollUp},
    {browsing, Key::Up, Press::Repeat, Command::FastScrollUp},
    {browsing, Key::Up, Press::LongRelease, Command::FastScrollEnd},
    {playing, Key::Up, Press::Short, Command::VolumeUp},
    {playing, Key::Up, Press::Repeat, Command::VolumeUp},
    {menu, Key::Up, Press::Short, Command::RowUp},
    {menu, Key::Up, Press::Repeat, Command::RowUp},
    {letters, Key::Up, Press::Short, Command::LetterUp},

    {browsing, Key::Down, Press::Short, Command::RowDown},
    {browsing, Key::Down, Press::Long, Command::FastScrollDown},
    {browsing, Key::Down, Press::Repeat, Command::FastScrollDown},
    {browsing, Key::Down, Press::LongRelease, Command::FastScrollEnd},
    {playing, Key::Down, Press::Short, Command::VolumeDown},
    {playing, Key::Down, Press::Repeat, Command::VolumeDown},
    {menu, Key::Down, Press::Short, Command::RowDown},
    {letters, Key::Down, Press::Short, Command::LetterDown},

    {browsing, Key::Left, Press::Short, Command::OpenLetterJump},
    {playing, Key::Left, Press::Short, Command::PreviousTrack},
    {playing, Key::Left, Press::Long, Command::SeekBack},
    {playing, Key::Left, Press::Repeat, Command::SeekBack},
    {playing, Key::Left, Press::LongRelease, Command::SeekEnd},
    {menu, Key::Left, Press::Short, Command::None},
    {letters, Key::Left, Press::Short, Command::LetterLeft},

    {browsing, Key::Right, Press::Short, Command::OpenDetails},
    {playing, Key::Right, Press::Short, Command::NextTrack},
    {playing, Key::Right, Press::Long, Command::SeekForward},
    {playing, Key::Right, Press::Repeat, Command::SeekForward},
    {playing, Key::Right, Press::LongRelease, Command::SeekEnd},
    {menu, Key::Right, Press::Short, Command::None},
    {letters, Key::Right, Press::Short, Command::LetterRight},

    {browsing, Key::Center, Press::Short, Command::Activate},
    {browsing, Key::Center, Press::Long, Command::OpenContextMenu},
    {playing, Key::Center, Press::Short, Command::PlayPause},
    {playing, Key::Center, Press::Long, Command::OpenContextMenu},
    {menu, Key::Center, Press::Short, Command::Activate},
    {letters, Key::Center, Press::Short, Command::Activate},

    {browsing, Key::Back, Press::Short, Command::Back},
    {browsing, Key::Back, Press::Long, Command::MainMenu},
    {playing, Key::Back, Press::Short, Command::Back},
    {playing, Key::Back, Press::Long, Command::MainMenu},
    {menu, Key::Back, Press::Short, Command::Back},
    {menu, Key::Back, Press::Long, Command::MainMenu},
    {letters, Key::Back, Press::Short, Command::Back},

    {browsing, Key::Context, Press::Short, Command::OpenContextMenu},
    {playing, Key::Context, Press::Short, Command::OpenContextMenu},
    {menu, Key::Context, Press::Short, Command::CloseMenu},
    {letters, Key::Context, Press::Short, Command::OpenContextMenu},

    {browsing, Key::VolumeUp, Press::Short, Command::VolumeUp},
    {playing, Key::VolumeUp, Press::Repeat, Command::VolumeUp},
    {menu, Key::VolumeDown, Press::Short, Command::VolumeDown},
    {letters, Key::VolumeDown, Press::Repeat, Command::VolumeDown},

    {browsing, Key::Power, Press::Short, Command::ToggleScreen},
    {playing, Key::Power, Press::Long, Command::PowerOff},
    {menu, Key::Power, Press::Short, Command::ToggleScreen},
    {letters, Key::Power, Press::Long, Command::PowerOff},

    {Screen::ScreenOff, Key::Power, Press::Short, Command::ToggleScreen},
    {Screen::ScreenOff, Key::VolumeUp, Press::Short, Command::VolumeUp},
    {Screen::ScreenOff, Key::VolumeUp, Press::Long, Command::NextTrack},
    {Screen::ScreenOff, Key::VolumeUp, Press::Repeat, Command::None},
    {Screen::ScreenOff, Key::VolumeDown, Press::Long, Command::PreviousTrack},
    {Screen::ScreenOff, Key::Center, Press::Short, Command::None},
    {Screen::ScreenOff, Key::Power, Press::Long, Command::PowerOff},

    {Screen::Message, Key::Center, Press::Short, Command::Activate},
    {Screen::Message, Key::Power, Press::Long, Command::PowerOff},
    {Screen::Message, Key::Up, Press::Short, Command::None},
    {Screen::Message, Key::VolumeUp, Press::Short, Command::None},
    {Screen::Message, Key::Back, Press::Long, Command::None},
};

void every_cell_of_the_key_map_routes_to_its_command()
{
    for (std::size_t i = 0; i < key_map.size(); ++i) {
        const Cell& cell = key_map[i];
        const Command actual = core::route(cell.screen, {cell.key, cell.press});
        char message[48];
        std::snprintf(message, sizeof message, "key map cell %zu", i);
        TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(cell.command), static_cast<int>(actual), message);
    }
}

void short_moves_on_lists_and_menus_are_not_sent_twice_by_release()
{
    TEST_ASSERT_TRUE(core::route(browsing, {Key::Center, Press::LongRelease}) == Command::None);
    TEST_ASSERT_TRUE(core::route(playing, {Key::Center, Press::Repeat}) == Command::None);
    TEST_ASSERT_TRUE(core::route(menu, {Key::Up, Press::LongRelease}) == Command::None);
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(every_cell_of_the_key_map_routes_to_its_command);
    RUN_TEST(short_moves_on_lists_and_menus_are_not_sent_twice_by_release);
    return UNITY_END();
}
