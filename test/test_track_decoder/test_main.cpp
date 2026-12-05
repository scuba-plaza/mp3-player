#include <unity.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "core/track_decoder.hpp"
#include "platform/fake_mp3.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using Bytes = std::vector<std::uint8_t>;

Bytes frames(std::uint8_t from, std::uint8_t count)
{
    Bytes out;
    for (std::uint8_t i = 0; i < count; ++i) {
        platform::append_fake_frame(out, static_cast<std::uint8_t>(from + i));
    }
    return out;
}

void append(Bytes& out, const Bytes& more)
{
    out.insert(out.end(), more.begin(), more.end());
}

Bytes id3(std::size_t body)
{
    Bytes out{'I', 'D', '3', 4, 0, 0};
    for (int shift = 21; shift >= 0; shift -= 7) {
        out.push_back(static_cast<std::uint8_t>((body >> shift) & 0x7F));
    }
    out.resize(10 + body, 0xFF);
    return out;
}

Bytes xing(std::uint32_t count, std::uint32_t size)
{
    Bytes out;
    platform::append_fake_frame(out, 0);
    const std::string_view tag = "Xing";
    std::ranges::copy(tag, out.begin() + 36);
    out[43] = 7;
    for (std::size_t i = 0; i < 4; ++i) {
        out[44 + i] = static_cast<std::uint8_t>(count >> (24 - 8 * i));
        out[48 + i] = static_cast<std::uint8_t>(size >> (24 - 8 * i));
    }
    for (std::size_t i = 0; i < 100; ++i) {
        out[52 + i] = static_cast<std::uint8_t>(i * 256 / 100);
    }
    return out;
}

struct Played {
    bool opened;
    std::vector<int> markers;
};

Played play(Bytes bytes, std::uint32_t length_ms = 0, std::uint32_t from_ms = 0)
{
    platform::FakeMp3Decoder decoder;
    platform::MemoryMusicFile file{std::make_shared<const Bytes>(std::move(bytes))};
    core::TrackDecoder track{decoder};
    Played out{track.open(file, length_ms, from_ms), {}};
    if (!out.opened) {
        return out;
    }
    for (int guard = 0; guard < 10'000; ++guard) {
        const auto chunk = track.next();
        if (!chunk) {
            return out;
        }
        if (!chunk->empty()) {
            TEST_ASSERT_EQUAL_size_t(2304, chunk->size());
            out.markers.push_back((*chunk)[0]);
        }
    }
    TEST_FAIL_MESSAGE("the track never ended");
    return out;
}

void assert_markers(const std::vector<int>& expected, const std::vector<int>& actual)
{
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_EQUAL_INT(expected[i], actual[i]);
    }
}

void a_big_id3_tag_is_skipped_and_every_frame_played()
{
    Bytes file = id3(1'310'383);
    append(file, id3(20));
    append(file, frames(1, 30));
    const Played played = play(file);
    TEST_ASSERT_TRUE(played.opened);
    TEST_ASSERT_EQUAL_size_t(30, played.markers.size());
    TEST_ASSERT_EQUAL_INT(1, played.markers.front());
    TEST_ASSERT_EQUAL_INT(30, played.markers.back());
}

void the_xing_frame_is_not_played()
{
    Bytes file = xing(3, 4 * 417);
    append(file, frames(1, 3));
    assert_markers({1, 2, 3}, play(file).markers);
}

void seek_lands_at_the_toc_position_and_drops_two_frames()
{
    Bytes file = id3(100);
    append(file, xing(100, 101 * 417));
    append(file, frames(1, 100));
    const Played played = play(file, 999'999, 1306);
    TEST_ASSERT_TRUE(played.opened);
    TEST_ASSERT_INT_WITHIN(3, 52, played.markers.front());
    TEST_ASSERT_EQUAL_INT(100, played.markers.back());
}

void seek_without_xing_uses_the_index_length()
{
    const Played played = play(frames(1, 100), 10'000, 5'000);
    TEST_ASSERT_INT_WITHIN(1, 53, played.markers.front());
}

void seek_past_the_end_is_the_end()
{
    const Played played = play(frames(1, 10), 10'000, 20'000);
    TEST_ASSERT_TRUE(played.opened);
    TEST_ASSERT_TRUE(played.markers.empty());
}

void garbage_between_frames_is_skipped()
{
    Bytes file = frames(1, 2);
    file.insert(file.end(), 9000, 0xFF);
    append(file, frames(3, 2));
    assert_markers({1, 2, 3, 4}, play(file).markers);
}

void a_cut_off_last_frame_and_an_id3v1_tail_end_cleanly()
{
    Bytes cut = frames(1, 3);
    cut.resize(cut.size() - 100);
    assert_markers({1, 2}, play(cut).markers);
    Bytes tagged = frames(1, 2);
    Bytes tail(128, 'x');
    std::ranges::copy(std::string_view{"TAG"}, tail.begin());
    append(tagged, tail);
    assert_markers({1, 2}, play(tagged).markers);
}

void a_file_without_frames_does_not_open()
{
    TEST_ASSERT_FALSE(play(Bytes(5000, 0x00)).opened);
    TEST_ASSERT_FALSE(play(Bytes{}).opened);
    TEST_ASSERT_FALSE(play(id3(100)).opened);
}

void a_frame_that_reaches_back_before_the_start_is_not_heard()
{
    Bytes file = frames(1, 3);
    file[4] = 0xFF;
    file[417 + 4] = 0x20;
    assert_markers({2, 3}, play(file).markers);
}

void frames_the_decoder_refuses_are_skipped()
{
    Bytes file = frames(1, 2);
    platform::append_fake_frame(file, platform::fake_refused_marker);
    append(file, frames(3, 1));
    assert_markers({1, 2, 3}, play(file).markers);
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_big_id3_tag_is_skipped_and_every_frame_played);
    RUN_TEST(the_xing_frame_is_not_played);
    RUN_TEST(seek_lands_at_the_toc_position_and_drops_two_frames);
    RUN_TEST(seek_without_xing_uses_the_index_length);
    RUN_TEST(seek_past_the_end_is_the_end);
    RUN_TEST(garbage_between_frames_is_skipped);
    RUN_TEST(a_cut_off_last_frame_and_an_id3v1_tail_end_cleanly);
    RUN_TEST(a_file_without_frames_does_not_open);
    RUN_TEST(a_frame_that_reaches_back_before_the_start_is_not_heard);
    RUN_TEST(frames_the_decoder_refuses_are_skipped);
    return UNITY_END();
}
