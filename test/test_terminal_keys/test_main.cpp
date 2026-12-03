#include <unity.h>

#include <string_view>
#include <vector>

#include "core/protocol.hpp"
#include "core/terminal_keys.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Edge;
using core::Key;

void feed(core::TerminalKeys& keys, std::string_view bytes, std::uint32_t now_ms)
{
    for (const char byte : bytes) {
        keys.feed(static_cast<std::uint8_t>(byte), now_ms);
    }
}

void assert_edges(const std::vector<Edge>& expected, const std::vector<Edge>& actual)
{
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_TRUE(expected[i] == actual[i]);
    }
}

void arrow_is_a_tap_that_releases_after_tap_ms()
{
    core::TerminalKeys keys;
    feed(keys, "\x1b[A", 1000);
    assert_edges({{Key::Up, true}}, keys.take(1000));
    assert_edges({}, keys.take(1000 + core::TerminalKeys::tap_ms - 1));
    assert_edges({{Key::Up, false}}, keys.take(1000 + core::TerminalKeys::tap_ms));
}

void all_four_arrows_map_to_their_keys()
{
    core::TerminalKeys keys;
    feed(keys, "\x1b[A\x1b[B\x1b[C\x1b[D", 0);
    assert_edges({{Key::Up, true}, {Key::Down, true}, {Key::Right, true}, {Key::Left, true}}, keys.take(0));
}

void application_mode_arrows_are_understood()
{
    core::TerminalKeys keys;
    feed(keys, "\x1bOB", 0);
    assert_edges({{Key::Down, true}}, keys.take(0));
}

void shift_arrow_holds_the_key()
{
    core::TerminalKeys keys;
    feed(keys, "\x1b[1;2C", 500);
    assert_edges({{Key::Right, true}}, keys.take(500));
    assert_edges({}, keys.take(500 + core::TerminalKeys::hold_ms - 1));
    assert_edges({{Key::Right, false}}, keys.take(500 + core::TerminalKeys::hold_ms));
}

void tab_holds_center_and_enter_taps_it()
{
    core::TerminalKeys keys;
    feed(keys, "\t", 0);
    assert_edges({{Key::Center, true}}, keys.take(0));
    assert_edges({{Key::Center, false}}, keys.take(core::TerminalKeys::hold_ms));
    feed(keys, "\r\n", 5000);
    assert_edges({{Key::Center, true}}, keys.take(5000));
    assert_edges({{Key::Center, false}}, keys.take(5000 + core::TerminalKeys::tap_ms));
}

void letters_map_to_the_other_keys()
{
    core::TerminalKeys keys;
    feed(keys, "c=-p \x7f", 0);
    assert_edges({{Key::Context, true}, {Key::VolumeUp, true}, {Key::VolumeDown, true}, {Key::Power, true}, {Key::Center, true}, {Key::Back, true}}, keys.take(0));
}

void upper_case_letters_hold()
{
    core::TerminalKeys keys;
    feed(keys, "P", 0);
    assert_edges({{Key::Power, true}}, keys.take(0));
    assert_edges({{Key::Power, false}}, keys.take(core::TerminalKeys::hold_ms));
}

void a_key_that_is_still_down_ignores_repeated_input()
{
    core::TerminalKeys keys;
    feed(keys, "\x1b[B", 0);
    feed(keys, "\x1b[B", 20);
    feed(keys, "\x1b[B", 40);
    assert_edges({{Key::Down, true}}, keys.take(40));
    assert_edges({{Key::Down, false}}, keys.take(core::TerminalKeys::tap_ms));
    feed(keys, "\x1b[B", core::TerminalKeys::tap_ms + 10);
    assert_edges({{Key::Down, true}}, keys.take(core::TerminalKeys::tap_ms + 10));
}

void a_lone_escape_is_back_once_nothing_follows()
{
    core::TerminalKeys keys;
    feed(keys, "\x1b", 100);
    assert_edges({}, keys.take(100 + core::TerminalKeys::escape_ms - 1));
    assert_edges({{Key::Back, true}}, keys.take(100 + core::TerminalKeys::escape_ms));
}

void unknown_bytes_and_sequences_are_ignored()
{
    core::TerminalKeys keys;
    feed(keys, "z9\x1b[5~\x1b[1;5Zq", 0);
    assert_edges({}, keys.take(1000));
}

void bytes_after_an_ignored_sequence_still_work()
{
    core::TerminalKeys keys;
    feed(keys, "\x1b[5~c", 0);
    assert_edges({{Key::Context, true}}, keys.take(0));
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(arrow_is_a_tap_that_releases_after_tap_ms);
    RUN_TEST(all_four_arrows_map_to_their_keys);
    RUN_TEST(application_mode_arrows_are_understood);
    RUN_TEST(shift_arrow_holds_the_key);
    RUN_TEST(tab_holds_center_and_enter_taps_it);
    RUN_TEST(letters_map_to_the_other_keys);
    RUN_TEST(upper_case_letters_hold);
    RUN_TEST(a_key_that_is_still_down_ignores_repeated_input);
    RUN_TEST(a_lone_escape_is_back_once_nothing_follows);
    RUN_TEST(unknown_bytes_and_sequences_are_ignored);
    RUN_TEST(bytes_after_an_ignored_sequence_still_work);
    return UNITY_END();
}
