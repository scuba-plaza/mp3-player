#pragma once

#include <array>
#include <bitset>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/protocol.hpp"
#include "core/terminal_keys.hpp"

namespace wrover_debug {

[[gnu::format(printf, 1, 2)]] [[nodiscard]] inline std::string formatted(const char* format, ...)
{
    std::array<char, 128> text{};
    std::va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text.data(), text.size(), format, arguments);
    va_end(arguments);
    return text.data();
}

[[nodiscard]] inline std::string memory_line(std::size_t free_bytes, std::size_t largest_block, std::size_t lowest_free)
{
    return formatted("[mem] internal free %u, largest block %u, lowest %u",
        static_cast<unsigned>(free_bytes), static_cast<unsigned>(largest_block), static_cast<unsigned>(lowest_free));
}

[[nodiscard]] inline std::string address_text(std::span<const std::uint8_t, 6> address)
{
    return formatted("%02x:%02x:%02x:%02x:%02x:%02x", address[0], address[1], address[2], address[3], address[4], address[5]);
}

struct Crash {
    std::string_view task;
    std::uint32_t cause;
    std::uint32_t pc;
    std::uint32_t address;
    std::span<const std::uint32_t> backtrace;
    bool corrupted;
    std::string_view dumped_by;
    std::string_view running;
};

[[nodiscard]] inline std::string cause_name(std::uint32_t cause)
{
    switch (cause) {
    case 0:
        return "illegal instruction";
    case 2:
        return "instruction fetch error";
    case 3:
        return "load store error";
    case 6:
        return "integer divide by zero";
    case 9:
        return "unaligned access";
    case 20:
        return "instruction fetch prohibited";
    case 28:
        return "load prohibited";
    case 29:
        return "store prohibited";
    default:
        return formatted("cause %u", static_cast<unsigned>(cause));
    }
}

[[nodiscard]] inline std::vector<std::string> crash_lines(const Crash& crash)
{
    const std::string cause = cause_name(crash.cause);
    std::string trace = "[crash] backtrace";
    for (const std::uint32_t pc : crash.backtrace) {
        trace += formatted(" 0x%08x", static_cast<unsigned>(pc));
    }
    if (crash.corrupted) {
        trace += " (corrupted)";
    }
    const std::string firmware = crash.dumped_by == crash.running
        ? "[crash] dumped by this firmware"
        : formatted("[crash] dumped by firmware %.*s, this is %.*s",
              static_cast<int>(crash.dumped_by.size()), crash.dumped_by.data(),
              static_cast<int>(crash.running.size()), crash.running.data());
    return {
        formatted("[crash] stored dump: task %.*s, %s at 0x%08x, address 0x%08x",
            static_cast<int>(crash.task.size()), crash.task.data(), cause.c_str(),
            static_cast<unsigned>(crash.pc), static_cast<unsigned>(crash.address)),
        trace,
        firmware,
    };
}

class PinLog {
public:
    [[nodiscard]] std::optional<std::string> read(std::uint8_t pin, bool high)
    {
        const bool low = !high;
        if (pin >= low_.size() || low_[pin] == low) {
            return std::nullopt;
        }
        low_.set(pin, low);
        return formatted("[key] pin %u %s", static_cast<unsigned>(pin), high ? "high" : "low");
    }

private:
    std::bitset<40> low_;
};

class KeyLog {
public:
    void byte(std::uint8_t value, std::uint32_t now_ms)
    {
        keys_.feed(value, now_ms);
    }

    [[nodiscard]] std::vector<std::string> take(std::uint32_t now_ms)
    {
        std::vector<std::string> lines;
        for (const core::TimedEdge& due : keys_.take(now_ms)) {
            const std::string line = core::to_line(due.edge);
            const std::string_view edge = core::trim_line_end(line);
            lines.push_back(formatted("[key] serial %.*s", static_cast<int>(edge.size()), edge.data()));
        }
        return lines;
    }

private:
    core::TerminalKeys keys_;
};

class Every {
public:
    explicit constexpr Every(std::uint32_t period_ms)
        : period_ms_{period_ms}
    {
    }

    [[nodiscard]] bool due(std::uint32_t now_ms)
    {
        if (last_ms_ && now_ms - *last_ms_ < period_ms_) {
            return false;
        }
        last_ms_ = now_ms;
        return true;
    }

private:
    std::uint32_t period_ms_;
    std::optional<std::uint32_t> last_ms_;
};

}
