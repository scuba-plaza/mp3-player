#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "core/track_id.hpp"

namespace core {

enum class Repeat : std::uint8_t {
    Off,
    One,
    All,
    Shuffle,
};

struct QueueEntry {
    TrackId track;
    bool by_hand;
};

struct QueueState {
    std::optional<QueueEntry> current;
    std::vector<QueueEntry> upcoming;
    std::vector<TrackId> list;
    Repeat repeat = Repeat::Off;
};

using Random = std::function<std::size_t(std::size_t)>;

class Queue {
public:
    Queue()
        : random_{[engine = std::minstd_rand{std::random_device{}()}](std::size_t n) mutable {
            return std::uniform_int_distribution<std::size_t>{0, n - 1}(engine);
        }}
    {
    }

    explicit Queue(Random random)
        : random_{std::move(random)}
    {
    }

    void start(std::vector<TrackId> list, std::size_t index)
    {
        current_ = QueueEntry{list[index], false};
        history_.clear();
        upcoming_.clear();
        for (std::size_t i = index + 1; i < list.size(); ++i) {
            upcoming_.push_back({list[i], false});
        }
        list_ = std::move(list);
        if (repeat_ == Repeat::Shuffle) {
            shuffle_list_entries();
        }
    }

    void play_next(TrackId track)
    {
        upcoming_.insert(upcoming_.begin(), {track, true});
    }

    void add_to_queue(TrackId track)
    {
        upcoming_.insert(upcoming_.begin() + static_cast<std::ptrdiff_t>(hand_count()), {track, true});
    }

    void set_repeat(Repeat repeat)
    {
        repeat_ = repeat;
        if (repeat_ == Repeat::Shuffle) {
            shuffle_list_entries();
        }
    }

    [[nodiscard]] Repeat repeat() const
    {
        return repeat_;
    }

    bool skip()
    {
        if (upcoming_.empty() && (repeat_ == Repeat::All || repeat_ == Repeat::Shuffle)) {
            for (const TrackId track : list_) {
                upcoming_.push_back({track, false});
            }
            if (repeat_ == Repeat::Shuffle) {
                shuffle_list_entries();
            }
        }
        if (upcoming_.empty()) {
            return false;
        }
        if (current_) {
            remember(*current_);
        }
        current_ = upcoming_.front();
        upcoming_.erase(upcoming_.begin());
        return true;
    }

    bool previous()
    {
        if (history_.empty()) {
            return false;
        }
        QueueEntry back = *current_;
        back.by_hand = back.by_hand || (!upcoming_.empty() && upcoming_.front().by_hand);
        upcoming_.insert(upcoming_.begin(), back);
        current_ = history_.back();
        history_.pop_back();
        return true;
    }

    bool finish()
    {
        if (repeat_ == Repeat::One) {
            return current_.has_value();
        }
        return skip();
    }

    void play_from(std::size_t index)
    {
        if (index >= upcoming_.size()) {
            return;
        }
        if (current_) {
            remember(*current_);
        }
        current_ = upcoming_[index];
        upcoming_.erase(upcoming_.begin(), upcoming_.begin() + static_cast<std::ptrdiff_t>(index) + 1);
    }

    void remove(std::size_t index)
    {
        if (index >= upcoming_.size()) {
            return;
        }
        upcoming_.erase(upcoming_.begin() + static_cast<std::ptrdiff_t>(index));
    }

    void clear()
    {
        upcoming_.clear();
        list_.clear();
    }

    [[nodiscard]] QueueState state() const
    {
        return {current_, upcoming_, list_, repeat_};
    }

    void restore(QueueState state)
    {
        current_ = state.current;
        upcoming_ = std::move(state.upcoming);
        list_ = std::move(state.list);
        repeat_ = state.repeat;
        history_.clear();
    }

    [[nodiscard]] std::optional<TrackId> current() const
    {
        if (!current_) {
            return std::nullopt;
        }
        return current_->track;
    }

    [[nodiscard]] const std::vector<QueueEntry>& upcoming() const
    {
        return upcoming_;
    }

private:
    [[nodiscard]] std::size_t hand_count() const
    {
        std::size_t count = 0;
        while (count < upcoming_.size() && upcoming_[count].by_hand) {
            ++count;
        }
        return count;
    }

    void remember(QueueEntry entry)
    {
        if (history_.size() == history_limit) {
            history_.erase(history_.begin());
        }
        history_.push_back(entry);
    }

    void shuffle_list_entries()
    {
        const std::size_t first = hand_count();
        for (std::size_t i = upcoming_.size(); i > first + 1; --i) {
            const std::size_t j = first + random_(i - first);
            std::swap(upcoming_[i - 1], upcoming_[j]);
        }
    }

    Random random_;
    static constexpr std::size_t history_limit = 50;

    std::optional<QueueEntry> current_;
    std::vector<QueueEntry> history_;
    std::vector<QueueEntry> upcoming_;
    std::vector<TrackId> list_;
    Repeat repeat_ = Repeat::Off;
};

}
