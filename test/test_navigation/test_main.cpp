#include <unity.h>

#include "core/navigation.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

void back_goes_up_one_level_and_stops_at_the_main_menu()
{
    core::Navigation<int> nav{0};
    nav.push(1);
    nav.push(2);
    TEST_ASSERT_EQUAL(2, nav.top());
    TEST_ASSERT_TRUE(nav.back());
    TEST_ASSERT_EQUAL(1, nav.top());
    TEST_ASSERT_TRUE(nav.back());
    TEST_ASSERT_FALSE(nav.back());
    TEST_ASSERT_EQUAL(0, nav.top());
}

void holding_back_returns_to_the_main_menu_from_any_depth()
{
    core::Navigation<int> nav{0};
    nav.push(1);
    nav.push(2);
    nav.home();
    TEST_ASSERT_EQUAL(0, nav.top());
    TEST_ASSERT_EQUAL_size_t(1, nav.depth());
}

void the_screen_on_top_keeps_its_state()
{
    core::Navigation<int> nav{0};
    nav.push(5);
    nav.top() = 6;
    nav.push(7);
    nav.back();
    TEST_ASSERT_EQUAL(6, nav.top());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(back_goes_up_one_level_and_stops_at_the_main_menu);
    RUN_TEST(holding_back_returns_to_the_main_menu_from_any_depth);
    RUN_TEST(the_screen_on_top_keeps_its_state);
    return UNITY_END();
}
