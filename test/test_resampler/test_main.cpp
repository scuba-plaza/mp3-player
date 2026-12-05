#include <unity.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

#include "core/resampler.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

std::vector<std::int16_t> sine(std::size_t frames, std::uint32_t rate, std::uint8_t channels)
{
    std::vector<std::int16_t> out;
    for (std::size_t i = 0; i < frames; ++i) {
        const double phase = 2.0 * std::numbers::pi * 1000.0 * static_cast<double>(i) / rate;
        const auto value = static_cast<std::int16_t>(std::lround(10000.0 * std::sin(phase)));
        for (std::uint8_t c = 0; c < channels; ++c) {
            out.push_back(value);
        }
    }
    return out;
}

std::vector<std::int16_t> in_blocks(core::Resampler& resampler, const std::vector<std::int16_t>& in, std::uint32_t rate, std::uint8_t channels)
{
    std::vector<std::int16_t> out;
    const std::size_t block = std::size_t{1152} * channels;
    for (std::size_t at = 0; at < in.size(); at += block) {
        resampler.process(std::span{in}.subspan(at, std::min(block, in.size() - at)), rate, channels, out);
    }
    return out;
}

void stereo_at_44100_passes_through_exactly()
{
    core::Resampler resampler;
    const std::vector<std::int16_t> in{1, 2, 3, 4, 5, 6};
    std::vector<std::int16_t> out;
    resampler.process(in, 44100, 2, out);
    TEST_ASSERT_EQUAL_size_t(in.size(), out.size());
    TEST_ASSERT_EQUAL_INT16_ARRAY(in.data(), out.data(), in.size());
}

void mono_is_copied_to_both_ears()
{
    core::Resampler resampler;
    const std::vector<std::int16_t> in{7, -8};
    std::vector<std::int16_t> out;
    resampler.process(in, 44100, 1, out);
    const std::vector<std::int16_t> expected{7, 7, -8, -8};
    TEST_ASSERT_EQUAL_size_t(expected.size(), out.size());
    TEST_ASSERT_EQUAL_INT16_ARRAY(expected.data(), out.data(), expected.size());
}

void a_second_at_48000_comes_out_as_a_second_at_44100()
{
    core::Resampler resampler;
    const std::vector<std::int16_t> out = in_blocks(resampler, sine(48000, 48000, 2), 48000, 2);
    TEST_ASSERT_INT_WITHIN(3, 44100, static_cast<int>(out.size() / 2));
}

void half_the_rate_doubles_the_frames()
{
    core::Resampler resampler;
    const std::vector<std::int16_t> out = in_blocks(resampler, sine(22050, 22050, 1), 22050, 1);
    TEST_ASSERT_INT_WITHIN(5, 44100, static_cast<int>(out.size() / 2));
}

void a_sine_keeps_its_pitch_across_block_edges()
{
    core::Resampler resampler;
    const std::vector<std::int16_t> out = in_blocks(resampler, sine(48000, 48000, 2), 48000, 2);
    const std::vector<std::int16_t> expected = sine(44100, 44100, 2);
    for (std::size_t i = 2; i < out.size() && i < expected.size(); ++i) {
        TEST_ASSERT_INT_WITHIN(100, expected[i], out[i]);
    }
}

void a_new_rate_starts_clean()
{
    core::Resampler resampler;
    std::vector<std::int16_t> out;
    resampler.process(std::vector<std::int16_t>(200, 30000), 48000, 2, out);
    out.clear();
    resampler.process(std::vector<std::int16_t>(200, -5), 32000, 2, out);
    TEST_ASSERT_TRUE(std::ranges::all_of(out, [](std::int16_t v) { return v == -5; }));
    resampler.reset();
    out.clear();
    resampler.process(std::vector<std::int16_t>(200, 11), 32000, 2, out);
    TEST_ASSERT_TRUE(std::ranges::all_of(out, [](std::int16_t v) { return v == 11; }));
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(stereo_at_44100_passes_through_exactly);
    RUN_TEST(mono_is_copied_to_both_ears);
    RUN_TEST(a_second_at_48000_comes_out_as_a_second_at_44100);
    RUN_TEST(half_the_rate_doubles_the_frames);
    RUN_TEST(a_sine_keeps_its_pitch_across_block_edges);
    RUN_TEST(a_new_rate_starts_clean);
    return UNITY_END();
}
