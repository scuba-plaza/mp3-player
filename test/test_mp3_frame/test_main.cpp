#include <unity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "core/id3.hpp"
#include "core/mp3_frame.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

std::array<std::uint8_t, 4> bytes(std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d)
{
    return {a, b, c, d};
}

void put_u32(std::vector<std::uint8_t>& out, std::size_t at, std::uint32_t value)
{
    for (std::size_t i = 0; i < 4; ++i) {
        out[at + i] = static_cast<std::uint8_t>(value >> (24 - 8 * i));
    }
}

std::vector<std::uint8_t> xing_frame(std::array<std::uint8_t, 4> header, std::size_t at, std::uint32_t frames, std::uint32_t size)
{
    std::vector<std::uint8_t> out(417, 0);
    std::ranges::copy(header, out.begin());
    const std::array<std::uint8_t, 4> tag{'X', 'i', 'n', 'g'};
    std::ranges::copy(tag, out.begin() + static_cast<std::ptrdiff_t>(at));
    put_u32(out, at + 4, 7);
    put_u32(out, at + 8, frames);
    put_u32(out, at + 12, size);
    for (std::size_t i = 0; i < 100; ++i) {
        out[at + 16 + i] = static_cast<std::uint8_t>(i);
    }
    return out;
}

void an_id3_tag_size_counts_the_header_and_footer()
{
    const std::array<std::uint8_t, 10> plain{'I', 'D', '3', 4, 0, 0, 0, 0, 2, 1};
    TEST_ASSERT_EQUAL_UINT32(10 + 257, *core::id3v2_size(plain));
    const std::array<std::uint8_t, 10> footer{'I', 'D', '3', 4, 0, 0x10, 0, 0, 0, 5};
    TEST_ASSERT_EQUAL_UINT32(25, *core::id3v2_size(footer));
    const std::array<std::uint8_t, 10> not_a_tag{0xFF, 0xFB, 0x90, 0, 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_FALSE(core::id3v2_size(not_a_tag).has_value());
    const std::array<std::uint8_t, 10> broken{'I', 'D', '3', 4, 0, 0, 0x80, 0, 0, 0};
    TEST_ASSERT_FALSE(core::id3v2_size(broken).has_value());
    const std::array<std::uint8_t, 3> old{'T', 'A', 'G'};
    TEST_ASSERT_TRUE(core::is_id3v1(old));
}

void a_large_syncsafe_size_is_decoded()
{
    const std::array<std::uint8_t, 10> big{'I', 'D', '3', 4, 0, 0, 0, 0x4F, 0x7D, 0x1F};
    TEST_ASSERT_EQUAL_UINT32(10 + (0x4F << 14) + (0x7D << 7) + 0x1F, *core::id3v2_size(big));
}

void a_128k_44100_stereo_header()
{
    const auto header = core::parse_frame_header(bytes(0xFF, 0xFB, 0x90, 0x00));
    TEST_ASSERT_TRUE(header.has_value());
    TEST_ASSERT_EQUAL_UINT8(1, header->version);
    TEST_ASSERT_EQUAL_UINT8(2, header->channels);
    TEST_ASSERT_EQUAL_UINT32(128000, header->bitrate);
    TEST_ASSERT_EQUAL_UINT32(44100, header->sample_rate);
    TEST_ASSERT_EQUAL_UINT16(1152, header->samples);
    TEST_ASSERT_EQUAL_UINT16(417, header->size);
    TEST_ASSERT_EQUAL_UINT16(418, core::parse_frame_header(bytes(0xFF, 0xFB, 0x92, 0x00))->size);
}

void headers_at_48k_and_of_mpeg2()
{
    const auto fast = core::parse_frame_header(bytes(0xFF, 0xFB, 0xE4, 0xC0));
    TEST_ASSERT_EQUAL_UINT32(48000, fast->sample_rate);
    TEST_ASSERT_EQUAL_UINT16(960, fast->size);
    TEST_ASSERT_EQUAL_UINT8(1, fast->channels);
    const auto low = core::parse_frame_header(bytes(0xFF, 0xF3, 0x80, 0x00));
    TEST_ASSERT_EQUAL_UINT8(2, low->version);
    TEST_ASSERT_EQUAL_UINT32(22050, low->sample_rate);
    TEST_ASSERT_EQUAL_UINT16(576, low->samples);
    TEST_ASSERT_EQUAL_UINT16(208, low->size);
    TEST_ASSERT_EQUAL_UINT8(25, core::parse_frame_header(bytes(0xFF, 0xE3, 0x80, 0x00))->version);
    TEST_ASSERT_FALSE(core::same_stream(*fast, *low));
}

void bad_headers_are_rejected()
{
    TEST_ASSERT_FALSE(core::parse_frame_header(bytes(0xFF, 0x1B, 0x90, 0x00)).has_value());
    TEST_ASSERT_FALSE(core::parse_frame_header(bytes(0xFF, 0xFD, 0x90, 0x00)).has_value());
    TEST_ASSERT_FALSE(core::parse_frame_header(bytes(0xFF, 0xFB, 0xF0, 0x00)).has_value());
    TEST_ASSERT_FALSE(core::parse_frame_header(bytes(0xFF, 0xFB, 0x00, 0x00)).has_value());
    TEST_ASSERT_FALSE(core::parse_frame_header(bytes(0xFF, 0xFB, 0x9C, 0x00)).has_value());
    TEST_ASSERT_FALSE(core::parse_frame_header(bytes(0xFF, 0xEB, 0x90, 0x00)).has_value());
}

void xing_frames_bytes_and_toc_are_read_for_stereo_and_mono()
{
    const auto stereo = bytes(0xFF, 0xFB, 0x90, 0x00);
    const auto header = *core::parse_frame_header(stereo);
    const auto table = core::parse_xing(xing_frame(stereo, 36, 1000, 400000), header);
    TEST_ASSERT_TRUE(table.has_value());
    TEST_ASSERT_EQUAL_UINT32(1000, *table->frames);
    TEST_ASSERT_EQUAL_UINT32(400000, *table->bytes);
    TEST_ASSERT_EQUAL_UINT8(99, (*table->toc)[99]);
    TEST_ASSERT_EQUAL_UINT32(26122, core::xing_duration_ms(*table, header));
    const auto mono = bytes(0xFF, 0xFB, 0x90, 0xC0);
    TEST_ASSERT_TRUE(core::parse_xing(xing_frame(mono, 21, 5, 5), *core::parse_frame_header(mono)).has_value());
    TEST_ASSERT_FALSE(core::parse_xing(xing_frame(stereo, 60, 5, 5), header).has_value());
}

void seek_follows_the_toc()
{
    core::XingTable table;
    table.bytes = 256000;
    table.toc.emplace();
    for (std::size_t i = 0; i < 100; ++i) {
        (*table.toc)[i] = static_cast<std::uint8_t>(2 * i);
    }
    const core::SeekRange range{1000, 1417, 257000};
    TEST_ASSERT_EQUAL_UINT32(1000 + 100500, core::seek_offset(range, table, 50000, 100000));
    TEST_ASSERT_EQUAL_UINT32(1000 + 101500, core::seek_offset(range, table, 50500, 100000));
    TEST_ASSERT_EQUAL_UINT32(1000 + 227500, core::seek_offset(range, table, 99500, 100000));
}

void seek_without_a_toc_is_proportional()
{
    const core::SeekRange range{100, 100, 10100};
    TEST_ASSERT_EQUAL_UINT32(2600, core::seek_offset(range, std::nullopt, 25000, 100000));
}

void seek_never_leaves_the_audio()
{
    const core::SeekRange range{100, 517, 10100};
    TEST_ASSERT_EQUAL_UINT32(517, core::seek_offset(range, std::nullopt, 0, 100000));
    TEST_ASSERT_EQUAL_UINT32(10100, core::seek_offset(range, std::nullopt, 200000, 100000));
    TEST_ASSERT_EQUAL_UINT32(517, core::seek_offset(range, std::nullopt, 500, 0));
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(an_id3_tag_size_counts_the_header_and_footer);
    RUN_TEST(a_large_syncsafe_size_is_decoded);
    RUN_TEST(a_128k_44100_stereo_header);
    RUN_TEST(headers_at_48k_and_of_mpeg2);
    RUN_TEST(bad_headers_are_rejected);
    RUN_TEST(xing_frames_bytes_and_toc_are_read_for_stereo_and_mono);
    RUN_TEST(seek_follows_the_toc);
    RUN_TEST(seek_without_a_toc_is_proportional);
    RUN_TEST(seek_never_leaves_the_audio);
    return UNITY_END();
}
