#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/tint.hpp"
#include "platform/card.hpp"

namespace core {

enum class LibraryError : std::uint8_t {
    NoLibrary,
    NewerVersion,
};

enum class Kind : std::uint8_t {
    Song,
    Album,
    Artist,
    Genre,
    Playlist,
};

struct Mosaic {
    Kind kind;
    std::uint16_t index;

    bool operator==(const Mosaic&) const = default;
};

enum class Sort : std::uint8_t {
    AZ,
    Artist,
    Added,
    Year,
    Most,
};

inline constexpr std::uint16_t no_index = 0xFFFF;

struct Counts {
    std::uint16_t tracks;
    std::uint16_t albums;
    std::uint16_t artists;
    std::uint16_t genres;
    std::uint16_t playlists;
};

struct ListRef {
    std::uint32_t at = 0;
    std::uint16_t count = 0;
};

struct Track {
    std::uint32_t title = 0;
    std::uint32_t file = 0;
    std::uint16_t artist = no_index;
    std::uint16_t album = no_index;
    std::uint16_t genre = no_index;
    std::uint8_t number = 0;
    std::uint8_t total = 0;
    std::uint32_t length_ms = 0;
    std::uint16_t year = 0;
    std::uint16_t added = 0;
};

struct Group {
    std::uint32_t name = 0;
    std::uint16_t artist = no_index;
    std::uint16_t genre = no_index;
    std::uint16_t year = 0;
    std::uint16_t added = 0;
    std::uint16_t artist_count = 0;
    std::uint16_t album_count = 0;
    std::uint32_t length_ms = 0;
    ListRef songs;
    ListRef albums;
};

class Letters {
public:
    static constexpr std::size_t hash = 26;

    explicit Letters(std::array<std::uint16_t, 28> starts)
        : starts_{starts}
    {
    }

    [[nodiscard]] std::optional<std::uint16_t> first(std::size_t letter) const
    {
        if (count(letter) == 0) {
            return std::nullopt;
        }
        return starts_[letter];
    }

    [[nodiscard]] std::uint16_t count(std::size_t letter) const
    {
        return static_cast<std::uint16_t>(starts_[letter + 1] - starts_[letter]);
    }

    [[nodiscard]] std::size_t letter_at(std::uint16_t position) const
    {
        std::size_t letter = 0;
        while (letter < hash && starts_[letter + 1] <= position) {
            ++letter;
        }
        return letter;
    }

private:
    std::array<std::uint16_t, 28> starts_;
};

class Library {
public:
    static constexpr std::uint16_t major_version = 1;

    [[nodiscard]] static std::expected<Library, LibraryError> open(const platform::Card& card)
    {
        Bytes<18> header{};
        if (!card.read("PLAYER/HEADER.BIN", 0, header.data) || header.data[0] != 'P' || header.data[1] != 'K' || header.data[2] != 'P' || header.data[3] != 'L') {
            return std::unexpected{LibraryError::NoLibrary};
        }
        header.at = 4;
        if (header.u16() > major_version) {
            return std::unexpected{LibraryError::NewerVersion};
        }
        header.at = 8;
        const Counts counts{header.u16(), header.u16(), header.u16(), header.u16(), header.u16()};
        return Library{card, counts};
    }

    [[nodiscard]] Counts counts() const
    {
        return counts_;
    }

    [[nodiscard]] std::uint16_t count(Kind kind) const
    {
        switch (kind) {
        case Kind::Song:
            return counts_.tracks;
        case Kind::Album:
            return counts_.albums;
        case Kind::Artist:
            return counts_.artists;
        case Kind::Genre:
            return counts_.genres;
        case Kind::Playlist:
            return counts_.playlists;
        }
        return 0;
    }

    [[nodiscard]] Track track(std::uint16_t index) const
    {
        Bytes<24> b = record<24>("PLAYER/TRACKS.BIN", index);
        Track t;
        t.title = b.u32();
        t.file = b.u32();
        t.artist = b.u16();
        t.album = b.u16();
        t.genre = b.u16();
        t.number = b.u8();
        t.total = b.u8();
        t.length_ms = b.u32();
        t.year = b.u16();
        t.added = b.u16();
        return t;
    }

    [[nodiscard]] Group group(Kind kind, std::uint16_t index) const
    {
        Group g;
        switch (kind) {
        case Kind::Song:
            break;
        case Kind::Album: {
            Bytes<24> b = record<24>("PLAYER/ALBUMS.BIN", index);
            g.name = b.u32();
            g.artist = b.u16();
            g.genre = b.u16();
            g.year = b.u16();
            g.added = b.u16();
            g.length_ms = b.u32();
            g.songs = b.list();
            break;
        }
        case Kind::Artist: {
            Bytes<24> b = record<24>("PLAYER/ARTISTS.BIN", index);
            g.name = b.u32();
            g.genre = b.u16();
            g.album_count = b.u16();
            g.length_ms = b.u32();
            g.songs = b.list();
            b.u16();
            g.albums = {b.u32(), g.album_count};
            break;
        }
        case Kind::Genre: {
            Bytes<20> b = record<20>("PLAYER/GENRES.BIN", index);
            g.name = b.u32();
            g.artist_count = b.u16();
            g.album_count = b.u16();
            g.length_ms = b.u32();
            g.songs = b.list();
            break;
        }
        case Kind::Playlist: {
            Bytes<16> b = record<16>("PLAYER/PLAYLIST.BIN", index);
            g.name = b.u32();
            g.length_ms = b.u32();
            g.songs = b.list();
            break;
        }
        }
        return g;
    }

    [[nodiscard]] std::string text(std::uint32_t ref) const
    {
        std::array<std::uint8_t, 1> size{};
        if (!card_->read("PLAYER/STRINGS.BIN", ref, size)) {
            return {};
        }
        std::vector<std::uint8_t> bytes(size[0]);
        if (!card_->read("PLAYER/STRINGS.BIN", ref + 1, bytes)) {
            return {};
        }
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] std::uint16_t entry(ListRef list, std::uint16_t position) const
    {
        return read_u16("PLAYER/LISTS.BIN", 2 * (list.at + position));
    }

    [[nodiscard]] std::uint16_t ordered(Kind kind, Sort sort, std::uint16_t position) const
    {
        const std::string_view file = order_file(kind, sort);
        if (file.empty()) {
            return position;
        }
        return read_u16(file, 2U * position);
    }

    [[nodiscard]] Letters letters(Kind kind) const
    {
        std::array<std::uint16_t, 28> starts{};
        const std::string_view file = letter_file(kind);
        for (std::size_t i = 0; i < starts.size(); ++i) {
            starts[i] = file.empty() ? 0 : read_u16(file, static_cast<std::uint32_t>(2 * i));
        }
        return Letters{starts};
    }

    [[nodiscard]] std::optional<std::uint16_t> track_cover(std::uint16_t track) const
    {
        return cover_entry("PLAYER/TRKCOV.BIN", track);
    }

    [[nodiscard]] std::optional<std::uint16_t> album_cover(std::uint16_t album) const
    {
        return cover_entry("PLAYER/ALBCOV.BIN", album);
    }

    [[nodiscard]] Color tint(std::uint16_t cover) const
    {
        Bytes<4> b = record<4>("PLAYER/TINTS.BIN", cover);
        if (b.data == std::array<std::uint8_t, 4>{}) {
            return palette::neutral;
        }
        return {b.data[0], b.data[1], b.data[2]};
    }

    [[nodiscard]] bool cover_pixels(std::uint16_t size, std::uint16_t cover, std::span<std::uint8_t> out) const
    {
        const std::uint32_t bytes = 2U * size * size;
        return out.size() == bytes && card_->read(std::format("PLAYER/COV{}.BIN", size), bytes * cover, out);
    }

    [[nodiscard]] bool mosaic_pixels(Mosaic mosaic, std::span<std::uint8_t> out) const
    {
        constexpr std::uint32_t bytes = 2U * 38 * 38;
        std::string_view file;
        switch (mosaic.kind) {
        case Kind::Artist:
            file = "PLAYER/ARTMOS.BIN";
            break;
        case Kind::Genre:
            file = "PLAYER/GENMOS.BIN";
            break;
        case Kind::Playlist:
            file = "PLAYER/MOSAIC.BIN";
            break;
        case Kind::Song:
        case Kind::Album:
            return false;
        }
        return out.size() == bytes && card_->read(file, bytes * mosaic.index, out);
    }

    [[nodiscard]] static std::string_view order_file(Kind kind, Sort sort)
    {
        constexpr std::array<std::array<std::string_view, 5>, 5> files{{
            {"PLAYER/SONGAZ.ORD", "PLAYER/SONGART.ORD", "PLAYER/SONGADD.ORD", "PLAYER/SONGYEAR.ORD", ""},
            {"PLAYER/ALBAZ.ORD", "PLAYER/ALBART.ORD", "PLAYER/ALBADD.ORD", "PLAYER/ALBYEAR.ORD", ""},
            {"PLAYER/ARTAZ.ORD", "", "", "", "PLAYER/ARTMOST.ORD"},
            {"PLAYER/GENAZ.ORD", "", "", "", "PLAYER/GENMOST.ORD"},
            {"", "", "", "", ""},
        }};
        return files[static_cast<std::size_t>(kind)][static_cast<std::size_t>(sort)];
    }

private:
    template <std::size_t N>
    struct Bytes {
        std::array<std::uint8_t, N> data{};
        std::size_t at = 0;

        std::uint8_t u8()
        {
            return data[at++];
        }

        std::uint16_t u16()
        {
            const auto low = u8();
            return static_cast<std::uint16_t>(low | (u8() << 8));
        }

        std::uint32_t u32()
        {
            const std::uint32_t low = u16();
            return low | (std::uint32_t{u16()} << 16);
        }

        ListRef list()
        {
            const std::uint32_t start = u32();
            return {start, u16()};
        }
    };

    Library(const platform::Card& card, Counts counts)
        : card_{&card}
        , counts_{counts}
    {
    }

    template <std::size_t N>
    [[nodiscard]] Bytes<N> record(std::string_view file, std::uint16_t index) const
    {
        Bytes<N> bytes;
        if (!card_->read(file, static_cast<std::uint32_t>(N * index), bytes.data)) {
            bytes.data.fill(0);
        }
        return bytes;
    }

    [[nodiscard]] std::uint16_t read_u16(std::string_view file, std::uint32_t offset) const
    {
        Bytes<2> bytes;
        if (!card_->read(file, offset, bytes.data)) {
            return 0;
        }
        return bytes.u16();
    }

    [[nodiscard]] std::optional<std::uint16_t> cover_entry(std::string_view file, std::uint16_t index) const
    {
        Bytes<2> bytes;
        if (!card_->read(file, 2U * index, bytes.data)) {
            return std::nullopt;
        }
        const std::uint16_t cover = bytes.u16();
        if (cover == no_index) {
            return std::nullopt;
        }
        return cover;
    }

    [[nodiscard]] static std::string_view letter_file(Kind kind)
    {
        constexpr std::array<std::string_view, 5> files{"PLAYER/SONGAZ.LET", "PLAYER/ALBAZ.LET", "PLAYER/ARTAZ.LET", "PLAYER/GENAZ.LET", ""};
        return files[static_cast<std::size_t>(kind)];
    }

    const platform::Card* card_;
    Counts counts_;
};

}
