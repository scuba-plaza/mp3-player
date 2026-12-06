#include <unity.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/cached_card.hpp"
#include "platform/files.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

class MemoryFiles final : public platform::Files {
public:
    [[nodiscard]] std::optional<std::size_t> read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) override
    {
        ++reads;
        longest = std::max(longest, out.size());
        const auto found = content.find(std::string{file});
        if (failing || found == content.end()) {
            return std::nullopt;
        }
        const std::vector<std::uint8_t>& bytes = found->second;
        const std::size_t start = std::min<std::size_t>(offset, bytes.size());
        const std::size_t count = std::min(out.size(), bytes.size() - start);
        std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(start), count, out.begin());
        return count;
    }

    void close() override
    {
        ++closes;
    }

    std::map<std::string, std::vector<std::uint8_t>> content;
    int reads = 0;
    int closes = 0;
    std::size_t longest = 0;
    bool failing = false;
};

std::vector<std::uint8_t> counting(std::size_t size, std::uint8_t from = 0)
{
    std::vector<std::uint8_t> bytes(size);
    std::iota(bytes.begin(), bytes.end(), from);
    return bytes;
}

void a_read_returns_the_bytes_at_the_offset()
{
    MemoryFiles files;
    files.content["A"] = counting(40);
    const platform::CachedCard card{files, 16, 4};
    std::array<std::uint8_t, 3> out{};
    TEST_ASSERT_TRUE(card.read("A", 5, out));
    TEST_ASSERT_TRUE((out == std::array<std::uint8_t, 3>{5, 6, 7}));
}

void reads_within_a_loaded_block_do_not_touch_the_files_again()
{
    MemoryFiles files;
    files.content["A"] = counting(40);
    const platform::CachedCard card{files, 16, 4};
    std::array<std::uint8_t, 2> out{};
    TEST_ASSERT_TRUE(card.read("A", 0, out));
    TEST_ASSERT_TRUE(card.read("A", 14, out));
    TEST_ASSERT_TRUE(card.read("A", 6, out));
    TEST_ASSERT_EQUAL(1, files.reads);
    TEST_ASSERT_EQUAL(16, files.longest);
}

void a_read_across_a_block_edge_joins_both_blocks()
{
    MemoryFiles files;
    files.content["A"] = counting(40);
    const platform::CachedCard card{files, 16, 4};
    std::array<std::uint8_t, 4> out{};
    TEST_ASSERT_TRUE(card.read("A", 14, out));
    TEST_ASSERT_TRUE((out == std::array<std::uint8_t, 4>{14, 15, 16, 17}));
    TEST_ASSERT_EQUAL(2, files.reads);
}

void blocks_of_different_files_are_kept_apart()
{
    MemoryFiles files;
    files.content["A"] = counting(16);
    files.content["B"] = counting(16, 100);
    const platform::CachedCard card{files, 16, 4};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_TRUE(card.read("A", 1, out));
    TEST_ASSERT_EQUAL(1, out[0]);
    TEST_ASSERT_TRUE(card.read("B", 1, out));
    TEST_ASSERT_EQUAL(101, out[0]);
    TEST_ASSERT_TRUE(card.read("A", 2, out));
    TEST_ASSERT_EQUAL(2, out[0]);
    TEST_ASSERT_EQUAL(2, files.reads);
}

void the_least_recently_used_block_makes_room()
{
    MemoryFiles files;
    files.content["A"] = counting(48);
    const platform::CachedCard card{files, 16, 2};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_TRUE(card.read("A", 0, out));
    TEST_ASSERT_TRUE(card.read("A", 16, out));
    TEST_ASSERT_TRUE(card.read("A", 0, out));
    TEST_ASSERT_TRUE(card.read("A", 32, out));
    TEST_ASSERT_EQUAL(3, files.reads);
    TEST_ASSERT_TRUE(card.read("A", 0, out));
    TEST_ASSERT_EQUAL(3, files.reads);
    TEST_ASSERT_TRUE(card.read("A", 16, out));
    TEST_ASSERT_EQUAL(16, out[0]);
    TEST_ASSERT_EQUAL(4, files.reads);
}

void reads_past_the_end_of_a_file_fail()
{
    MemoryFiles files;
    files.content["A"] = counting(20);
    const platform::CachedCard card{files, 16, 4};
    std::array<std::uint8_t, 4> out{};
    TEST_ASSERT_TRUE(card.read("A", 16, out));
    TEST_ASSERT_FALSE(card.read("A", 17, out));
    TEST_ASSERT_FALSE(card.read("A", 20, out));
    TEST_ASSERT_FALSE(card.read("A", 400, out));
}

void a_failed_read_is_tried_again()
{
    MemoryFiles files;
    files.content["A"] = counting(16);
    files.failing = true;
    const platform::CachedCard card{files, 16, 4};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_FALSE(card.read("A", 3, out));
    files.failing = false;
    TEST_ASSERT_TRUE(card.read("A", 3, out));
    TEST_ASSERT_EQUAL(3, out[0]);
}

void a_read_longer_than_a_block_goes_straight_to_the_file_and_keeps_the_cache()
{
    MemoryFiles files;
    files.content["A"] = counting(16);
    files.content["BIG"] = counting(100);
    const platform::CachedCard card{files, 16, 1};
    std::array<std::uint8_t, 1> small{};
    std::array<std::uint8_t, 50> big{};
    TEST_ASSERT_TRUE(card.read("A", 0, small));
    TEST_ASSERT_TRUE(card.read("BIG", 10, big));
    TEST_ASSERT_EQUAL(10, big[0]);
    TEST_ASSERT_EQUAL(59, big[49]);
    TEST_ASSERT_EQUAL(50, files.longest);
    TEST_ASSERT_TRUE(card.read("A", 0, small));
    TEST_ASSERT_EQUAL(2, files.reads);
    TEST_ASSERT_FALSE(card.read("BIG", 60, big));
}

void clearing_forgets_the_blocks_and_closes_the_files()
{
    MemoryFiles files;
    files.content["A"] = counting(16);
    platform::CachedCard card{files, 16, 4};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_TRUE(card.read("A", 0, out));
    files.content["A"] = counting(16, 50);
    card.clear();
    TEST_ASSERT_EQUAL(1, files.closes);
    TEST_ASSERT_TRUE(card.read("A", 0, out));
    TEST_ASSERT_EQUAL(50, out[0]);
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_read_returns_the_bytes_at_the_offset);
    RUN_TEST(reads_within_a_loaded_block_do_not_touch_the_files_again);
    RUN_TEST(a_read_across_a_block_edge_joins_both_blocks);
    RUN_TEST(blocks_of_different_files_are_kept_apart);
    RUN_TEST(the_least_recently_used_block_makes_room);
    RUN_TEST(reads_past_the_end_of_a_file_fail);
    RUN_TEST(a_failed_read_is_tried_again);
    RUN_TEST(a_read_longer_than_a_block_goes_straight_to_the_file_and_keeps_the_cache);
    RUN_TEST(clearing_forgets_the_blocks_and_closes_the_files);
    return UNITY_END();
}
