#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "platform/bluetooth.hpp"
#include "platform/clock.hpp"

namespace platform {

class FakeBluetooth final : public Bluetooth {
public:
    static constexpr std::uint32_t connect_ms = 2000;
    static constexpr std::uint32_t scan_ms = 1000;

    FakeBluetooth(const Clock& clock, std::vector<std::string> paired, std::optional<std::string> connected, std::set<std::string> reachable, std::vector<std::string> nearby)
        : clock_{clock}
        , paired_{std::move(paired)}
        , connected_{std::move(connected)}
        , reachable_{std::move(reachable)}
        , nearby_{std::move(nearby)}
    {
    }

    [[nodiscard]] std::vector<std::string> paired() const override
    {
        return paired_;
    }

    [[nodiscard]] std::vector<std::string> found() const override
    {
        if (!scanning_ || clock_.now_ms() - scan_from_ms_ < scan_ms) {
            return {};
        }
        std::vector<std::string> out;
        for (const std::string& name : nearby_) {
            if (std::ranges::find(paired_, name) == paired_.end()) {
                out.push_back(name);
            }
        }
        return out;
    }

    [[nodiscard]] std::optional<std::string> connected() const override
    {
        if (pending_ && reachable_.contains(*pending_) && clock_.now_ms() - pending_from_ms_ >= connect_ms) {
            return pending_;
        }
        return connected_;
    }

    void connect(const std::string& name) override
    {
        connected_.reset();
        pending_ = name;
        pending_from_ms_ = clock_.now_ms();
        if (std::ranges::find(paired_, name) == paired_.end() && reachable_.contains(name)) {
            paired_.push_back(name);
        }
    }

    void cancel() override
    {
        pending_.reset();
    }

    void disconnect() override
    {
        connected_.reset();
        pending_.reset();
    }

    void forget(const std::string& name) override
    {
        std::erase(paired_, name);
        if (connected() == name) {
            disconnect();
        }
    }

    void scan(bool on) override
    {
        scanning_ = on;
        scan_from_ms_ = clock_.now_ms();
    }

private:
    const Clock& clock_;
    std::vector<std::string> paired_;
    std::optional<std::string> connected_;
    std::set<std::string> reachable_;
    std::vector<std::string> nearby_;
    std::optional<std::string> pending_;
    std::uint32_t pending_from_ms_ = 0;
    bool scanning_ = false;
    std::uint32_t scan_from_ms_ = 0;
};

}
