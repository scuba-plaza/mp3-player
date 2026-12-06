#include <unity.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "core/library.hpp"
#include "platform/cached_card.hpp"
#include "platform/folder_card.hpp"
#include "platform/open_files.hpp"

namespace {

const std::filesystem::path folder = ".pio/test-open-files";

void put(const std::string& name, const std::string& text)
{
    std::ofstream file{folder / name, std::ios::binary | std::ios::trunc};
    file << text;
}

}

void setUp()
{
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    put("A", "abcdef");
    put("B", "uvwxyz");
    put("C", "123456");
}

void tearDown()
{
    std::filesystem::remove_all(folder);
}

namespace {

void a_read_returns_the_bytes_at_the_offset()
{
    platform::OpenFiles files{folder.string(), 2};
    std::array<std::uint8_t, 3> out{};
    TEST_ASSERT_TRUE(files.read("A", 2, out) == 3U);
    TEST_ASSERT_TRUE((out == std::array<std::uint8_t, 3>{'c', 'd', 'e'}));
}

void a_read_at_the_end_of_a_file_is_short()
{
    platform::OpenFiles files{folder.string(), 2};
    std::array<std::uint8_t, 4> out{};
    TEST_ASSERT_TRUE(files.read("A", 4, out) == 2U);
    TEST_ASSERT_TRUE(files.read("A", 9, out) == 0U);
    TEST_ASSERT_TRUE(files.read("A", 0, out) == 4U);
}

void a_missing_file_fails_to_read()
{
    platform::OpenFiles files{folder.string(), 2};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_FALSE(files.read("NONE", 0, out).has_value());
}

void a_file_stays_open_between_reads()
{
    platform::OpenFiles files{folder.string(), 2};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_TRUE(files.read("A", 0, out) == 1U);
    std::filesystem::remove(folder / "A");
    TEST_ASSERT_TRUE(files.read("A", 1, out) == 1U);
    TEST_ASSERT_EQUAL('b', out[0]);
}

void the_least_recently_used_file_is_closed_when_too_many_are_open()
{
    platform::OpenFiles files{folder.string(), 2};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_TRUE(files.read("A", 0, out) == 1U);
    TEST_ASSERT_TRUE(files.read("B", 0, out) == 1U);
    TEST_ASSERT_TRUE(files.read("A", 0, out) == 1U);
    TEST_ASSERT_TRUE(files.read("C", 0, out) == 1U);
    std::filesystem::remove(folder / "A");
    std::filesystem::remove(folder / "B");
    TEST_ASSERT_TRUE(files.read("A", 0, out) == 1U);
    TEST_ASSERT_FALSE(files.read("B", 0, out).has_value());
}

void closing_lets_go_of_every_file()
{
    platform::OpenFiles files{folder.string(), 2};
    std::array<std::uint8_t, 1> out{};
    TEST_ASSERT_TRUE(files.read("A", 0, out) == 1U);
    std::filesystem::remove(folder / "A");
    files.close();
    TEST_ASSERT_FALSE(files.read("A", 0, out).has_value());
}

void a_library_reads_the_same_through_the_cache_as_from_the_folder()
{
    const platform::FolderCard plain{"fixtures/card"};
    platform::OpenFiles files{"fixtures/card", 3};
    const platform::CachedCard cached{files, 64, 5};
    const auto expected = core::Library::open(plain);
    const auto actual = core::Library::open(cached);
    TEST_ASSERT_TRUE(actual.has_value());
    for (std::uint16_t i = 0; i < expected->counts().tracks; ++i) {
        const std::uint16_t track = expected->ordered(core::Kind::Song, core::Sort::Artist, i);
        TEST_ASSERT_EQUAL(track, actual->ordered(core::Kind::Song, core::Sort::Artist, i));
        TEST_ASSERT_EQUAL_STRING(expected->text(expected->track(track).title).c_str(), actual->text(actual->track(track).title).c_str());
        if (const std::optional<std::uint16_t> cover = expected->track_cover(track)) {
            std::vector<std::uint8_t> first(2U * 22 * 22);
            std::vector<std::uint8_t> second(first.size());
            TEST_ASSERT_TRUE(expected->cover_pixels(22, *cover, first));
            TEST_ASSERT_TRUE(actual->cover_pixels(22, *cover, second));
            TEST_ASSERT_TRUE(first == second);
        }
    }
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_read_returns_the_bytes_at_the_offset);
    RUN_TEST(a_read_at_the_end_of_a_file_is_short);
    RUN_TEST(a_missing_file_fails_to_read);
    RUN_TEST(a_file_stays_open_between_reads);
    RUN_TEST(the_least_recently_used_file_is_closed_when_too_many_are_open);
    RUN_TEST(closing_lets_go_of_every_file);
    RUN_TEST(a_library_reads_the_same_through_the_cache_as_from_the_folder);
    return UNITY_END();
}
