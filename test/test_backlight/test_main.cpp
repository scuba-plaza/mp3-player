#include <unity.h>

#include "wrover/backlight.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

void each_brightness_step_gets_a_visibly_different_backlight_level()
{
    TEST_ASSERT_EQUAL_UINT8(0, wrover::backlight_level(0));
    TEST_ASSERT_EQUAL_UINT8(10, wrover::backlight_level(20));
    TEST_ASSERT_EQUAL_UINT8(41, wrover::backlight_level(40));
    TEST_ASSERT_EQUAL_UINT8(92, wrover::backlight_level(60));
    TEST_ASSERT_EQUAL_UINT8(163, wrover::backlight_level(80));
    TEST_ASSERT_EQUAL_UINT8(255, wrover::backlight_level(100));
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(each_brightness_step_gets_a_visibly_different_backlight_level);
    return UNITY_END();
}
