#include <unity.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/pcm_buffer.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

std::vector<std::int16_t> ramp(std::size_t samples, int from = 1)
{
    std::vector<std::int16_t> out(samples);
    for (std::size_t i = 0; i < samples; ++i) {
        out[i] = static_cast<std::int16_t>(from + static_cast<int>(i));
    }
    return out;
}

void a_paused_buffer_plays_silence_and_keeps_its_audio()
{
    core::PcmBuffer buffer{8};
    buffer.restart(1, 0, 0);
    TEST_ASSERT_EQUAL_size_t(4, buffer.write(1, ramp(4)));
    std::array<std::int16_t, 4> out{9, 9, 9, 9};
    TEST_ASSERT_EQUAL_size_t(0, buffer.read(out));
    TEST_ASSERT_EQUAL_INT16(0, out[0]);
    buffer.set_playing(true);
    TEST_ASSERT_EQUAL_size_t(4, buffer.read(out));
    TEST_ASSERT_EQUAL_INT16(1, out[0]);
    TEST_ASSERT_EQUAL_INT16(4, out[3]);
}

void position_counts_only_frames_that_were_read()
{
    core::PcmBuffer buffer{core::output_rate};
    buffer.restart(1, 5000, 0);
    buffer.set_playing(true);
    TEST_ASSERT_EQUAL_UINT32(5000, buffer.position_ms());
    const std::vector<std::int16_t> second(2 * core::output_rate, 0);
    buffer.write(1, second);
    TEST_ASSERT_EQUAL_UINT32(5000, buffer.position_ms());
    std::vector<std::int16_t> out(2 * core::output_rate + 400);
    TEST_ASSERT_EQUAL_size_t(second.size(), buffer.read(out));
    TEST_ASSERT_EQUAL_UINT32(6000, buffer.position_ms());
}

void position_stops_at_the_length()
{
    core::PcmBuffer buffer{core::output_rate};
    buffer.restart(1, 900, 1000);
    buffer.set_playing(true);
    const std::vector<std::int16_t> second(2 * core::output_rate, 0);
    buffer.write(1, second);
    std::vector<std::int16_t> out(second.size());
    buffer.read(out);
    TEST_ASSERT_EQUAL_UINT32(1000, buffer.position_ms());
    buffer.restart(2, 4000, 1000);
    TEST_ASSERT_EQUAL_UINT32(1000, buffer.position_ms());
}

void restart_drops_old_audio_and_rejects_old_writes()
{
    core::PcmBuffer buffer{8};
    buffer.restart(1, 0, 0);
    buffer.write(1, ramp(6));
    buffer.finish(1);
    buffer.restart(2, 0, 0);
    TEST_ASSERT_FALSE(buffer.drained());
    TEST_ASSERT_EQUAL_size_t(0, buffer.write(1, ramp(2)));
    buffer.finish(1);
    TEST_ASSERT_FALSE(buffer.drained());
    buffer.set_playing(true);
    std::array<std::int16_t, 2> out{};
    TEST_ASSERT_EQUAL_size_t(0, buffer.read(out));
    buffer.fail(1);
    TEST_ASSERT_FALSE(buffer.failed());
    buffer.fail(2);
    TEST_ASSERT_TRUE(buffer.failed());
}

void writes_stop_at_capacity_and_wrap_around()
{
    core::PcmBuffer buffer{4};
    buffer.restart(1, 0, 0);
    buffer.set_playing(true);
    TEST_ASSERT_EQUAL_size_t(8, buffer.write(1, ramp(10)));
    TEST_ASSERT_EQUAL_size_t(4, buffer.buffered_frames());
    TEST_ASSERT_EQUAL_size_t(0, buffer.write(1, ramp(2)));
    std::array<std::int16_t, 4> out{};
    buffer.read(out);
    TEST_ASSERT_EQUAL_size_t(4, buffer.write(1, ramp(4, 100)));
    std::array<std::int16_t, 8> rest{};
    TEST_ASSERT_EQUAL_size_t(8, buffer.read(rest));
    TEST_ASSERT_EQUAL_INT16(5, rest[0]);
    TEST_ASSERT_EQUAL_INT16(8, rest[3]);
    TEST_ASSERT_EQUAL_INT16(100, rest[4]);
    TEST_ASSERT_EQUAL_INT16(103, rest[7]);
}

void gain_scales_what_is_read()
{
    core::PcmBuffer buffer{4};
    buffer.restart(1, 0, 0);
    buffer.set_playing(true);
    buffer.set_gain(core::PcmBuffer::unity / 2);
    const std::array<std::int16_t, 2> loud{20000, -20000};
    buffer.write(1, loud);
    std::array<std::int16_t, 2> out{};
    buffer.read(out);
    TEST_ASSERT_EQUAL_INT16(10000, out[0]);
    TEST_ASSERT_EQUAL_INT16(-10000, out[1]);
}

void drained_needs_both_finish_and_an_empty_ring()
{
    core::PcmBuffer buffer{4};
    buffer.restart(1, 0, 0);
    buffer.write(1, ramp(2));
    buffer.finish(1);
    TEST_ASSERT_FALSE(buffer.drained());
    buffer.set_playing(true);
    std::array<std::int16_t, 2> out{};
    buffer.read(out);
    TEST_ASSERT_TRUE(buffer.drained());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_paused_buffer_plays_silence_and_keeps_its_audio);
    RUN_TEST(position_counts_only_frames_that_were_read);
    RUN_TEST(position_stops_at_the_length);
    RUN_TEST(restart_drops_old_audio_and_rejects_old_writes);
    RUN_TEST(writes_stop_at_capacity_and_wrap_around);
    RUN_TEST(gain_scales_what_is_read);
    RUN_TEST(drained_needs_both_finish_and_an_empty_ring);
    return UNITY_END();
}
