#include <unity.h>

#include <algorithm>
#include <string_view>
#include <vector>

#include "core/key_recognizer.hpp"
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

void assert_edges(const std::vector<Edge>& expected, const std::vector<core::TimedEdge>& actual)
{
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_TRUE(expected[i] == actual[i].edge);
    }
}

std::vector<core::KeyEvent> step(core::TerminalKeys& keys, core::KeyRecognizer& recognizer, std::uint32_t now_ms)
{
    for (const core::TimedEdge due : keys.take(now_ms)) {
        if (due.edge.down) {
            recognizer.press(due.edge.key, due.at_ms);
        }
        else {
            recognizer.release(due.edge.key, due.at_ms);
        }
    }
    return recognizer.take(now_ms);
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
    feed(keys, "c=- \x7f", 0);
    assert_edges({{Key::Context, true}, {Key::VolumeUp, true}, {Key::VolumeDown, true}, {Key::Center, true}, {Key::Back, true}}, keys.take(0));
}

void upper_case_letters_hold()
{
    core::TerminalKeys keys;
    feed(keys, "P", 0);
    assert_edges({{Key::Power, true}}, keys.take(0));
    assert_edges({{Key::Power, false}}, keys.take(core::TerminalKeys::hold_ms));
}

std::vector<core::KeyEvent> type_p(const std::vector<std::uint32_t>& bytes_at, std::uint32_t until_ms)
{
    core::TerminalKeys keys;
    core::KeyRecognizer recognizer;
    std::vector<core::KeyEvent> events;
    std::size_t next = 0;
    for (std::uint32_t now = 0; now <= until_ms; now += 5) {
        while (next < bytes_at.size() && bytes_at[next] <= now) {
            feed(keys, "p", bytes_at[next]);
            ++next;
        }
        for (const core::KeyEvent event : step(keys, recognizer, now)) {
            events.push_back(event);
        }
    }
    return events;
}

void assert_presses(const std::vector<core::Press>& expected, const std::vector<core::KeyEvent>& actual)
{
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_TRUE((actual[i] == core::KeyEvent{Key::Power, expected[i]}));
    }
}

void a_held_p_is_one_long_press_and_never_a_short_one()
{
    std::vector<std::uint32_t> bytes{0};
    for (std::uint32_t at = 500; at <= 1800; at += 33) {
        bytes.push_back(at);
    }
    const std::vector<core::KeyEvent> events = type_p(bytes, 3000);
    TEST_ASSERT_TRUE(!events.empty());
    TEST_ASSERT_TRUE((events.front() == core::KeyEvent{Key::Power, core::Press::Long}));
    TEST_ASSERT_TRUE((events.back() == core::KeyEvent{Key::Power, core::Press::LongRelease}));
    TEST_ASSERT_EQUAL_size_t(0, static_cast<std::size_t>(std::ranges::count(events, core::KeyEvent{Key::Power, core::Press::Short})));
    TEST_ASSERT_EQUAL_size_t(1, static_cast<std::size_t>(std::ranges::count(events, core::KeyEvent{Key::Power, core::Press::Long})));
}

void a_single_p_is_a_short_press_once_no_repeat_can_follow()
{
    core::TerminalKeys keys;
    core::KeyRecognizer recognizer;
    feed(keys, "p", 1000);
    TEST_ASSERT_TRUE(step(keys, recognizer, 1000 + core::TerminalKeys::repeat_wait_ms - 1).empty());
    const std::vector<core::KeyEvent> events = step(keys, recognizer, 1000 + core::TerminalKeys::repeat_wait_ms + core::TerminalKeys::tap_ms);
    assert_presses({core::Press::Short}, events);
}

void two_p_within_the_wait_are_one_short_press()
{
    assert_presses({core::Press::Short}, type_p({0, 300}, 3000));
}

void a_p_after_the_wait_is_a_new_press()
{
    assert_presses({core::Press::Short, core::Press::Short}, type_p({0, 2000}, 4000));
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

void a_tap_stays_short_when_the_release_is_taken_late()
{
    core::TerminalKeys keys;
    core::KeyRecognizer recognizer;
    feed(keys, "\x1b[B", 1000);
    TEST_ASSERT_TRUE(step(keys, recognizer, 1000).empty());
    const std::vector<core::KeyEvent> events = step(keys, recognizer, 3000);
    TEST_ASSERT_EQUAL_size_t(1, events.size());
    TEST_ASSERT_TRUE((events[0] == core::KeyEvent{Key::Down, core::Press::Short}));
}

void a_second_tap_read_after_a_stall_is_not_dropped()
{
    core::TerminalKeys keys;
    core::KeyRecognizer recognizer;
    feed(keys, "\x1b[B", 0);
    TEST_ASSERT_TRUE(step(keys, recognizer, 0).empty());
    feed(keys, "\x1b[B", 600);
    const std::vector<core::KeyEvent> first = step(keys, recognizer, 600);
    TEST_ASSERT_EQUAL_size_t(1, first.size());
    TEST_ASSERT_TRUE((first[0] == core::KeyEvent{Key::Down, core::Press::Short}));
    const std::vector<core::KeyEvent> second = step(keys, recognizer, 600 + core::TerminalKeys::tap_ms);
    TEST_ASSERT_EQUAL_size_t(1, second.size());
    TEST_ASSERT_TRUE((second[0] == core::KeyEvent{Key::Down, core::Press::Short}));
}

void remote_messages_press_and_release_exactly_when_they_arrive()
{
    core::TerminalKeys keys;
    feed(keys, core::to_remote({Key::Down, true}), 100);
    assert_edges({{Key::Down, true}}, keys.take(100));
    feed(keys, core::to_keep_alive(), 1000);
    assert_edges({}, keys.take(1000 + core::TerminalKeys::remote_timeout_ms - 1));
    feed(keys, core::to_remote({Key::Down, false}), 2000);
    assert_edges({{Key::Down, false}}, keys.take(2000));
    assert_edges({}, keys.take(2000 + core::TerminalKeys::remote_timeout_ms));
}

void a_silent_remote_lets_go_of_its_held_keys()
{
    core::TerminalKeys keys;
    feed(keys, core::to_remote({Key::Down, true}), 100);
    feed(keys, core::to_remote({Key::Power, true}), 100);
    assert_edges({{Key::Down, true}, {Key::Power, true}}, keys.take(100));
    assert_edges({}, keys.take(100 + core::TerminalKeys::remote_timeout_ms - 1));
    assert_edges({{Key::Down, false}, {Key::Power, false}}, keys.take(100 + core::TerminalKeys::remote_timeout_ms));
    assert_edges({}, keys.take(100000));
}

void keep_alives_hold_a_remote_key_for_as_long_as_they_come()
{
    core::TerminalKeys keys;
    feed(keys, core::to_remote({Key::Down, true}), 0);
    assert_edges({{Key::Down, true}}, keys.take(0));
    for (std::uint32_t now = 250; now <= 10000; now += 250) {
        feed(keys, core::to_keep_alive(), now);
        assert_edges({}, keys.take(now));
    }
}

void a_keep_alive_alone_presses_nothing()
{
    core::TerminalKeys keys;
    feed(keys, core::to_keep_alive(), 0);
    assert_edges({}, keys.take(0));
    assert_edges({}, keys.take(100000));
}

void a_second_key_leaves_a_remotely_held_key_scrolling()
{
    core::TerminalKeys keys;
    core::KeyRecognizer recognizer;
    feed(keys, core::to_remote({Key::Down, true}), 0);
    TEST_ASSERT_TRUE(step(keys, recognizer, 0).empty());
    TEST_ASSERT_FALSE(step(keys, recognizer, 600).empty());
    feed(keys, core::to_remote({Key::VolumeUp, true}), 610);
    feed(keys, core::to_remote({Key::VolumeUp, false}), 610);
    const std::vector<core::KeyEvent> tapped = step(keys, recognizer, 610);
    TEST_ASSERT_TRUE(std::ranges::find(tapped, core::KeyEvent{Key::VolumeUp, core::Press::Short}) != tapped.end());
    const std::vector<core::KeyEvent> after = step(keys, recognizer, 900);
    TEST_ASSERT_TRUE(std::ranges::find(after, core::KeyEvent{Key::Down, core::Press::Repeat}) != after.end());
}

void a_broken_remote_message_is_dropped_and_typing_still_works()
{
    core::TerminalKeys keys;
    feed(keys, "\x01+NOPE\n", 0);
    assert_edges({}, keys.take(0));
    feed(keys, "\x01+DOWNDOWNDOWNDOWNDOWNc", 10);
    assert_edges({{Key::Context, true}}, keys.take(10));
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
    RUN_TEST(a_held_p_is_one_long_press_and_never_a_short_one);
    RUN_TEST(a_single_p_is_a_short_press_once_no_repeat_can_follow);
    RUN_TEST(two_p_within_the_wait_are_one_short_press);
    RUN_TEST(a_p_after_the_wait_is_a_new_press);
    RUN_TEST(a_key_that_is_still_down_ignores_repeated_input);
    RUN_TEST(a_lone_escape_is_back_once_nothing_follows);
    RUN_TEST(a_tap_stays_short_when_the_release_is_taken_late);
    RUN_TEST(a_second_tap_read_after_a_stall_is_not_dropped);
    RUN_TEST(remote_messages_press_and_release_exactly_when_they_arrive);
    RUN_TEST(a_silent_remote_lets_go_of_its_held_keys);
    RUN_TEST(keep_alives_hold_a_remote_key_for_as_long_as_they_come);
    RUN_TEST(a_keep_alive_alone_presses_nothing);
    RUN_TEST(a_second_key_leaves_a_remotely_held_key_scrolling);
    RUN_TEST(a_broken_remote_message_is_dropped_and_typing_still_works);
    RUN_TEST(unknown_bytes_and_sequences_are_ignored);
    RUN_TEST(bytes_after_an_ignored_sequence_still_work);
    return UNITY_END();
}
