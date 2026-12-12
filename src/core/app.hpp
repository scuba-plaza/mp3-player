#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "core/browse.hpp"
#include "core/key.hpp"
#include "core/library.hpp"
#include "core/menu.hpp"
#include "core/navigation.hpp"
#include "core/player.hpp"
#include "core/router.hpp"
#include "core/view.hpp"
#include "platform/bluetooth.hpp"
#include "platform/clock.hpp"
#include "platform/storage.hpp"

namespace core {

struct Card {
    bool present;
    std::expected<Library, LibraryError> library;
};

using Loader = std::function<Card()>;

enum class Message : std::uint8_t {
    Starting,
    NoCard,
    NoLibrary,
    PoweringOff,
};

struct MainMenuScreen {
    int focus = 0;
};

struct ListScreen {
    Kind kind;
    std::optional<Kind> parent;
    std::uint16_t parent_index = 0;
    bool all_songs = false;
    std::uint16_t focus = 0;
    std::uint16_t top = 0;
    bool scrolling = false;
    std::uint16_t repeats = 0;
};

[[nodiscard]] inline ListScreen list_screen(Kind kind, std::optional<Kind> parent = std::nullopt, std::uint16_t parent_index = 0, bool all_songs = false)
{
    ListScreen screen{kind, parent, parent_index, all_songs, 0, 0, false, 0};
    return screen;
}

struct DetailsScreen {
    Kind kind;
    std::uint16_t index;
};

struct LetterScreen {
    Kind kind;
    std::size_t letter;
};

struct NowPlayingScreen {
    bool seeking = false;
    std::uint16_t repeats = 0;
};

struct QueueScreen {
    std::uint16_t focus = 0;
    std::uint16_t top = 0;
};

struct MenuTarget {
    Kind kind = Kind::Song;
    std::uint16_t index = 0;
    std::optional<std::size_t> queued;
    std::optional<Kind> list;
    std::size_t setting = 1;
    std::string device;
    bool item = false;
};

struct SettingsScreen {
    std::size_t focus = 0;
};

struct ChoiceScreen {
    bool brightness;
    std::size_t focus;
};

struct InfoScreen {
    bool about;
};

struct BluetoothScreen {
    std::size_t focus = 0;
    bool scanning = false;
};

struct ConnectScreen {
    std::string name;
    std::uint32_t from_ms;
    bool failed;
};

using AppScreen = std::variant<MainMenuScreen, ListScreen, DetailsScreen, LetterScreen, NowPlayingScreen, QueueScreen, SettingsScreen, ChoiceScreen, InfoScreen, BluetoothScreen, ConnectScreen>;

class App {
public:
    static constexpr std::uint32_t overlay_ms = 1500;
    static constexpr std::size_t main_rows = 6;
    static constexpr std::uint16_t fast_after_repeats = 16;
    static constexpr std::uint16_t fast_step = 3;
    static constexpr std::size_t letter_columns = 7;
    static constexpr std::uint16_t seek_faster_after = 24;
    static constexpr std::int32_t seek_step_ms = 1250;
    static constexpr std::int32_t fast_seek_step_ms = 3750;

    App(Player& player, const platform::Clock& clock, platform::Storage& storage, platform::Bluetooth& bluetooth, Loader loader)
        : player_{player}
        , clock_{clock}
        , storage_{storage}
        , bluetooth_{bluetooth}
        , loader_{std::move(loader)}
    {
    }

    void load()
    {
        Card card = loader_();
        last_key_ms_ = clock_.now_ms();
        last_connected_ = bluetooth_.connected();
        status_.device = last_connected_.value_or(std::string{});
        status_.connected = last_connected_.has_value();
        player_.set_headphones(status_.connected);
        if (!card.present) {
            message_ = Message::NoCard;
            return;
        }
        if (!card.library) {
            message_ = Message::NoLibrary;
            return;
        }
        library_.emplace(*card.library);
        message_.reset();
        nav_.home();
        std::get<MainMenuScreen>(nav_.top()).focus = 0;
        load_settings();
    }

    void tick()
    {
        if (player_.tick() == Notice::SleepEnded) {
            show("Sleep timer ended", Icon::Moon);
            power_off_at_ = clock_.now_ms() + overlay_ms;
        }
        if (player_.take_headphone_volume_change()) {
            volume_until_ = clock_.now_ms() + overlay_ms;
        }
        clamp_queue();
        if (library_) {
            sync_bluetooth();
            check_connecting();
            save_settled_settings();
        }
        if (power_off_at_ && clock_.now_ms() >= *power_off_at_) {
            power_off_at_.reset();
            power_off();
            return;
        }
        const std::uint32_t screen_off_ms = screen_off_times[screen_off_];
        if (!off_ && !message_ && screen_off_ms != 0 && clock_.now_ms() - last_key_ms_ >= screen_off_ms) {
            off_ = true;
        }
    }

    void set_battery(std::uint8_t percent)
    {
        status_.battery = percent;
        if (percent <= 5 && !warned_5_) {
            warned_5_ = warned_10_ = true;
            show("Battery low: 5%", Icon::Power);
        }
        else if (percent <= 10 && !warned_10_) {
            warned_10_ = true;
            show("Battery low: 10%", Icon::Power);
        }
    }

    [[nodiscard]] std::uint8_t brightness() const
    {
        if (off_ && !message_) {
            return 0;
        }
        return brightness_levels[brightness_];
    }

    [[nodiscard]] bool powered_off() const
    {
        return powered_off_;
    }

    void handle(KeyEvent event)
    {
        if (powered_off_) {
            return;
        }
        clamp_queue();
        last_key_ms_ = clock_.now_ms();
        dispatch(route(screen_kind(), event));
    }

    [[nodiscard]] View view() const
    {
        View view;
        view.status = status_;
        if (off_ && !message_) {
            view.layout = Layout::Off;
            return view;
        }
        if (message_) {
            view.layout = Layout::Message;
            view.empty = message_empty(*message_);
            return view;
        }
        view.tint = tint_of(std::nullopt);
        if (menu_) {
            describe_menu(view);
        }
        else {
            std::visit([&](const auto& screen) { describe(screen, view); }, nav_.top());
        }
        if (clock_.now_ms() < volume_until_) {
            view.volume = player_.volume();
        }
        if (clock_.now_ms() < toast_until_) {
            view.toast = toast_;
            view.toast_icon = toast_icon_;
        }
        return view;
    }

private:
    struct Rows {
        List list;
        bool all_songs_row;
        RowSize size;
        RowLook look;

        [[nodiscard]] std::uint16_t count() const
        {
            return static_cast<std::uint16_t>(list.size() + (all_songs_row ? 1 : 0));
        }
    };

    [[nodiscard]] Screen screen_kind() const
    {
        if (message_) {
            return Screen::Message;
        }
        if (off_) {
            return Screen::ScreenOff;
        }
        if (menu_) {
            return Screen::MenuPage;
        }
        if (std::holds_alternative<NowPlayingScreen>(nav_.top())) {
            return Screen::NowPlaying;
        }
        if (std::holds_alternative<LetterScreen>(nav_.top())) {
            return Screen::LetterJump;
        }
        return Screen::Browsing;
    }

    void dispatch(Command command)
    {
        if (message_) {
            if (command == Command::Activate && message_ != Message::PoweringOff) {
                load();
            }
            else if (command == Command::PowerOff) {
                power_off();
            }
            return;
        }
        if (menu_ && handle_menu(command)) {
            return;
        }
        if (!std::holds_alternative<ListScreen>(nav_.top())) {
            if (command == Command::FastScrollUp) {
                command = Command::RowUp;
            }
            else if (command == Command::FastScrollDown) {
                command = Command::RowDown;
            }
        }
        switch (command) {
        case Command::OpenContextMenu:
            open_menu();
            return;
        case Command::ToggleScreen:
            off_ = !off_;
            return;
        case Command::PowerOff:
            power_off();
            return;
        case Command::VolumeUp:
        case Command::VolumeDown:
            player_.step_volume(command == Command::VolumeUp ? 1 : -1);
            volume_until_ = clock_.now_ms() + overlay_ms;
            return;
        case Command::MainMenu:
            menu_.reset();
            if (std::holds_alternative<ConnectScreen>(nav_.top())) {
                bluetooth_.cancel();
            }
            if (const BluetoothScreen* screen = std::get_if<BluetoothScreen>(&nav_.top()); screen && screen->scanning) {
                bluetooth_.scan(false);
            }
            nav_.home();
            return;
        case Command::Back:
            if (std::holds_alternative<ConnectScreen>(nav_.top())) {
                bluetooth_.cancel();
            }
            if (BluetoothScreen* screen = std::get_if<BluetoothScreen>(&nav_.top()); screen && screen->scanning) {
                screen->scanning = false;
                bluetooth_.scan(false);
                screen->focus = std::min(screen->focus, device_rows(*screen).size());
                return;
            }
            nav_.back();
            return;
        case Command::PlayPause:
            player_.toggle();
            return;
        case Command::NextTrack:
            player_.next();
            return;
        case Command::PreviousTrack:
            player_.previous();
            return;
        default:
            break;
        }
        std::visit([&](auto& screen) { act(screen, command); }, nav_.top());
    }

    void power_off()
    {
        if (player_.state() == PlayState::Playing) {
            player_.toggle();
        }
        if (library_) {
            save_settings();
        }
        message_ = Message::PoweringOff;
        off_ = false;
        powered_off_ = true;
    }

    void act(MainMenuScreen& screen, Command command)
    {
        const int first = player_.state() == PlayState::Stopped ? 0 : -1;
        switch (command) {
        case Command::RowUp:
            screen.focus = std::max(first, screen.focus - 1);
            break;
        case Command::RowDown:
            screen.focus = std::min(static_cast<int>(main_rows) - 1, screen.focus + 1);
            break;
        case Command::Activate:
            if (screen.focus < 0) {
                nav_.push(NowPlayingScreen{});
            }
            else if (screen.focus < 5) {
                nav_.push(list_screen(main_kinds[static_cast<std::size_t>(screen.focus)]));
            }
            else {
                nav_.push(SettingsScreen{});
            }
            break;
        default:
            break;
        }
    }

    void act(ListScreen& screen, Command command)
    {
        const Rows rows = rows_of(screen);
        const std::uint16_t count = rows.count();
        const auto move = [&](int steps) {
            const int target = std::clamp(static_cast<int>(screen.focus) + steps, 0, std::max(0, count - 1));
            screen.focus = static_cast<std::uint16_t>(target);
        };
        switch (command) {
        case Command::RowUp:
            move(-1);
            break;
        case Command::RowDown:
            move(1);
            break;
        case Command::FastScrollUp:
        case Command::FastScrollDown: {
            const int step = screen.repeats >= fast_after_repeats ? fast_step : 1;
            move(command == Command::FastScrollUp ? -step : step);
            screen.scrolling = true;
            ++screen.repeats;
            break;
        }
        case Command::FastScrollEnd:
            screen.scrolling = false;
            screen.repeats = 0;
            break;
        case Command::Activate:
            if (count > 0) {
                activate(screen, rows);
                return;
            }
            break;
        case Command::OpenDetails:
            if (count > 0) {
                const auto [kind, index] = subject_at(screen, rows);
                nav_.push(DetailsScreen{kind, index});
                return;
            }
            break;
        case Command::OpenLetterJump:
            if (letter_jump_allowed(screen) && count > 0) {
                const std::size_t letter = library_->letters(screen.kind).letter_at(screen.focus);
                nav_.push(LetterScreen{screen.kind, letter});
                return;
            }
            break;
        default:
            break;
        }
        keep_in_view(screen, visible_rows(rows.size));
    }

    void act(DetailsScreen&, Command)
    {
    }

    void act(LetterScreen& screen, Command command)
    {
        const int letter = static_cast<int>(screen.letter);
        const int last = static_cast<int>(Letters::hash);
        switch (command) {
        case Command::LetterLeft:
            screen.letter = static_cast<std::size_t>(std::max(0, letter - 1));
            break;
        case Command::LetterRight:
            screen.letter = static_cast<std::size_t>(std::min(last, letter + 1));
            break;
        case Command::LetterUp:
            screen.letter = static_cast<std::size_t>(std::max(0, letter - static_cast<int>(letter_columns)));
            break;
        case Command::LetterDown:
            screen.letter = static_cast<std::size_t>(std::min(last, letter + static_cast<int>(letter_columns)));
            break;
        case Command::Activate:
            if (const std::optional<std::uint16_t> first = library_->letters(screen.kind).first(screen.letter)) {
                nav_.back();
                ListScreen& list = std::get<ListScreen>(nav_.top());
                list.focus = *first;
                keep_in_view(list, visible_rows(RowSize::Large));
            }
            break;
        default:
            break;
        }
    }

    void act(NowPlayingScreen& screen, Command command)
    {
        switch (command) {
        case Command::SeekBack:
        case Command::SeekForward: {
            const std::int32_t step = screen.repeats >= seek_faster_after ? fast_seek_step_ms : seek_step_ms;
            player_.seek_by(command == Command::SeekBack ? -step : step);
            screen.seeking = true;
            ++screen.repeats;
            break;
        }
        case Command::SeekEnd:
            screen.seeking = false;
            screen.repeats = 0;
            break;
        default:
            break;
        }
    }

    void show(std::string message, std::optional<Icon> icon = std::nullopt)
    {
        toast_ = std::move(message);
        toast_icon_ = icon;
        toast_until_ = clock_.now_ms() + overlay_ms;
        off_ = false;
        last_key_ms_ = clock_.now_ms();
    }

    void activate(ListScreen& screen, const Rows& rows)
    {
        if (rows.all_songs_row && screen.focus == 0) {
            nav_.push(list_screen(Kind::Song, Kind::Artist, screen.parent_index, true));
            return;
        }
        const std::uint16_t position = static_cast<std::uint16_t>(screen.focus - (rows.all_songs_row ? 1 : 0));
        if (rows.list.kind() == Kind::Song) {
            start(rows.list, position, list_title(screen));
            return;
        }
        const std::uint16_t index = rows.list.index(*library_, position);
        const Kind children = rows.list.kind() == Kind::Artist ? Kind::Album : Kind::Song;
        nav_.push(list_screen(children, rows.list.kind(), index));
    }

    [[nodiscard]] std::pair<Kind, std::uint16_t> subject_at(const ListScreen& screen, const Rows& rows) const
    {
        if (rows.all_songs_row && screen.focus == 0) {
            return {Kind::Artist, screen.parent_index};
        }
        const std::uint16_t position = static_cast<std::uint16_t>(screen.focus - (rows.all_songs_row ? 1 : 0));
        return {rows.list.kind(), rows.list.index(*library_, position)};
    }

    [[nodiscard]] bool letter_jump_allowed(const ListScreen& screen) const
    {
        return !screen.parent && screen.kind != Kind::Playlist && sorts_.get(screen.kind) == Sort::AZ;
    }

    void start(const List& list, std::uint16_t position, std::string source)
    {
        std::vector<TrackId> tracks;
        tracks.reserve(list.size());
        for (std::uint16_t i = 0; i < list.size(); ++i) {
            tracks.push_back(list.index(*library_, i));
        }
        start_tracks(std::move(tracks), position, std::move(source));
    }

    void start_tracks(std::vector<TrackId> tracks, std::size_t position, std::string source)
    {
        if (!status_.connected) {
            show("Connect headphones to play", Icon::Bluetooth);
            return;
        }
        if (tracks.empty()) {
            return;
        }
        player_.start(std::move(tracks), position);
        source_ = std::move(source);
        nav_.push(NowPlayingScreen{});
    }

    [[nodiscard]] std::string list_title(const ListScreen& screen) const
    {
        if (screen.parent) {
            return group_name(*screen.parent, screen.parent_index);
        }
        return main_titles[static_cast<std::size_t>(std::ranges::find(main_kinds, screen.kind) - main_kinds.begin())];
    }

    [[nodiscard]] std::vector<TrackId> songs_of(Kind kind, std::uint16_t index) const
    {
        if (kind == Kind::Song) {
            return {index};
        }
        const Group group = library_->group(kind, index);
        std::vector<TrackId> tracks;
        for (std::uint16_t i = 0; i < group.songs.count; ++i) {
            tracks.push_back(library_->entry(group.songs, i));
        }
        return tracks;
    }

    [[nodiscard]] std::vector<TrackId> all_songs() const
    {
        const List list = List::all(*library_, Kind::Song, sorts_.get(Kind::Song));
        std::vector<TrackId> tracks;
        for (std::uint16_t i = 0; i < list.size(); ++i) {
            tracks.push_back(list.index(*library_, i));
        }
        return tracks;
    }

    bool handle_menu(Command command)
    {
        switch (command) {
        case Command::RowUp:
        case Command::RowDown:
        case Command::Activate:
        case Command::Back:
        case Command::CloseMenu:
            break;
        default:
            return false;
        }
        const MenuResult result = menu_->handle(command);
        if (result.state == MenuState::Closed) {
            menu_.reset();
            if (result.action) {
                run(*result.action, result.value);
            }
        }
        return true;
    }

    void open_menu()
    {
        target_ = MenuTarget{};
        std::optional<Subject> subject = std::visit([&](const auto& screen) { return subject_of(screen); }, nav_.top());
        if (subject) {
            menu_.emplace(std::move(*subject), PlayerGroup{player_.queue().repeat(), player_.sleep()});
        }
    }

    [[nodiscard]] Subject item_subject(Kind kind, std::uint16_t index)
    {
        target_.kind = kind;
        target_.index = index;
        target_.item = true;
        if (kind == Kind::Song) {
            const Track track = library_->track(index);
            return Subject{Topic::Song, library_->text(track.title), {}, Sort::AZ, track.album != no_index};
        }
        constexpr std::array<Topic, 5> topics{Topic::Song, Topic::Album, Topic::Artist, Topic::Genre, Topic::Playlist};
        return Subject{topics[static_cast<std::size_t>(kind)], group_name(kind, index), {}, Sort::AZ, true};
    }

    [[nodiscard]] std::optional<Subject> playing_subject()
    {
        const std::optional<TrackId> current = player_.queue().current();
        if (!current) {
            return std::nullopt;
        }
        Subject subject = item_subject(Kind::Song, static_cast<std::uint16_t>(*current));
        subject.topic = Topic::PlayingSong;
        return subject;
    }

    [[nodiscard]] std::optional<Subject> subject_of(const MainMenuScreen& screen)
    {
        if (screen.focus < 0) {
            return playing_subject();
        }
        if (screen.focus >= 5) {
            return Subject{Topic::SettingsList, "Settings", {}, Sort::AZ, true};
        }
        const Kind kind = main_kinds[static_cast<std::size_t>(screen.focus)];
        constexpr std::array<Topic, 5> topics{Topic::SongsList, Topic::AlbumsList, Topic::ArtistsList, Topic::GenresList, Topic::PlaylistsList};
        constexpr std::array<const char*, 5> nouns{"songs", "albums", "artists", "genres", "playlists"};
        const std::size_t at = static_cast<std::size_t>(kind);
        target_.list = kind;
        return Subject{topics[at], main_titles[static_cast<std::size_t>(screen.focus)], std::format("{} {}", library_->count(kind), nouns[at]), sorts_.get(kind), true};
    }

    [[nodiscard]] std::optional<Subject> subject_of(const ListScreen& screen)
    {
        const Rows rows = rows_of(screen);
        if (rows.count() == 0) {
            return Subject{Topic::PlaylistsList, list_title(screen), {}, Sort::AZ, true};
        }
        const auto [kind, index] = subject_at(screen, rows);
        return item_subject(kind, index);
    }

    [[nodiscard]] std::optional<Subject> subject_of(const DetailsScreen& screen)
    {
        return item_subject(screen.kind, screen.index);
    }

    [[nodiscard]] std::optional<Subject> subject_of(const LetterScreen&)
    {
        return Subject{Topic::LetterJump, "Jump to letter", {}, Sort::AZ, true};
    }

    [[nodiscard]] std::optional<Subject> subject_of(const NowPlayingScreen&)
    {
        return playing_subject();
    }

    [[nodiscard]] std::optional<Subject> subject_of(const QueueScreen& screen)
    {
        if (screen.focus == 0) {
            return playing_subject();
        }
        const std::size_t queued = screen.focus - 1;
        Subject subject = item_subject(Kind::Song, static_cast<std::uint16_t>(player_.queue().upcoming()[queued].track));
        subject.topic = Topic::QueuedSong;
        subject.detail = std::format("{} after this one", songs_text(static_cast<std::uint16_t>(player_.queue().upcoming().size())));
        target_.queued = queued;
        return subject;
    }

    void run(Action action, std::uint8_t value)
    {
        switch (action) {
        case Action::Repeat:
            player_.queue().set_repeat(static_cast<Repeat>(value));
            break;
        case Action::SleepTimer:
            player_.set_sleep(static_cast<Sleep>(value));
            break;
        case Action::Sort:
            if (target_.list) {
                sorts_.set(*target_.list, static_cast<Sort>(value));
                save_settings();
            }
            break;
        case Action::PlayNext:
        case Action::AddToQueue:
            enqueue(action, songs_of(target_.kind, target_.index));
            break;
        case Action::Play:
        case Action::PlayAll:
            if (target_.list) {
                start_tracks(all_songs(), 0, main_titles[0]);
            }
            else {
                start_tracks(songs_of(target_.kind, target_.index), 0, group_name(target_.kind, target_.index));
            }
            break;
        case Action::GoToAlbum:
        case Action::GoToArtist:
            go_to(action == Action::GoToAlbum ? Kind::Album : Kind::Artist);
            break;
        case Action::Details:
            nav_.push(DetailsScreen{Kind::Song, target_.index});
            break;
        case Action::ShowQueue:
            nav_.push(QueueScreen{});
            break;
        case Action::RemoveFromQueue:
            remove_target();
            clamp_queue();
            break;
        case Action::ResetSetting:
        case Action::Connect:
        case Action::Disconnect:
        case Action::ForgetDevice:
            run_device(action);
            break;
        case Action::ClearQueue:
            player_.queue().clear();
            if (QueueScreen* queue = std::get_if<QueueScreen>(&nav_.top())) {
                *queue = QueueScreen{};
            }
            break;
        default:
            break;
        }
    }

    void enqueue(Action action, std::vector<TrackId> tracks)
    {
        if (tracks.empty()) {
            return;
        }
        if (player_.state() == PlayState::Stopped) {
            if (!status_.connected) {
                show("Connect headphones to play", Icon::Bluetooth);
                return;
            }
            player_.start(std::move(tracks), 0);
            source_ = target_.kind == Kind::Song ? track_title(target_.index) : group_name(target_.kind, target_.index);
        }
        else if (action == Action::PlayNext) {
            for (auto track = tracks.rbegin(); track != tracks.rend(); ++track) {
                player_.queue().play_next(*track);
            }
        }
        else {
            for (const TrackId track : tracks) {
                player_.queue().add_to_queue(track);
            }
        }
        show("Added to queue", Icon::QueueAdd);
    }

    void go_to(Kind kind)
    {
        std::uint16_t index = no_index;
        if (target_.kind == Kind::Song) {
            const Track track = library_->track(target_.index);
            index = kind == Kind::Album ? track.album : track.artist;
        }
        else if (target_.kind == Kind::Album && kind == Kind::Artist) {
            index = library_->group(Kind::Album, target_.index).artist;
        }
        if (index != no_index) {
            nav_.push(list_screen(kind == Kind::Album ? Kind::Song : Kind::Album, kind, index));
        }
    }

    void clamp_queue()
    {
        if (QueueScreen* screen = std::get_if<QueueScreen>(&nav_.top())) {
            screen->focus = static_cast<std::uint16_t>(std::min<std::size_t>(screen->focus, player_.queue().upcoming().size()));
        }
    }

    void remove_target()
    {
        const auto& upcoming = player_.queue().upcoming();
        if (!target_.queued) {
            return;
        }
        if (*target_.queued < upcoming.size() && upcoming[*target_.queued].track == target_.index) {
            player_.queue().remove(*target_.queued);
            return;
        }
        const auto found = std::ranges::find_if(upcoming, [this](const QueueEntry& entry) { return entry.track == target_.index; });
        if (found != upcoming.end()) {
            player_.queue().remove(static_cast<std::size_t>(found - upcoming.begin()));
        }
    }

    [[nodiscard]] std::size_t queue_hand_count() const
    {
        std::size_t hand = 0;
        const auto& upcoming = player_.queue().upcoming();
        while (hand < upcoming.size() && upcoming[hand].by_hand) {
            ++hand;
        }
        return hand;
    }

    [[nodiscard]] std::size_t queue_display(std::size_t focus) const
    {
        const std::size_t hand = queue_hand_count();
        return focus > hand ? focus + 1 : focus;
    }

    void act(QueueScreen& screen, Command command)
    {
        const std::size_t count = 1 + player_.queue().upcoming().size();
        switch (command) {
        case Command::RowUp:
            if (screen.focus > 0) {
                --screen.focus;
            }
            break;
        case Command::RowDown:
            if (std::size_t{screen.focus} + 1 < count) {
                ++screen.focus;
            }
            break;
        case Command::Activate:
            if (screen.focus > 0) {
                player_.play_from(screen.focus - 1);
                nav_.back();
                if (!std::holds_alternative<NowPlayingScreen>(nav_.top())) {
                    nav_.push(NowPlayingScreen{});
                }
                return;
            }
            break;
        default:
            break;
        }
        const std::size_t display = queue_display(screen.focus);
        const std::size_t full = visible_rows(RowSize::Large);
        if (display < screen.top) {
            screen.top = static_cast<std::uint16_t>(display);
        }
        else if (display >= screen.top + full) {
            screen.top = static_cast<std::uint16_t>(display - full + 1);
        }
    }

    void describe(const QueueScreen& screen, View& view) const
    {
        view.layout = Layout::List;
        view.size = RowSize::Large;
        view.title = "Queue";
        const auto& upcoming = player_.queue().upcoming();
        const std::size_t count = 1 + upcoming.size();
        view.position = std::format("{} / {}", screen.focus + 1, count);
        const std::size_t hand = queue_hand_count();
        const bool label = hand < upcoming.size();
        const std::size_t display_count = count + (label ? 1 : 0);
        const auto song_row = [&](TrackId track, std::string detail) {
            ViewRow row;
            row.title = track_title(track);
            row.detail = std::move(detail);
            row.cover = library_->track_cover(static_cast<std::uint16_t>(track));
            return row;
        };
        const std::size_t shown = visible_rows(RowSize::Large) + 1;
        for (std::size_t d = screen.top; d < display_count && d < screen.top + shown; ++d) {
            if (d == 0) {
                view.rows.push_back(song_row(*player_.queue().current(), "Playing now"));
            }
            else if (d <= hand) {
                view.rows.push_back(song_row(upcoming[d - 1].track, "Queued"));
            }
            else if (d == hand + 1) {
                ViewRow row;
                row.look = RowLook::Label;
                row.title = "Next from " + source_;
                view.rows.push_back(std::move(row));
            }
            else {
                const TrackId track = upcoming[d - 2].track;
                const Track record = library_->track(static_cast<std::uint16_t>(track));
                view.rows.push_back(song_row(track, record.artist == no_index ? std::string{} : group_name(Kind::Artist, record.artist)));
            }
        }
        view.focus = queue_display(screen.focus) - screen.top;
        focus_tint(view);
        if (upcoming.empty()) {
            view.empty = Empty{"Nothing is next", "", Icon::Queue};
        }
    }

    static constexpr std::array<std::uint8_t, 5> brightness_levels{20, 40, 60, 80, 100};
    static constexpr std::array<std::uint32_t, 5> screen_off_times{15'000, 30'000, 60'000, 120'000, 0};
    static constexpr std::array<const char*, 5> screen_off_names{"15 s", "30 s", "1 minute", "2 minutes", "Never"};
    static constexpr std::array<const char*, 5> settings_titles{"Bluetooth", "Brightness", "Screen off", "Library", "About"};
    static constexpr std::size_t default_brightness = 2;
    static constexpr std::size_t default_screen_off = 1;
    static constexpr std::uint32_t connect_timeout_ms = 15'000;
    static constexpr const char* settings_file = "SETTINGS";
    static constexpr std::uint32_t settle_ms = 5000;
    using Settings = std::array<std::uint8_t, 8>;

    void load_settings()
    {
        if (const auto stored = storage_.read(settings_file); stored && stored->size() == Settings{}.size()) {
            apply_settings(*stored);
        }
        saved_ = current_settings();
        seen_ = saved_;
    }

    void apply_settings(const std::vector<std::uint8_t>& data)
    {
        brightness_ = std::min<std::size_t>(data[0], brightness_levels.size() - 1);
        screen_off_ = std::min<std::size_t>(data[1], screen_off_times.size() - 1);
        for (std::size_t i = 0; i < 4; ++i) {
            const auto sort = static_cast<Sort>(std::min<std::uint8_t>(data[2 + i], static_cast<std::uint8_t>(Sort::Most)));
            const Kind kind = static_cast<Kind>(i);
            if (std::ranges::find(sort_choices(kind), sort) != sort_choices(kind).end()) {
                sorts_.set(kind, sort);
            }
        }
        player_.set_volume(data[6]);
        player_.queue().set_repeat(static_cast<Repeat>(std::min<std::uint8_t>(data[7], static_cast<std::uint8_t>(Repeat::Shuffle))));
    }

    [[nodiscard]] Settings current_settings() const
    {
        Settings data{static_cast<std::uint8_t>(brightness_), static_cast<std::uint8_t>(screen_off_)};
        for (std::size_t i = 0; i < 4; ++i) {
            data[2 + i] = static_cast<std::uint8_t>(sorts_.get(static_cast<Kind>(i)));
        }
        data[6] = player_.volume();
        data[7] = static_cast<std::uint8_t>(player_.queue().repeat());
        return data;
    }

    bool save_settings()
    {
        const Settings data = current_settings();
        if (data == saved_) {
            return true;
        }
        if (!storage_.write(settings_file, data)) {
            return false;
        }
        saved_ = data;
        return true;
    }

    void save_settled_settings()
    {
        const Settings data = current_settings();
        if (data != seen_) {
            seen_ = data;
            seen_at_ms_ = clock_.now_ms();
        }
        else if (clock_.now_ms() - seen_at_ms_ >= settle_ms && !save_settings()) {
            seen_at_ms_ = clock_.now_ms();
        }
    }

    void sync_bluetooth()
    {
        const std::optional<std::string> connected = bluetooth_.connected();
        if (connected == last_connected_) {
            return;
        }
        last_connected_ = connected;
        status_.device = connected.value_or(std::string{});
        const bool switching = std::holds_alternative<ConnectScreen>(nav_.top());
        status_.connected = connected.has_value();
        player_.set_headphones(connected.has_value());
        if (!connected && !switching) {
            show("Headphones disconnected", Icon::Bluetooth);
        }
        if (ConnectScreen* screen = std::get_if<ConnectScreen>(&nav_.top()); screen && connected == screen->name) {
            nav_.back();
        }
    }

    void check_connecting()
    {
        ConnectScreen* screen = std::get_if<ConnectScreen>(&nav_.top());
        if (screen && !screen->failed && clock_.now_ms() - screen->from_ms >= connect_timeout_ms) {
            bluetooth_.cancel();
            screen->failed = true;
        }
    }

    void connect(const std::string& name)
    {
        bluetooth_.scan(false);
        bluetooth_.connect(name);
        nav_.push(ConnectScreen{name, clock_.now_ms(), false});
    }

    [[nodiscard]] std::vector<std::string> device_rows(const BluetoothScreen& screen) const
    {
        std::vector<std::string> rows = bluetooth_.paired();
        if (screen.scanning) {
            for (const std::string& name : bluetooth_.found()) {
                rows.push_back(name);
            }
        }
        return rows;
    }

    void act(SettingsScreen& screen, Command command)
    {
        switch (command) {
        case Command::RowUp:
            screen.focus = screen.focus > 0 ? screen.focus - 1 : 0;
            break;
        case Command::RowDown:
            screen.focus = std::min(settings_titles.size() - 1, screen.focus + 1);
            break;
        case Command::Activate:
            if (screen.focus == 0) {
                nav_.push(BluetoothScreen{});
            }
            else if (screen.focus == 1) {
                nav_.push(ChoiceScreen{true, brightness_});
            }
            else if (screen.focus == 2) {
                nav_.push(ChoiceScreen{false, screen_off_});
            }
            else {
                nav_.push(InfoScreen{screen.focus == 4});
            }
            break;
        default:
            break;
        }
    }

    void act(ChoiceScreen& screen, Command command)
    {
        const std::size_t count = screen.brightness ? brightness_levels.size() : screen_off_times.size();
        switch (command) {
        case Command::RowUp:
            screen.focus = screen.focus > 0 ? screen.focus - 1 : 0;
            break;
        case Command::RowDown:
            screen.focus = std::min(count - 1, screen.focus + 1);
            break;
        case Command::Activate:
            if (screen.brightness) {
                brightness_ = screen.focus;
            }
            else {
                screen_off_ = screen.focus;
            }
            save_settings();
            nav_.back();
            return;
        default:
            break;
        }
    }

    void act(InfoScreen&, Command)
    {
    }

    void act(BluetoothScreen& screen, Command command)
    {
        const std::vector<std::string> rows = device_rows(screen);
        const std::size_t count = rows.size() + (screen.scanning ? 0 : 1);
        screen.focus = std::min(screen.focus, count > 0 ? count - 1 : 0);
        switch (command) {
        case Command::RowUp:
            screen.focus = screen.focus > 0 ? screen.focus - 1 : 0;
            break;
        case Command::RowDown:
            screen.focus = std::min(count > 0 ? count - 1 : 0, screen.focus + 1);
            break;
        case Command::Activate:
            if (screen.focus < rows.size()) {
                if (bluetooth_.connected() != rows[screen.focus]) {
                    screen.scanning = false;
                    connect(rows[screen.focus]);
                }
            }
            else if (!screen.scanning) {
                screen.scanning = true;
                bluetooth_.scan(true);
            }
            break;
        default:
            break;
        }
    }

    void act(ConnectScreen& screen, Command command)
    {
        if (command == Command::Activate && screen.failed) {
            screen.failed = false;
            screen.from_ms = clock_.now_ms();
            bluetooth_.connect(screen.name);
        }
    }

    [[nodiscard]] std::optional<Subject> subject_of(const SettingsScreen& screen)
    {
        if (screen.focus == 1 || screen.focus == 2) {
            return setting_subject(screen.focus);
        }
        return Subject{Topic::SettingsList, settings_titles[screen.focus], {}, Sort::AZ, true};
    }

    [[nodiscard]] std::optional<Subject> subject_of(const ChoiceScreen& screen)
    {
        return setting_subject(screen.brightness ? 1 : 2);
    }

    [[nodiscard]] Subject setting_subject(std::size_t setting)
    {
        target_.setting = setting;
        return Subject{setting == 1 ? Topic::Brightness : Topic::Setting, settings_titles[setting], setting_value(setting), Sort::AZ, true};
    }

    [[nodiscard]] std::optional<Subject> subject_of(const InfoScreen&)
    {
        return Subject{Topic::SettingsList, "Settings", {}, Sort::AZ, true};
    }

    [[nodiscard]] std::optional<Subject> subject_of(const BluetoothScreen& screen)
    {
        const std::vector<std::string> rows = device_rows(screen);
        if (screen.focus >= rows.size()) {
            return Subject{Topic::SettingsList, "Bluetooth", {}, Sort::AZ, true};
        }
        target_.device = rows[screen.focus];
        const bool connected = bluetooth_.connected() == rows[screen.focus];
        const bool paired = screen.focus < bluetooth_.paired().size();
        const Topic topic = connected ? Topic::ConnectedDevice : (paired ? Topic::PairedDevice : Topic::NewDevice);
        return Subject{topic, rows[screen.focus], {}, Sort::AZ, true};
    }

    [[nodiscard]] std::optional<Subject> subject_of(const ConnectScreen&)
    {
        return std::nullopt;
    }

    [[nodiscard]] std::string setting_value(std::size_t setting) const
    {
        if (setting == 1) {
            return std::format("{}%", brightness_levels[brightness_]);
        }
        return screen_off_names[screen_off_];
    }

    void run_device(Action action)
    {
        switch (action) {
        case Action::ResetSetting:
            if (target_.setting == 1) {
                brightness_ = default_brightness;
            }
            else {
                screen_off_ = default_screen_off;
            }
            save_settings();
            if (std::holds_alternative<ChoiceScreen>(nav_.top())) {
                nav_.back();
            }
            show(std::format("{} reset to {}", settings_titles[target_.setting], setting_value(target_.setting)));
            break;
        case Action::Connect:
            connect(target_.device);
            break;
        case Action::Disconnect:
            bluetooth_.disconnect();
            break;
        case Action::ForgetDevice:
            bluetooth_.forget(target_.device);
            if (BluetoothScreen* screen = std::get_if<BluetoothScreen>(&nav_.top())) {
                screen->focus = 0;
            }
            break;
        default:
            break;
        }
    }

    void describe(const SettingsScreen& screen, View& view) const
    {
        view.layout = Layout::List;
        view.size = RowSize::Medium;
        view.title = "Settings";
        const std::array<std::string, 5> values{
            status_.connected ? status_.device : std::string{"Off"},
            setting_value(1),
            setting_value(2),
            songs_text(library_->counts().tracks),
            std::string{},
        };
        for (std::size_t i = 0; i < settings_titles.size(); ++i) {
            ViewRow row;
            row.look = RowLook::Menu;
            row.title = settings_titles[i];
            row.trailing = values[i];
            row.chevron = true;
            view.rows.push_back(std::move(row));
        }
        view.focus = screen.focus;
    }

    void describe(const ChoiceScreen& screen, View& view) const
    {
        view.layout = Layout::List;
        view.size = RowSize::Medium;
        view.title = screen.brightness ? "Brightness" : "Screen off";
        const std::size_t count = screen.brightness ? brightness_levels.size() : screen_off_times.size();
        for (std::size_t i = 0; i < count; ++i) {
            ViewRow row;
            row.look = RowLook::Choice;
            row.title = screen.brightness ? std::format("{}%", brightness_levels[i]) : std::string{screen_off_names[i]};
            row.selected = i == (screen.brightness ? brightness_ : screen_off_);
            view.rows.push_back(std::move(row));
        }
        view.focus = screen.focus;
    }

    void describe(const InfoScreen& screen, View& view) const
    {
        view.layout = Layout::List;
        view.size = RowSize::Small;
        view.title = screen.about ? "About" : "Library";
        const auto add = [&view](std::string label, std::string value) {
            ViewRow row;
            row.look = RowLook::Details;
            row.title = std::move(label);
            row.detail = std::move(value);
            view.rows.push_back(std::move(row));
        };
        if (screen.about) {
            add("Version", "0.1");
            add("Battery", std::format("{}%", status_.battery));
            return;
        }
        const Counts counts = library_->counts();
        add("Songs", std::format("{}", counts.tracks));
        add("Artists", std::format("{}", counts.artists));
        add("Albums", std::format("{}", counts.albums));
        add("Genres", std::format("{}", counts.genres));
        add("Playlists", std::format("{}", counts.playlists));
    }

    void describe(const BluetoothScreen& screen, View& view) const
    {
        view.layout = Layout::List;
        view.size = RowSize::Large;
        view.title = "Bluetooth";
        const std::vector<std::string> rows = device_rows(screen);
        const std::size_t paired = bluetooth_.paired().size();
        for (std::size_t i = 0; i < rows.size(); ++i) {
            ViewRow row;
            row.look = RowLook::Device;
            row.icon = Icon::Bluetooth;
            row.title = rows[i];
            if (bluetooth_.connected() == rows[i]) {
                row.detail = "Connected";
            }
            else if (i >= paired) {
                row.detail = "New";
            }
            else {
                row.detail = "Paired";
            }
            view.rows.push_back(std::move(row));
        }
        ViewRow last;
        if (screen.scanning) {
            last.look = RowLook::Label;
            last.title = "Scanning…";
        }
        else {
            last.look = RowLook::Device;
            last.icon = Icon::Plus;
            last.title = "Scan for new devices";
        }
        view.rows.push_back(std::move(last));
        view.focus = screen.focus;
    }

    void describe(const ConnectScreen& screen, View& view) const
    {
        view.layout = Layout::Message;
        if (screen.failed) {
            view.empty = Empty{"Couldn't connect", "Check that the headphones are on and close by.", Icon::Bluetooth};
        }
        else {
            view.empty = Empty{"Connecting", screen.name, Icon::Bluetooth};
            view.status.device = "Connecting…";
            view.status.connected = true;
        }
    }

    void describe_menu(View& view) const
    {
        const MenuPage& page = menu_->page();
        view.layout = Layout::MenuPage;
        view.strip = Strip{page.title, page.subtitle, std::nullopt, std::nullopt, page.icon};
        if (target_.item) {
            view.strip->cover = cover_of(target_.kind, target_.index);
            view.strip->mosaic = mosaic_of(target_.kind, target_.index);
            view.tint = tint_of(view.strip->cover);
        }
        view.note = page.message;
        bool hints = false;
        for (const MenuRow& row : page.rows) {
            hints = hints || !row.hint.empty();
        }
        view.size = page.kind == PageKind::Choices && hints ? RowSize::Large : RowSize::Small;
        for (const MenuRow& item : page.rows) {
            ViewRow row;
            row.look = page.kind == PageKind::Choices ? RowLook::Choice : RowLook::Menu;
            row.title = item.label;
            row.trailing = item.value;
            row.detail = item.hint;
            row.selected = item.selected;
            row.chevron = page.kind == PageKind::Actions && !item.value.empty();
            view.rows.push_back(std::move(row));
        }
        view.focus = page.focus;
        if (page.kind == PageKind::Actions && page.rows.size() >= 2) {
            view.group_at = page.rows.size() - 2;
        }
    }

    [[nodiscard]] Rows rows_of(const ListScreen& screen) const
    {
        if (!screen.parent) {
            return {List::all(*library_, screen.kind, sorts_.get(screen.kind)), false, RowSize::Large, RowLook::Cover};
        }
        const Group group = library_->group(*screen.parent, screen.parent_index);
        switch (*screen.parent) {
        case Kind::Album:
            return {List::members(Kind::Song, group.songs, Style::Page), false, RowSize::Medium, RowLook::Track};
        case Kind::Artist:
            if (!screen.all_songs) {
                return {List::members(Kind::Album, group.albums, Style::Page), true, RowSize::Large, RowLook::Cover};
            }
            break;
        default:
            break;
        }
        return {List::members(Kind::Song, group.songs), false, RowSize::Large, RowLook::Cover};
    }

    static void keep_in_view(ListScreen& screen, std::uint16_t full)
    {
        if (screen.focus < screen.top) {
            screen.top = screen.focus;
        }
        else if (screen.focus >= screen.top + full) {
            screen.top = static_cast<std::uint16_t>(screen.focus - full + 1);
        }
    }

    [[nodiscard]] static std::uint16_t row_pixels(RowSize size)
    {
        constexpr std::array<std::uint16_t, 3> heights{30, 40, 48};
        return heights[static_cast<std::size_t>(size)];
    }

    [[nodiscard]] static std::uint16_t visible_rows(RowSize size)
    {
        return static_cast<std::uint16_t>(list_height / row_pixels(size));
    }

    [[nodiscard]] std::string group_name(Kind kind, std::uint16_t index) const
    {
        return library_->text(library_->group(kind, index).name);
    }

    [[nodiscard]] std::string track_title(TrackId track) const
    {
        return library_->text(library_->track(static_cast<std::uint16_t>(track)).title);
    }

    [[nodiscard]] static const char* kind_name(Kind kind)
    {
        constexpr std::array<const char*, 5> names{"Song", "Album", "Artist", "Genre", "Playlist"};
        return names[static_cast<std::size_t>(kind)];
    }

    [[nodiscard]] std::optional<std::uint16_t> cover_of(Kind kind, std::uint16_t index) const
    {
        if (kind == Kind::Song) {
            return library_->track_cover(index);
        }
        if (kind == Kind::Album) {
            return library_->album_cover(index);
        }
        return std::nullopt;
    }

    [[nodiscard]] static std::optional<Mosaic> mosaic_of(Kind kind, std::uint16_t index)
    {
        if (kind == Kind::Artist || kind == Kind::Playlist) {
            return Mosaic{kind, index};
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<std::uint16_t> playing_cover() const
    {
        const std::optional<TrackId> current = player_.queue().current();
        if (!current || player_.state() == PlayState::Stopped) {
            return std::nullopt;
        }
        return library_->track_cover(static_cast<std::uint16_t>(*current));
    }

    [[nodiscard]] Tinted tint_of(std::optional<std::uint16_t> cover) const
    {
        if (!cover) {
            cover = playing_cover();
        }
        return cover ? tinted(library_->tint(*cover)) : tinted(palette::neutral);
    }

    void focus_tint(View& view) const
    {
        if (view.focus && *view.focus < view.rows.size() && view.rows[*view.focus].cover) {
            view.tint = tint_of(view.rows[*view.focus].cover);
        }
    }

    void describe(const MainMenuScreen& screen, View& view) const
    {
        view.layout = Layout::MainMenu;
        view.size = RowSize::Small;
        const Counts counts = library_->counts();
        const std::array<std::uint16_t, 5> numbers{counts.tracks, counts.artists, counts.albums, counts.genres, counts.playlists};
        for (std::size_t i = 0; i < main_rows; ++i) {
            ViewRow row;
            row.look = RowLook::MainMenu;
            row.title = main_titles[i];
            row.trailing = i < numbers.size() ? std::format("{}", numbers[i]) : std::string{};
            view.rows.push_back(std::move(row));
        }
        if (const std::optional<TrackId> current = player_.queue().current(); current && player_.state() != PlayState::Stopped) {
            view.playing_strip = track_title(*current);
            view.playing_cover = playing_cover();
        }
        if (screen.focus < 0) {
            view.playing_strip_focused = true;
        }
        else {
            view.focus = static_cast<std::size_t>(screen.focus);
        }
    }

    void describe(const ListScreen& screen, View& view) const
    {
        const Rows rows = rows_of(screen);
        const std::uint16_t count = rows.count();
        view.size = rows.size;
        if (screen.parent) {
            view.layout = Layout::Page;
            const Group group = library_->group(*screen.parent, screen.parent_index);
            view.strip = Strip{library_->text(group.name), std::format("{}, {}", kind_name(*screen.parent), songs_text(group.songs.count)), cover_of(*screen.parent, screen.parent_index), std::nullopt, std::nullopt};
            view.strip->mosaic = mosaic_of(*screen.parent, screen.parent_index);
            if (*screen.parent == Kind::Genre) {
                view.strip->icon = Icon::Note;
            }
            view.tint = tint_of(view.strip->cover);
            if (*screen.parent == Kind::Playlist && count == 0) {
                view.strip->mosaic.reset();
                view.strip->icon = Icon::List;
                view.empty = Empty{"No songs yet", "Add songs to this playlist on your computer, then copy the library again.", Icon::Note};
            }
        }
        else {
            view.layout = Layout::List;
            view.title = main_titles[static_cast<std::size_t>(std::ranges::find(main_kinds, screen.kind) - main_kinds.begin())];
            view.position = count == 0 ? std::string{} : std::format("{} / {}", screen.focus + 1, count);
        }
        const std::uint16_t shown = static_cast<std::uint16_t>(visible_rows(rows.size) + 1);
        for (std::uint16_t i = screen.top; i < count && i < screen.top + shown; ++i) {
            ViewRow item;
            item.look = rows.look;
            if (rows.all_songs_row && i == 0) {
                item.title = "All songs";
                item.icon = Icon::List;
                item.detail = songs_text(library_->group(Kind::Artist, screen.parent_index).songs.count);
            }
            else {
                const auto position = static_cast<std::uint16_t>(i - (rows.all_songs_row ? 1 : 0));
                const Row row = core::row(*library_, rows.list, position);
                const std::uint16_t index = rows.list.index(*library_, position);
                item.cover = cover_of(rows.list.kind(), index);
                item.mosaic = mosaic_of(rows.list.kind(), index);
                if (rows.list.kind() == Kind::Genre) {
                    item.icon = Icon::Note;
                }
                item.title = row.title;
                item.detail = row.detail;
                item.number = row.number;
                item.trailing = row.trailing;
            }
            view.rows.push_back(std::move(item));
        }
        if (count > 0) {
            view.focus = static_cast<std::size_t>(screen.focus - screen.top);
        }
        focus_tint(view);
        if (screen.scrolling && letter_jump_allowed(screen)) {
            const std::size_t letter = library_->letters(screen.kind).letter_at(screen.focus);
            view.bubble = letter < Letters::hash ? static_cast<char>('A' + letter) : '#';
        }
    }

    void describe(const DetailsScreen& screen, View& view) const
    {
        view.layout = Layout::Page;
        view.size = RowSize::Small;
        const std::string title = screen.kind == Kind::Song ? track_title(screen.index) : group_name(screen.kind, screen.index);
        view.strip = Strip{title, std::string{kind_name(screen.kind)} + " details", cover_of(screen.kind, screen.index), std::nullopt, std::nullopt};
        if (screen.kind == Kind::Genre) {
            view.strip->icon = Icon::Note;
        }
        view.tint = tint_of(view.strip->cover);
        for (const Detail& detail : details(*library_, screen.kind, screen.index)) {
            ViewRow row;
            row.look = RowLook::Details;
            row.title = detail.label;
            row.detail = detail.value;
            view.rows.push_back(std::move(row));
        }
    }

    void describe(const LetterScreen& screen, View& view) const
    {
        view.layout = Layout::LetterJump;
        const Letters letters = library_->letters(screen.kind);
        LetterGridView& grid = view.letters;
        grid.list = main_titles[static_cast<std::size_t>(std::ranges::find(main_kinds, screen.kind) - main_kinds.begin())];
        grid.focus = screen.letter;
        for (std::size_t i = 0; i <= Letters::hash; ++i) {
            grid.enabled.push_back(letters.count(i) > 0);
        }
        const std::uint16_t count = letters.count(screen.letter);
        const List list = List::all(*library_, screen.kind, Sort::AZ);
        const std::string noun = screen.kind == Kind::Song ? songs_text(count) : std::format("{} {}", count, count == 1 ? "name" : "names");
        grid.count = noun;
        if (const std::optional<std::uint16_t> first = letters.first(screen.letter)) {
            for (std::uint16_t i = 0; i < 2 && i < count; ++i) {
                const auto position = static_cast<std::uint16_t>(*first + i);
                ViewRow row;
                row.title = core::row(*library_, list, position).title;
                row.cover = cover_of(screen.kind, list.index(*library_, position));
                grid.preview_rows.push_back(std::move(row));
            }
        }
    }

    void describe(const NowPlayingScreen& screen, View& view) const
    {
        view.layout = Layout::NowPlaying;
        const std::optional<TrackId> current = player_.queue().current();
        if (!current) {
            return;
        }
        const Track track = library_->track(static_cast<std::uint16_t>(*current));
        NowPlayingView& now = view.now_playing;
        now.title = library_->text(track.title);
        if (track.artist != no_index) {
            now.artist = group_name(Kind::Artist, track.artist);
        }
        if (track.genre != no_index) {
            now.genre = group_name(Kind::Genre, track.genre);
        }
        now.state = player_.state() == PlayState::Playing ? "Playing" : "Paused";
        now.position_ms = player_.position_ms();
        now.length_ms = track.length_ms;
        now.seeking = screen.seeking;
        constexpr std::array<const char*, 4> modes{"", "Repeat 1", "Repeat all", "Shuffle"};
        now.mode = modes[static_cast<std::size_t>(player_.queue().repeat())];
        now.cover = library_->track_cover(static_cast<std::uint16_t>(*current));
    }

    [[nodiscard]] static Empty message_empty(Message message)
    {
        switch (message) {
        case Message::Starting:
            return {"Loading library", "Reading songs from the card", Icon::Note};
        case Message::NoCard:
            return {"No memory card", "Insert the microSD card with your music.", Icon::Card};
        case Message::NoLibrary:
            return {"No library found", "Copy your music library to the card.", Icon::Note};
        case Message::PoweringOff:
            return {"Powering off", "", Icon::Power};
        }
        return {};
    }

    static constexpr std::int32_t list_height = 280 - 68;
    static constexpr std::array<const char*, 6> main_titles{"Songs", "Artists", "Albums", "Genres", "Playlists", "Settings"};
    static constexpr std::array<Kind, 5> main_kinds{Kind::Song, Kind::Artist, Kind::Album, Kind::Genre, Kind::Playlist};

    Player& player_;
    const platform::Clock& clock_;
    platform::Storage& storage_;
    platform::Bluetooth& bluetooth_;
    Loader loader_;
    std::optional<Library> library_;
    std::optional<Message> message_ = Message::Starting;
    Navigation<AppScreen> nav_{MainMenuScreen{}};
    Sorts sorts_;
    StatusView status_{"Connecting\u2026", 82, true};
    std::uint32_t volume_until_ = 0;
    std::uint32_t last_key_ms_ = 0;
    bool off_ = false;
    bool powered_off_ = false;
    std::string source_;
    Settings saved_{};
    Settings seen_{};
    std::uint32_t seen_at_ms_ = 0;
    std::optional<Menu> menu_;
    std::optional<std::uint32_t> power_off_at_;
    std::size_t brightness_ = default_brightness;
    std::size_t screen_off_ = default_screen_off;
    std::optional<std::string> last_connected_;
    MenuTarget target_;
    std::string toast_;
    std::optional<Icon> toast_icon_;
    std::uint32_t toast_until_ = 0;
    bool warned_10_ = false;
    bool warned_5_ = false;
};

}
