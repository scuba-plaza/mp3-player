#include <unity.h>

#include "wrover_debug/report.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

void a_period_is_due_at_once_and_then_once_per_period()
{
    wrover_debug::Every every{5000};
    TEST_ASSERT_TRUE(every.due(100));
    TEST_ASSERT_FALSE(every.due(5099));
    TEST_ASSERT_TRUE(every.due(5100));
    TEST_ASSERT_FALSE(every.due(5101));
}

void a_period_survives_the_millisecond_counter_wrapping()
{
    wrover_debug::Every every{5000};
    TEST_ASSERT_TRUE(every.due(0xFFFFFF00U));
    TEST_ASSERT_FALSE(every.due(0x00001287U));
    TEST_ASSERT_TRUE(every.due(0x00001288U));
}

void memory_is_one_line_with_free_largest_and_lowest()
{
    TEST_ASSERT_EQUAL_STRING("[mem] internal free 58760, largest block 31732, lowest 52104",
        wrover_debug::memory_line(58760, 31732, 52104).c_str());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_period_is_due_at_once_and_then_once_per_period);
    RUN_TEST(a_period_survives_the_millisecond_counter_wrapping);
    RUN_TEST(memory_is_one_line_with_free_largest_and_lowest);
    return UNITY_END();
}
