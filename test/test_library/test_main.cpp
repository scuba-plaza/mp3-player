#include <unity.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "core/browse.hpp"
#include "core/library.hpp"
#include "platform/folder_card.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

const platform::FolderCard card{"fixtures/card"};

void header_counts_match_the_fixture_card()
{
    const auto library = core::Library::open(card);
    TEST_ASSERT_TRUE(library.has_value());
    const core::Counts counts = library->counts();
    TEST_ASSERT_EQUAL(30, counts.tracks);
    TEST_ASSERT_EQUAL(7, counts.albums);
    TEST_ASSERT_EQUAL(6, counts.artists);
    TEST_ASSERT_EQUAL(6, counts.genres);
    TEST_ASSERT_EQUAL(3, counts.playlists);
}

void a_card_without_a_library_is_refused()
{
    const platform::FolderCard empty{"fixtures"};
    TEST_ASSERT_TRUE(core::Library::open(empty).error() == core::LibraryError::NoLibrary);
}

class HeaderOnlyCard final : public platform::Card {
public:
    [[nodiscard]] bool read(std::string_view file, std::uint32_t offset, std::span<std::uint8_t> out) const override
    {
        constexpr std::array<std::uint8_t, 18> header{'P', 'K', 'P', 'L', 2, 0, 0, 0};
        if (file != "PLAYER/HEADER.BIN" || offset + out.size() > header.size()) {
            return false;
        }
        std::copy_n(header.begin() + offset, out.size(), out.begin());
        return true;
    }
};

void a_library_of_a_newer_major_version_is_refused()
{
    TEST_ASSERT_TRUE(core::Library::open(HeaderOnlyCard{}).error() == core::LibraryError::NewerVersion);
}

void songs_in_a_to_z_order_start_with_the_first_b_title()
{
    const auto library = core::Library::open(card);
    const core::List songs = core::List::all(*library, core::Kind::Song, core::Sort::AZ);
    TEST_ASSERT_EQUAL(30, songs.size());
    const core::Row first = core::row(*library, songs, 0);
    TEST_ASSERT_EQUAL_STRING("Barn Dance", first.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Cora Vale", first.detail.c_str());
    TEST_ASSERT_EQUAL_STRING("4 AM", core::row(*library, songs, 29).title.c_str());
}

void letter_jump_lands_on_the_first_row_of_a_letter_and_hash_comes_last()
{
    const auto library = core::Library::open(card);
    const core::Letters letters = library->letters(core::Kind::Song);
    TEST_ASSERT_TRUE(letters.first(1) == 0);
    TEST_ASSERT_EQUAL(5, letters.count(1));
    TEST_ASSERT_TRUE(letters.first(11) == 11);
    TEST_ASSERT_FALSE(letters.first(0).has_value());
    TEST_ASSERT_FALSE(letters.first(4).has_value());
    TEST_ASSERT_TRUE(letters.first(core::Letters::hash) == 29);
    TEST_ASSERT_EQUAL(1, letters.letter_at(0));
    TEST_ASSERT_EQUAL(11, letters.letter_at(13));
    TEST_ASSERT_EQUAL(core::Letters::hash, letters.letter_at(29));
}

void group_rows_show_the_artist_or_the_song_count()
{
    const auto library = core::Library::open(card);
    const core::Row artist = core::row(*library, core::List::all(*library, core::Kind::Artist, core::Sort::AZ), 1);
    TEST_ASSERT_EQUAL_STRING("Bruno Castell", artist.title.c_str());
    TEST_ASSERT_EQUAL_STRING("5 songs", artist.detail.c_str());
    const core::Row album = core::row(*library, core::List::all(*library, core::Kind::Album, core::Sort::AZ), 0);
    TEST_ASSERT_EQUAL_STRING("Early Days", album.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Cora Vale", album.detail.c_str());
    const core::Row most = core::row(*library, core::List::all(*library, core::Kind::Genre, core::Sort::Most), 0);
    TEST_ASSERT_EQUAL_STRING("Folk", most.title.c_str());
    TEST_ASSERT_EQUAL_STRING("6 songs", most.detail.c_str());
}

void an_album_page_lists_its_tracks_by_number_with_their_length()
{
    const auto library = core::Library::open(card);
    const core::Group album = library->group(core::Kind::Album, 1);
    TEST_ASSERT_EQUAL_STRING("Night Train", library->text(album.name).c_str());
    const core::List tracks = core::List::members(core::Kind::Song, album.songs, core::Style::Page);
    TEST_ASSERT_EQUAL(4, tracks.size());
    const core::Row first = core::row(*library, tracks, 0);
    TEST_ASSERT_EQUAL(1, first.number);
    TEST_ASSERT_EQUAL_STRING("Night Train", first.title.c_str());
    TEST_ASSERT_EQUAL_STRING("2:35", first.trailing.c_str());
    TEST_ASSERT_EQUAL_STRING("4:26", core::row(*library, tracks, 3).trailing.c_str());
}

void an_artist_page_lists_albums_with_their_song_counts()
{
    const auto library = core::Library::open(card);
    const core::Group bruno = library->group(core::Kind::Artist, 1);
    TEST_ASSERT_EQUAL(5, bruno.songs.count);
    const core::Row album = core::row(*library, core::List::members(core::Kind::Album, bruno.albums, core::Style::Page), 0);
    TEST_ASSERT_EQUAL_STRING("Night Train", album.title.c_str());
    TEST_ASSERT_EQUAL_STRING("4 songs", album.detail.c_str());
}

void playlists_keep_the_order_they_were_made_in()
{
    const auto library = core::Library::open(card);
    const core::List playlists = core::List::all(*library, core::Kind::Playlist, core::Sort::AZ);
    TEST_ASSERT_EQUAL_STRING("Road trip", core::row(*library, playlists, 0).title.c_str());
    TEST_ASSERT_EQUAL_STRING("0 songs", core::row(*library, playlists, 2).detail.c_str());
    const core::List road = core::List::members(core::Kind::Song, library->group(core::Kind::Playlist, 0).songs);
    TEST_ASSERT_EQUAL(8, road.size());
    const core::Row first = core::row(*library, road, 0);
    TEST_ASSERT_EQUAL_STRING("Overdrive", first.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Delta Nine", first.detail.c_str());
}

void assert_details(const std::vector<core::Detail>& expected, const std::vector<core::Detail>& actual)
{
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_EQUAL_STRING(expected[i].label.c_str(), actual[i].label.c_str());
        TEST_ASSERT_EQUAL_STRING(expected[i].value.c_str(), actual[i].value.c_str());
    }
}

void lengths_and_dates_read_as_on_the_details_pages()
{
    TEST_ASSERT_EQUAL_STRING("14 min", core::length_text(842'000).c_str());
    TEST_ASSERT_EQUAL_STRING("2 h 12 min", core::length_text(7'920'000).c_str());
    TEST_ASSERT_EQUAL_STRING("1 h", core::length_text(3'600'000).c_str());
    TEST_ASSERT_EQUAL_STRING("12 Mar 2024", core::date_text(19794).c_str());
    TEST_ASSERT_EQUAL_STRING("1 Jan 1970", core::date_text(0).c_str());
}

void song_details_leave_out_what_the_song_does_not_have()
{
    const auto library = core::Library::open(card);
    assert_details({{"Artist", "Bruno Castell"}, {"Album", "Night Train"}, {"Genre", "Jazz"}, {"Track", "1 of 4"}, {"Length", "2:35"}, {"Added", "16 Jan 2024"}}, core::details(*library, core::Kind::Song, 5));
    assert_details({{"Artist", "Bruno Castell"}, {"Genre", "Jazz"}, {"Length", "5:23"}, {"Added", "28 Mar 2024"}}, core::details(*library, core::Kind::Song, 29));
}

void group_details_match_the_details_pages()
{
    const auto library = core::Library::open(card);
    assert_details({{"Artist", "Bruno Castell"}, {"Songs", "4"}, {"Length", "14 min"}, {"Genre", "Jazz"}, {"Released", "2012"}, {"Added", "25 Jan 2024"}}, core::details(*library, core::Kind::Album, 1));
    assert_details({{"Songs", "5"}, {"Albums", "1"}, {"Length", "19 min"}, {"Genre", "Jazz"}}, core::details(*library, core::Kind::Artist, 1));
    assert_details({{"Songs", "6"}, {"Artists", "1"}, {"Albums", "2"}, {"Length", "24 min"}}, core::details(*library, core::Kind::Genre, 2));
    assert_details({{"Songs", "8"}, {"Length", "34 min"}, {"Made on", "Computer"}, {"Order", "As made"}}, core::details(*library, core::Kind::Playlist, 0));
}

void each_list_remembers_its_own_sort_from_the_choices_it_offers()
{
    core::Sorts sorts;
    TEST_ASSERT_TRUE(sorts.get(core::Kind::Song) == core::Sort::AZ);
    sorts.set(core::Kind::Song, core::Sort::Added);
    sorts.set(core::Kind::Artist, core::Sort::Most);
    TEST_ASSERT_TRUE(sorts.get(core::Kind::Song) == core::Sort::Added);
    TEST_ASSERT_TRUE(sorts.get(core::Kind::Album) == core::Sort::AZ);
    TEST_ASSERT_TRUE(sorts.get(core::Kind::Artist) == core::Sort::Most);
    TEST_ASSERT_EQUAL_size_t(4, core::sort_choices(core::Kind::Album).size());
    TEST_ASSERT_EQUAL_size_t(2, core::sort_choices(core::Kind::Genre).size());
    TEST_ASSERT_TRUE(core::sort_choices(core::Kind::Genre)[1] == core::Sort::Most);
    TEST_ASSERT_EQUAL_STRING("Recently added", core::sort_name(core::Sort::Added));
}


void covers_and_tints_come_from_the_card()
{
    const auto library = core::Library::open(card);
    TEST_ASSERT_TRUE(library->track_cover(0) == 0);
    TEST_ASSERT_TRUE(library->track_cover(5) == 1);
    TEST_ASSERT_TRUE(library->track_cover(29) == 7);
    TEST_ASSERT_TRUE(library->album_cover(1) == 1);
    TEST_ASSERT_TRUE(library->tint(0) == core::hex(0xC16060));
    std::vector<std::uint8_t> pixels(38 * 38 * 2);
    TEST_ASSERT_TRUE(library->cover_pixels(38, 0, pixels));
    TEST_ASSERT_FALSE(library->cover_pixels(38, 99, pixels));
    TEST_ASSERT_TRUE(library->mosaic_pixels({core::Kind::Artist, 0}, pixels));
    TEST_ASSERT_TRUE(library->mosaic_pixels({core::Kind::Genre, 0}, pixels));
    TEST_ASSERT_TRUE(library->mosaic_pixels({core::Kind::Playlist, 0}, pixels));
    TEST_ASSERT_FALSE(library->mosaic_pixels({core::Kind::Genre, 99}, pixels));
    TEST_ASSERT_FALSE(library->mosaic_pixels({core::Kind::Album, 0}, pixels));
    TEST_ASSERT_FALSE(library->mosaic_pixels({core::Kind::Artist, 99}, pixels));
}


void arabic_names_keep_their_text_and_sort_by_their_latin_spelling()
{
    const platform::FolderCard arabic{"fixtures/arabic-card"};
    const auto library = core::Library::open(arabic);
    TEST_ASSERT_TRUE(library.has_value());
    const core::List songs = core::List::all(*library, core::Kind::Song, core::Sort::AZ);
    const core::Row first = core::row(*library, songs, 0);
    TEST_ASSERT_EQUAL_STRING("ألف ليلة وليلة (تسجيل حفل حي)", first.title.c_str());
    TEST_ASSERT_EQUAL_STRING("ليلى نور", first.detail.c_str());
    const core::Letters artists = library->letters(core::Kind::Artist);
    TEST_ASSERT_EQUAL_UINT16(1, artists.count('L' - 'A'));
    TEST_ASSERT_EQUAL_UINT16(1, artists.count('S' - 'A'));
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(header_counts_match_the_fixture_card);
    RUN_TEST(a_card_without_a_library_is_refused);
    RUN_TEST(a_library_of_a_newer_major_version_is_refused);
    RUN_TEST(songs_in_a_to_z_order_start_with_the_first_b_title);
    RUN_TEST(letter_jump_lands_on_the_first_row_of_a_letter_and_hash_comes_last);
    RUN_TEST(group_rows_show_the_artist_or_the_song_count);
    RUN_TEST(an_album_page_lists_its_tracks_by_number_with_their_length);
    RUN_TEST(an_artist_page_lists_albums_with_their_song_counts);
    RUN_TEST(playlists_keep_the_order_they_were_made_in);
    RUN_TEST(lengths_and_dates_read_as_on_the_details_pages);
    RUN_TEST(song_details_leave_out_what_the_song_does_not_have);
    RUN_TEST(group_details_match_the_details_pages);
    RUN_TEST(each_list_remembers_its_own_sort_from_the_choices_it_offers);
    RUN_TEST(covers_and_tints_come_from_the_card);
    RUN_TEST(arabic_names_keep_their_text_and_sort_by_their_latin_spelling);
    return UNITY_END();
}
