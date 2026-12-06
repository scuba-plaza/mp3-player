#include <unity.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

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

void a_stored_crash_names_task_cause_place_trace_and_firmware()
{
    const std::array<std::uint32_t, 3> trace{0x401cc79a, 0x401b1f7d, 0x401b141c};
    const std::vector<std::string> lines = wrover_debug::crash_lines({"BTC_TASK", 6, 0x401cc79a, 0, trace, false, "d84bdd173", "711f5122b"});
    TEST_ASSERT_EQUAL_UINT(3, lines.size());
    TEST_ASSERT_EQUAL_STRING("[crash] stored dump: task BTC_TASK, integer divide by zero at 0x401cc79a, address 0x00000000", lines[0].c_str());
    TEST_ASSERT_EQUAL_STRING("[crash] backtrace 0x401cc79a 0x401b1f7d 0x401b141c", lines[1].c_str());
    TEST_ASSERT_EQUAL_STRING("[crash] dumped by firmware d84bdd173, this is 711f5122b", lines[2].c_str());
}

void a_crash_of_this_firmware_with_an_unnamed_cause_and_a_broken_trace()
{
    const std::array<std::uint32_t, 1> trace{0x40080000};
    const std::vector<std::string> lines = wrover_debug::crash_lines({"loopTask", 99, 0x40080000, 0x10, trace, true, "711f5122b", "711f5122b"});
    TEST_ASSERT_EQUAL_STRING("[crash] stored dump: task loopTask, cause 99 at 0x40080000, address 0x00000010", lines[0].c_str());
    TEST_ASSERT_EQUAL_STRING("[crash] backtrace 0x40080000 (corrupted)", lines[1].c_str());
    TEST_ASSERT_EQUAL_STRING("[crash] dumped by this firmware", lines[2].c_str());
}

void a_pin_is_reported_only_when_its_level_changes()
{
    wrover_debug::PinLog log;
    TEST_ASSERT_FALSE(log.read(32, true).has_value());
    TEST_ASSERT_EQUAL_STRING("[key] pin 32 low", log.read(32, false).value_or("").c_str());
    TEST_ASSERT_FALSE(log.read(32, false).has_value());
    TEST_ASSERT_EQUAL_STRING("[key] pin 32 high", log.read(32, true).value_or("").c_str());
    TEST_ASSERT_EQUAL_STRING("[key] pin 27 low", log.read(27, false).value_or("").c_str());
}

void serial_input_is_reported_as_the_edges_the_player_reads()
{
    wrover_debug::KeyLog log;
    for (const char c : std::string_view{"\x01+DOWN\n"}) {
        log.byte(static_cast<std::uint8_t>(c), 10);
    }
    TEST_ASSERT_EQUAL_STRING("[key] serial +DOWN", log.take(10).at(0).c_str());
    log.byte('\r', 20);
    TEST_ASSERT_EQUAL_STRING("[key] serial +CENTER", log.take(20).at(0).c_str());
    TEST_ASSERT_EQUAL_STRING("[key] serial -CENTER", log.take(100).at(0).c_str());
}

void an_address_is_six_hex_pairs()
{
    const std::array<std::uint8_t, 6> address{0x4c, 0x87, 0x5d, 0x01, 0x02, 0xff};
    TEST_ASSERT_EQUAL_STRING("4c:87:5d:01:02:ff", wrover_debug::address_text(address).c_str());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_period_is_due_at_once_and_then_once_per_period);
    RUN_TEST(a_period_survives_the_millisecond_counter_wrapping);
    RUN_TEST(memory_is_one_line_with_free_largest_and_lowest);
    RUN_TEST(a_stored_crash_names_task_cause_place_trace_and_firmware);
    RUN_TEST(a_crash_of_this_firmware_with_an_unnamed_cause_and_a_broken_trace);
    RUN_TEST(a_pin_is_reported_only_when_its_level_changes);
    RUN_TEST(serial_input_is_reported_as_the_edges_the_player_reads);
    RUN_TEST(an_address_is_six_hex_pairs);
    return UNITY_END();
}
