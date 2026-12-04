#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <span>
#include <vector>

namespace core {

inline constexpr std::uint32_t output_rate = 44100;

class PcmBuffer {
public:
    static constexpr std::uint16_t unity = 32768;

    explicit PcmBuffer(std::size_t frames)
        : ring_(frames * channels)
    {
    }

    void restart(std::uint32_t generation, std::uint32_t from_ms, std::uint32_t length_ms)
    {
        const std::lock_guard lock{mutex_};
        generation_ = generation;
        from_ms_ = from_ms;
        length_ms_ = length_ms;
        head_ = 0;
        size_ = 0;
        played_ = 0;
        finished_ = false;
        failed_ = false;
    }

    std::size_t write(std::uint32_t generation, std::span<const std::int16_t> samples)
    {
        const std::lock_guard lock{mutex_};
        if (generation != generation_) {
            return 0;
        }
        const std::size_t room = (ring_.size() - size_) / channels * channels;
        const std::size_t count = std::min(room, samples.size() / channels * channels);
        const std::size_t tail = (head_ + size_) % ring_.size();
        const std::size_t first = std::min(count, ring_.size() - tail);
        std::ranges::copy(samples.first(first), ring_.begin() + static_cast<std::ptrdiff_t>(tail));
        std::ranges::copy(samples.subspan(first, count - first), ring_.begin());
        size_ += count;
        return count;
    }

    void finish(std::uint32_t generation)
    {
        const std::lock_guard lock{mutex_};
        if (generation == generation_) {
            finished_ = true;
        }
    }

    void fail(std::uint32_t generation)
    {
        const std::lock_guard lock{mutex_};
        if (generation == generation_) {
            failed_ = true;
        }
    }

    std::size_t read(std::span<std::int16_t> out)
    {
        const std::lock_guard lock{mutex_};
        const std::size_t count = playing_ ? std::min(size_, out.size() / channels * channels) : 0;
        for (std::size_t i = 0; i < count; ++i) {
            out[i] = static_cast<std::int16_t>(std::int32_t{ring_[(head_ + i) % ring_.size()]} * gain_ / unity);
        }
        std::ranges::fill(out.subspan(count), std::int16_t{0});
        if (count > 0) {
            head_ = (head_ + count) % ring_.size();
            size_ -= count;
            played_ += count / channels;
        }
        return count;
    }

    void set_playing(bool playing)
    {
        const std::lock_guard lock{mutex_};
        playing_ = playing;
    }

    void set_gain(std::uint16_t q15)
    {
        const std::lock_guard lock{mutex_};
        gain_ = std::min(q15, unity);
    }

    [[nodiscard]] std::uint32_t position_ms() const
    {
        const std::lock_guard lock{mutex_};
        const std::uint64_t position = from_ms_ + played_ * 1000 / output_rate;
        return static_cast<std::uint32_t>(length_ms_ == 0 ? position : std::min<std::uint64_t>(position, length_ms_));
    }

    [[nodiscard]] bool drained() const
    {
        const std::lock_guard lock{mutex_};
        return finished_ && size_ == 0;
    }

    [[nodiscard]] std::size_t buffered_frames() const
    {
        const std::lock_guard lock{mutex_};
        return size_ / channels;
    }

    [[nodiscard]] bool failed() const
    {
        const std::lock_guard lock{mutex_};
        return failed_;
    }

private:
    static constexpr std::size_t channels = 2;

    mutable std::mutex mutex_;
    std::vector<std::int16_t> ring_;
    std::size_t head_ = 0;
    std::size_t size_ = 0;
    std::uint64_t played_ = 0;
    std::uint32_t generation_ = 0;
    std::uint32_t from_ms_ = 0;
    std::uint32_t length_ms_ = 0;
    std::uint16_t gain_ = unity;
    bool playing_ = false;
    bool finished_ = false;
    bool failed_ = false;
};

}
