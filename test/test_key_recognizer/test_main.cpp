#include <unity.h>

#include <vector>

#include "core/key_recognizer.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Key;
using core::KeyEvent;
using core::Press;

void assert_events(const std::vector<KeyEvent>& expected, const std::vector<KeyEvent>& actual)
{
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_TRUE(expected[i] == actual[i]);
    }
}

void short_press_is_reported_at_release()
{
    core::KeyRecognizer keys;
    keys.press(Key::Center, 1000);
    assert_events({}, keys.take(1200));
    keys.release(Key::Center, 1300);
    assert_events({{Key::Center, Press::Short}}, keys.take(1300));
}

void long_press_fires_at_500_ms_and_release_is_not_short()
{
    core::KeyRecognizer keys;
    keys.press(Key::Back, 1000);
    assert_events({}, keys.take(1499));
    assert_events({{Key::Back, Press::Long}}, keys.take(1500));
    keys.release(Key::Back, 1520);
    assert_events({{Key::Back, Press::LongRelease}}, keys.take(1520));
}

void held_key_repeats_every_125_ms_after_long_press()
{
    core::KeyRecognizer keys;
    keys.press(Key::Down, 0);
    assert_events({{Key::Down, Press::Long}}, keys.take(600));
    assert_events({{Key::Down, Press::Repeat}}, keys.take(625));
    assert_events({{Key::Down, Press::Repeat}, {Key::Down, Press::Repeat}}, keys.take(875));
    assert_events({}, keys.take(980));
    keys.release(Key::Down, 990);
    assert_events({{Key::Down, Press::LongRelease}}, keys.take(990));
}

void two_keys_at_once_are_recognized_independently()
{
    core::KeyRecognizer keys;
    keys.press(Key::VolumeUp, 0);
    keys.press(Key::Center, 300);
    assert_events({{Key::VolumeUp, Press::Long}}, keys.take(500));
    keys.release(Key::Center, 600);
    assert_events({{Key::Center, Press::Short}}, keys.take(600));
    keys.release(Key::VolumeUp, 610);
    keys.release(Key::VolumeUp, 620);
    assert_events({{Key::VolumeUp, Press::LongRelease}}, keys.take(800));
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(short_press_is_reported_at_release);
    RUN_TEST(long_press_fires_at_500_ms_and_release_is_not_short);
    RUN_TEST(held_key_repeats_every_125_ms_after_long_press);
    RUN_TEST(two_keys_at_once_are_recognized_independently);
    return UNITY_END();
}
