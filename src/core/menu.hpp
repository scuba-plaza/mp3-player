#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/browse.hpp"
#include "core/icon.hpp"
#include "core/library.hpp"
#include "core/player.hpp"
#include "core/queue.hpp"
#include "core/router.hpp"

namespace core {

enum class Topic : std::uint8_t {
    Song,
    Album,
    Artist,
    Genre,
    Playlist,
    PlayingSong,
    QueuedSong,
    SongsList,
    AlbumsList,
    ArtistsList,
    GenresList,
    PlaylistsList,
    SettingsList,
    LetterJump,
    Setting,
    Brightness,
    PairedDevice,
    ConnectedDevice,
    NewDevice,
};

enum class Action : std::uint8_t {
    Play,
    PlayAll,
    PlayNext,
    AddToQueue,
    GoToAlbum,
    GoToArtist,
    Details,
    ShowQueue,
    RemoveFromQueue,
    ClearQueue,
    Sort,
    ResetSetting,
    Connect,
    Disconnect,
    ForgetDevice,
    Repeat,
    SleepTimer,
    Cancel,
};

enum class PageKind : std::uint8_t {
    Actions,
    Choices,
    Confirm,
};

struct Subject {
    Topic topic;
    std::string title;
    std::string detail;
    Sort sort = Sort::AZ;
    bool has_album = true;
};

struct PlayerGroup {
    Repeat repeat;
    Sleep sleep;
};

struct MenuRow {
    std::string label;
    std::string value;
    std::string hint;
    Action action;
    std::uint8_t choice = 0;
    bool selected = false;
};

struct MenuPage {
    std::string title;
    std::string subtitle;
    std::string message;
    PageKind kind = PageKind::Actions;
    std::vector<MenuRow> rows;
    std::size_t focus = 0;
    std::optional<Icon> icon;
};

enum class MenuState : std::uint8_t {
    Open,
    Closed,
};

struct MenuResult {
    MenuState state = MenuState::Open;
    std::optional<Action> action;
    std::uint8_t value = 0;
};

[[nodiscard]] inline const char* repeat_value(Repeat repeat)
{
    constexpr std::array<const char*, 4> values{"Off", "1", "All", "Shuffle"};
    return values[static_cast<std::size_t>(repeat)];
}

[[nodiscard]] inline const char* sleep_value(Sleep sleep)
{
    constexpr std::array<const char*, 6> values{"Off", "15 minutes", "30 minutes", "45 minutes", "1 hour", "End of song"};
    return values[static_cast<std::size_t>(sleep)];
}

[[nodiscard]] inline std::optional<Kind> listed_kind(Topic topic)
{
    switch (topic) {
    case Topic::SongsList:
        return Kind::Song;
    case Topic::AlbumsList:
        return Kind::Album;
    case Topic::ArtistsList:
        return Kind::Artist;
    case Topic::GenresList:
        return Kind::Genre;
    default:
        return std::nullopt;
    }
}

[[nodiscard]] inline std::string subtitle(const Subject& subject)
{
    switch (subject.topic) {
    case Topic::Song:
        return "Song";
    case Topic::Album:
        return "Album";
    case Topic::Artist:
        return "Artist";
    case Topic::Genre:
        return "Genre";
    case Topic::Playlist:
        return "Playlist";
    case Topic::PlayingSong:
        return "Song, now playing";
    case Topic::QueuedSong:
        return "Song, in the queue";
    case Topic::SongsList:
    case Topic::AlbumsList:
    case Topic::ArtistsList:
    case Topic::GenresList:
    case Topic::PlaylistsList:
    case Topic::SettingsList:
        return subject.detail.empty() ? std::string{"List"} : "List, " + subject.detail;
    case Topic::LetterJump:
        return "Letter jump";
    case Topic::Setting:
    case Topic::Brightness:
        return "Setting, " + subject.detail;
    case Topic::PairedDevice:
        return "Device, paired";
    case Topic::ConnectedDevice:
        return "Device, connected";
    case Topic::NewDevice:
        return "Device, new";
    }
    return {};
}

[[nodiscard]] inline std::optional<Icon> topic_icon(Topic topic)
{
    switch (topic) {
    case Topic::Genre:
        return Icon::Note;
    case Topic::SongsList:
    case Topic::PlaylistsList:
        return Icon::List;
    case Topic::AlbumsList:
        return Icon::Record;
    case Topic::Brightness:
        return Icon::Sun;
    case Topic::PairedDevice:
    case Topic::ConnectedDevice:
    case Topic::NewDevice:
        return Icon::Bluetooth;
    default:
        return std::nullopt;
    }
}

[[nodiscard]] inline MenuPage context_page(const Subject& subject, PlayerGroup group)
{
    MenuPage page{subject.title, subtitle(subject), {}, PageKind::Actions, {}, 0, topic_icon(subject.topic)};
    const auto add = [&page](const char* label, Action action) {
        page.rows.push_back({label, {}, {}, action});
    };
    const auto album = [&]() {
        if (subject.has_album) {
            add("Go to album", Action::GoToAlbum);
        }
    };
    switch (subject.topic) {
    case Topic::Song:
        add("Play next", Action::PlayNext);
        add("Add to queue", Action::AddToQueue);
        album();
        add("Go to artist", Action::GoToArtist);
        break;
    case Topic::Album:
        add("Play album", Action::Play);
        add("Play next", Action::PlayNext);
        add("Add to queue", Action::AddToQueue);
        add("Go to artist", Action::GoToArtist);
        break;
    case Topic::Artist:
    case Topic::Genre:
        add("Play all", Action::PlayAll);
        add("Play next", Action::PlayNext);
        add("Add to queue", Action::AddToQueue);
        break;
    case Topic::Playlist:
        add("Play", Action::Play);
        add("Play next", Action::PlayNext);
        add("Add to queue", Action::AddToQueue);
        break;
    case Topic::PlayingSong:
        album();
        add("Go to artist", Action::GoToArtist);
        add("Details", Action::Details);
        add("Queue", Action::ShowQueue);
        break;
    case Topic::QueuedSong:
        add("Remove from queue", Action::RemoveFromQueue);
        album();
        add("Go to artist", Action::GoToArtist);
        add("Clear queue", Action::ClearQueue);
        break;
    case Topic::SongsList:
    case Topic::AlbumsList:
    case Topic::ArtistsList:
    case Topic::GenresList:
        page.rows.push_back({"Sort", sort_name(subject.sort), {}, Action::Sort});
        if (subject.topic == Topic::SongsList) {
            add("Play all", Action::PlayAll);
        }
        break;
    case Topic::PlaylistsList:
    case Topic::SettingsList:
    case Topic::LetterJump:
        break;
    case Topic::Setting:
    case Topic::Brightness:
        add("Reset to default", Action::ResetSetting);
        break;
    case Topic::PairedDevice:
        add("Connect", Action::Connect);
        add("Forget device", Action::ForgetDevice);
        break;
    case Topic::ConnectedDevice:
        add("Disconnect", Action::Disconnect);
        add("Forget device", Action::ForgetDevice);
        break;
    case Topic::NewDevice:
        add("Pair", Action::Connect);
        break;
    }
    page.rows.push_back({"Repeat", repeat_value(group.repeat), {}, Action::Repeat});
    page.rows.push_back({"Sleep timer", sleep_value(group.sleep), {}, Action::SleepTimer});
    return page;
}

[[nodiscard]] inline MenuPage choice_page(std::string title, std::string subtitle, Icon icon, Action action, std::vector<std::pair<std::string, std::string>> choices, std::vector<std::uint8_t> values, std::uint8_t current)
{
    MenuPage page{std::move(title), std::move(subtitle), {}, PageKind::Choices, {}, 0, icon};
    for (std::size_t i = 0; i < choices.size(); ++i) {
        const bool selected = values[i] == current;
        page.rows.push_back({std::move(choices[i].first), {}, std::move(choices[i].second), action, values[i], selected});
        if (selected) {
            page.focus = i;
        }
    }
    return page;
}

[[nodiscard]] inline MenuPage repeat_page(Repeat current)
{
    return choice_page("Repeat", "Applies to every list", Icon::Repeat, Action::Repeat,
        {{"Repeat off", "Stop after the last song"}, {"Repeat 1", "Loop the current song"}, {"Repeat all", "Loop the whole list"}, {"Shuffle", "Random order, never stops"}},
        {0, 1, 2, 3}, static_cast<std::uint8_t>(current));
}

[[nodiscard]] inline MenuPage sleep_page(Sleep current)
{
    std::vector<std::pair<std::string, std::string>> choices;
    std::vector<std::uint8_t> values;
    for (std::uint8_t i = 0; i < 6; ++i) {
        choices.push_back({sleep_value(static_cast<Sleep>(i)), {}});
        values.push_back(i);
    }
    return choice_page("Sleep timer", "Pauses after the time", Icon::Moon, Action::SleepTimer, std::move(choices), std::move(values), static_cast<std::uint8_t>(current));
}

[[nodiscard]] inline MenuPage sort_page(Kind kind, Sort current)
{
    constexpr std::array<const char*, 4> names{"songs", "albums", "artists", "genres"};
    constexpr std::array<const char*, 4> lists{"Songs list", "Albums list", "Artists list", "Genres list"};
    const std::size_t at = static_cast<std::size_t>(kind);
    std::vector<std::pair<std::string, std::string>> choices;
    std::vector<std::uint8_t> values;
    for (const Sort sort : sort_choices(kind)) {
        choices.push_back({sort_name(sort), {}});
        values.push_back(static_cast<std::uint8_t>(sort));
    }
    return choice_page(std::string{"Sort "} + names[at], lists[at], Icon::Sort, Action::Sort, std::move(choices), std::move(values), static_cast<std::uint8_t>(current));
}

[[nodiscard]] inline MenuPage confirm_page(Action action, const Subject& subject)
{
    if (action == Action::ClearQueue) {
        return {"Clear queue?", subject.detail, "Everything after the current song is removed.", PageKind::Confirm, {{"Cancel", {}, {}, Action::Cancel}, {"Clear queue", {}, {}, Action::ClearQueue}}, 0, Icon::Queue};
    }
    return {"Forget device?", subject.title, "You will need to pair it again before it connects.", PageKind::Confirm, {{"Cancel", {}, {}, Action::Cancel}, {"Forget device", {}, {}, Action::ForgetDevice}}, 0, Icon::Bluetooth};
}

class Menu {
public:
    Menu(Subject subject, PlayerGroup group)
        : subject_{std::move(subject)}
        , group_{group}
    {
        pages_.push_back(context_page(subject_, group_));
    }

    [[nodiscard]] const MenuPage& page() const
    {
        return pages_.back();
    }

    [[nodiscard]] const Subject& subject() const
    {
        return subject_;
    }

    MenuResult handle(Command command)
    {
        MenuPage& current = pages_.back();
        const std::size_t size = current.rows.size();
        switch (command) {
        case Command::RowUp:
            current.focus = (current.focus + size - 1) % size;
            return {};
        case Command::RowDown:
            current.focus = (current.focus + 1) % size;
            return {};
        case Command::Activate:
            return activate(current.rows[current.focus], current.kind);
        case Command::Back:
            pages_.pop_back();
            if (pages_.empty()) {
                return {MenuState::Closed, std::nullopt, 0};
            }
            return {};
        case Command::CloseMenu:
        case Command::MainMenu:
            return {MenuState::Closed, std::nullopt, 0};
        default:
            return {};
        }
    }

private:
    MenuResult activate(const MenuRow& row, PageKind kind)
    {
        if (row.action == Action::Cancel) {
            pages_.pop_back();
            return {};
        }
        if (kind == PageKind::Actions) {
            if (std::optional<MenuPage> next = page_for(row.action)) {
                pages_.push_back(std::move(*next));
                return {};
            }
        }
        return {MenuState::Closed, row.action, row.choice};
    }

    [[nodiscard]] std::optional<MenuPage> page_for(Action action) const
    {
        switch (action) {
        case Action::Repeat:
            return repeat_page(group_.repeat);
        case Action::SleepTimer:
            return sleep_page(group_.sleep);
        case Action::Sort:
            return sort_page(*listed_kind(subject_.topic), subject_.sort);
        case Action::ClearQueue:
        case Action::ForgetDevice:
            return confirm_page(action, subject_);
        default:
            return std::nullopt;
        }
    }

    Subject subject_;
    PlayerGroup group_;
    std::vector<MenuPage> pages_;
};

}
