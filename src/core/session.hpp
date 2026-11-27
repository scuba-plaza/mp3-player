#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/player.hpp"
#include "core/queue.hpp"

namespace core {

class Bytes {
public:
    void u8(std::uint8_t v)
    {
        data_.push_back(v);
    }

    void u32(std::uint32_t v)
    {
        for (int shift = 0; shift < 32; shift += 8) {
            data_.push_back(static_cast<std::uint8_t>(v >> shift));
        }
    }

    void text(const std::string& v)
    {
        const std::size_t size = std::min<std::size_t>(v.size(), 0xFFFF);
        data_.push_back(static_cast<std::uint8_t>(size));
        data_.push_back(static_cast<std::uint8_t>(size >> 8U));
        data_.insert(data_.end(), v.begin(), v.begin() + static_cast<std::ptrdiff_t>(size));
    }

    [[nodiscard]] const std::vector<std::uint8_t>& data() const
    {
        return data_;
    }

private:
    std::vector<std::uint8_t> data_;
};

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data)
        : data_{data}
    {
    }

    std::uint8_t u8()
    {
        if (at_ >= data_.size()) {
            ok_ = false;
            return 0;
        }
        return data_[at_++];
    }

    std::uint32_t u32()
    {
        std::uint32_t v = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            v |= std::uint32_t{u8()} << shift;
        }
        return v;
    }

    std::string text()
    {
        const std::size_t size = std::size_t{u8()} | (std::size_t{u8()} << 8U);
        if (!ok_ || data_.size() - at_ < size) {
            ok_ = false;
            return {};
        }
        std::string v(data_.begin() + static_cast<std::ptrdiff_t>(at_), data_.begin() + static_cast<std::ptrdiff_t>(at_ + size));
        at_ += size;
        return v;
    }

    [[nodiscard]] bool ok() const
    {
        return ok_;
    }

private:
    std::span<const std::uint8_t> data_;
    std::size_t at_ = 0;
    bool ok_ = true;
};

inline constexpr std::uint8_t session_version = 2;
inline constexpr std::uint8_t max_volume = 100;

struct SavedSession {
    Session session;
    std::string title;
    std::string source;
};

[[nodiscard]] inline std::vector<std::uint8_t> encode(const SavedSession& saved)
{
    const Session& session = saved.session;
    Bytes out;
    out.u8(session_version);
    out.text(saved.title);
    out.text(saved.source);
    out.u8(session.queue.current ? 1 : 0);
    out.u32(session.queue.current ? session.queue.current->track : 0);
    out.u8(session.queue.current && session.queue.current->by_hand ? 1 : 0);
    out.u32(static_cast<std::uint32_t>(session.queue.upcoming.size()));
    for (const QueueEntry& entry : session.queue.upcoming) {
        out.u32(entry.track);
        out.u8(entry.by_hand ? 1 : 0);
    }
    out.u32(static_cast<std::uint32_t>(session.queue.list.size()));
    for (const TrackId track : session.queue.list) {
        out.u32(track);
    }
    out.u8(static_cast<std::uint8_t>(session.queue.repeat));
    out.u32(session.position_ms);
    out.u8(session.volume);
    return out.data();
}

[[nodiscard]] inline std::optional<SavedSession> decode(std::span<const std::uint8_t> data)
{
    Reader in{data};
    if (in.u8() != session_version) {
        return std::nullopt;
    }
    SavedSession saved;
    saved.title = in.text();
    saved.source = in.text();
    Session& session = saved.session;
    const bool has_current = in.u8() != 0;
    const TrackId current = in.u32();
    const bool current_by_hand = in.u8() != 0;
    if (has_current) {
        session.queue.current = QueueEntry{current, current_by_hand};
    }
    const std::uint32_t upcoming = in.u32();
    for (std::uint32_t i = 0; i < upcoming && in.ok(); ++i) {
        const TrackId track = in.u32();
        session.queue.upcoming.push_back({track, in.u8() != 0});
    }
    const std::uint32_t list = in.u32();
    for (std::uint32_t i = 0; i < list && in.ok(); ++i) {
        session.queue.list.push_back(in.u32());
    }
    const std::uint8_t repeat = in.u8();
    session.position_ms = in.u32();
    session.volume = in.u8();
    if (!in.ok() || repeat > static_cast<std::uint8_t>(Repeat::Shuffle) || session.volume > max_volume) {
        return std::nullopt;
    }
    session.queue.repeat = static_cast<Repeat>(repeat);
    return saved;
}

}
