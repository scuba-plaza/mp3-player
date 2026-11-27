#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/format.hpp"
#include "core/library.hpp"

namespace core {

enum class Style : std::uint8_t {
    List,
    Page,
};

struct Row {
    std::string title;
    std::string detail;
    std::uint8_t number = 0;
    std::string trailing;
};

struct Detail {
    std::string label;
    std::string value;
};

class List {
public:
    [[nodiscard]] static List all(const Library& library, Kind kind, Sort sort)
    {
        return List{kind, sort, std::nullopt, library.count(kind), Style::List};
    }

    [[nodiscard]] static List members(Kind kind, ListRef ref, Style style = Style::List)
    {
        return List{kind, Sort::AZ, ref, ref.count, style};
    }

    [[nodiscard]] Kind kind() const
    {
        return kind_;
    }

    [[nodiscard]] Sort sort() const
    {
        return sort_;
    }

    [[nodiscard]] std::uint16_t size() const
    {
        return size_;
    }

    [[nodiscard]] Style style() const
    {
        return style_;
    }

    [[nodiscard]] std::uint16_t index(const Library& library, std::uint16_t position) const
    {
        if (members_) {
            return library.entry(*members_, position);
        }
        return library.ordered(kind_, sort_, position);
    }

private:
    List(Kind kind, Sort sort, std::optional<ListRef> members, std::uint16_t size, Style style)
        : kind_{kind}
        , sort_{sort}
        , members_{members}
        , size_{size}
        , style_{style}
    {
    }

    Kind kind_;
    Sort sort_;
    std::optional<ListRef> members_;
    std::uint16_t size_;
    Style style_;
};

[[nodiscard]] inline std::span<const Sort> sort_choices(Kind kind)
{
    static constexpr std::array<Sort, 4> four{Sort::AZ, Sort::Artist, Sort::Added, Sort::Year};
    static constexpr std::array<Sort, 2> two{Sort::AZ, Sort::Most};
    switch (kind) {
    case Kind::Song:
    case Kind::Album:
        return four;
    case Kind::Artist:
    case Kind::Genre:
        return two;
    case Kind::Playlist:
        break;
    }
    return {};
}

[[nodiscard]] inline const char* sort_name(Sort sort)
{
    constexpr std::array<const char*, 5> names{"A to Z", "Artist", "Recently added", "Release year", "Most songs"};
    return names[static_cast<std::size_t>(sort)];
}

class Sorts {
public:
    [[nodiscard]] Sort get(Kind kind) const
    {
        return sorts_[static_cast<std::size_t>(kind)];
    }

    void set(Kind kind, Sort sort)
    {
        sorts_[static_cast<std::size_t>(kind)] = sort;
    }

private:
    std::array<Sort, 5> sorts_{};
};

[[nodiscard]] inline Row row(const Library& library, const List& list, std::uint16_t position)
{
    const std::uint16_t index = list.index(library, position);
    if (list.kind() == Kind::Song) {
        const Track track = library.track(index);
        if (list.style() == Style::Page) {
            return {library.text(track.title), {}, track.number, clock(track.length_ms)};
        }
        const std::string artist = track.artist == no_index ? std::string{} : library.text(library.group(Kind::Artist, track.artist).name);
        return {library.text(track.title), artist, 0, {}};
    }
    const Group group = library.group(list.kind(), index);
    if (list.kind() == Kind::Album && list.style() == Style::List) {
        const std::string artist = group.artist == no_index ? std::string{} : library.text(library.group(Kind::Artist, group.artist).name);
        return {library.text(group.name), artist, 0, {}};
    }
    return {library.text(group.name), songs_text(group.songs.count), 0, {}};
}

[[nodiscard]] inline std::vector<Detail> details(const Library& library, Kind kind, std::uint16_t index)
{
    std::vector<Detail> out;
    const auto name = [&library](Kind of, std::uint16_t at) {
        return library.text(library.group(of, at).name);
    };
    const auto add_name = [&](const char* label, Kind of, std::uint16_t at) {
        if (at != no_index) {
            out.push_back({label, name(of, at)});
        }
    };
    if (kind == Kind::Song) {
        const Track track = library.track(index);
        add_name("Artist", Kind::Artist, track.artist);
        add_name("Album", Kind::Album, track.album);
        add_name("Genre", Kind::Genre, track.genre);
        if (track.number != 0) {
            out.push_back({"Track", track.total != 0 ? std::format("{} of {}", track.number, track.total) : std::format("{}", track.number)});
        }
        out.push_back({"Length", clock(track.length_ms)});
        out.push_back({"Added", date_text(track.added)});
        return out;
    }
    const Group group = library.group(kind, index);
    const std::string songs = std::format("{}", group.songs.count);
    switch (kind) {
    case Kind::Song:
        break;
    case Kind::Album:
        add_name("Artist", Kind::Artist, group.artist);
        out.push_back({"Songs", songs});
        out.push_back({"Length", length_text(group.length_ms)});
        add_name("Genre", Kind::Genre, group.genre);
        if (group.year != 0) {
            out.push_back({"Released", std::format("{}", group.year)});
        }
        out.push_back({"Added", date_text(group.added)});
        break;
    case Kind::Artist:
        out.push_back({"Songs", songs});
        out.push_back({"Albums", std::format("{}", group.album_count)});
        out.push_back({"Length", length_text(group.length_ms)});
        add_name("Genre", Kind::Genre, group.genre);
        break;
    case Kind::Genre:
        out.push_back({"Songs", songs});
        out.push_back({"Artists", std::format("{}", group.artist_count)});
        out.push_back({"Albums", std::format("{}", group.album_count)});
        out.push_back({"Length", length_text(group.length_ms)});
        break;
    case Kind::Playlist:
        out.push_back({"Songs", songs});
        out.push_back({"Length", length_text(group.length_ms)});
        out.push_back({"Made on", "Computer"});
        out.push_back({"Order", "As made"});
        break;
    }
    return out;
}

}
