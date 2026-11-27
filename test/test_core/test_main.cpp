#include <unity.h>

#include "core/debouncer.hpp"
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

void debouncer_reports_press_and_release_edges_after_delay()
{
    core::Debouncer debouncer;
    TEST_ASSERT_FALSE(debouncer.update(true, 100).has_value());
    TEST_ASSERT_FALSE(debouncer.update(true, 129).has_value());
    TEST_ASSERT_TRUE(debouncer.update(true, 130) == true);
    TEST_ASSERT_FALSE(debouncer.update(true, 200).has_value());
    TEST_ASSERT_FALSE(debouncer.update(false, 300).has_value());
    TEST_ASSERT_TRUE(debouncer.update(false, 330) == false);
}

void protocol_writes_press_and_release_lines()
{
    TEST_ASSERT_EQUAL_STRING("+VOLUP\n", core::to_line({Key::VolumeUp, true}).c_str());
    TEST_ASSERT_EQUAL_STRING("-CONTEXT\n", core::to_line({Key::Context, false}).c_str());
}

void protocol_parses_every_key_edge_back()
{
    for (const Key key : core::all_keys) {
        for (const bool down : {true, false}) {
            TEST_ASSERT_TRUE((core::parse_line(core::to_line({key, down})) == Edge{key, down}));
        }
    }
}

void protocol_accepts_carriage_return_and_rejects_unknown_lines()
{
    TEST_ASSERT_TRUE((core::parse_line("-LEFT\r\n") == Edge{Key::Left, false}));
    TEST_ASSERT_FALSE(core::parse_line("LEFT\n").has_value());
    TEST_ASSERT_FALSE(core::parse_line("+JUMP\n").has_value());
    TEST_ASSERT_FALSE(core::parse_line("").has_value());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(debouncer_reports_press_and_release_edges_after_delay);
    RUN_TEST(protocol_writes_press_and_release_lines);
    RUN_TEST(protocol_parses_every_key_edge_back);
    RUN_TEST(protocol_accepts_carriage_return_and_rejects_unknown_lines);
    return UNITY_END();
}
