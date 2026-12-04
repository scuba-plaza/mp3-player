#include <unity.h>

#include <string>
#include <vector>

#include "core/held_keys.hpp"
#include "core/protocol.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Edge;
using core::Key;

void a_press_and_a_release_each_send_one_message()
{
    core::HeldKeys keys;
    TEST_ASSERT_TRUE(keys.set(Key::Down, true) == core::to_remote({Key::Down, true}));
    TEST_ASSERT_FALSE(keys.set(Key::Down, true).has_value());
    TEST_ASSERT_TRUE(keys.set(Key::Down, false) == core::to_remote({Key::Down, false}));
    TEST_ASSERT_FALSE(keys.set(Key::Down, false).has_value());
}

void release_all_lets_go_of_every_held_key_once()
{
    core::HeldKeys keys;
    static_cast<void>(keys.set(Key::Down, true));
    static_cast<void>(keys.set(Key::Power, true));
    static_cast<void>(keys.set(Key::Up, true));
    static_cast<void>(keys.set(Key::Up, false));
    const std::vector<std::string> released = keys.release_all();
    TEST_ASSERT_EQUAL_size_t(2, released.size());
    TEST_ASSERT_TRUE(released[0] == core::to_remote({Key::Down, false}));
    TEST_ASSERT_TRUE(released[1] == core::to_remote({Key::Power, false}));
    TEST_ASSERT_TRUE(keys.release_all().empty());
}

void any_is_true_only_while_a_key_is_held()
{
    core::HeldKeys keys;
    TEST_ASSERT_FALSE(keys.any());
    static_cast<void>(keys.set(Key::Down, true));
    TEST_ASSERT_TRUE(keys.any());
    static_cast<void>(keys.set(Key::Down, false));
    TEST_ASSERT_FALSE(keys.any());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_press_and_a_release_each_send_one_message);
    RUN_TEST(release_all_lets_go_of_every_held_key_once);
    RUN_TEST(any_is_true_only_while_a_key_is_held);
    return UNITY_END();
}
