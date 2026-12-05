#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "platform/radio.hpp"

namespace platform {

[[nodiscard]] inline Address fake_address(char id)
{
    return Address{static_cast<std::uint8_t>(id), 0, 0, 0, 0, 1};
}

class FakeRadio final : public Radio, public MediaControl, public RemoteVolume {
public:
    void start_inquiry() override
    {
        calls_.emplace_back("inquiry");
    }

    void cancel_inquiry() override
    {
        calls_.emplace_back("cancel_inquiry");
    }

    void request_name(const Address& address) override
    {
        add("name", address);
    }

    void accept_calls(bool accept) override
    {
        accepting = accept;
    }

    void connect(const Address& address) override
    {
        add("connect", address);
    }

    void disconnect(const Address& address) override
    {
        add("disconnect", address);
    }

    void forget(const Address& address) override
    {
        add("forget", address);
    }

    [[nodiscard]] std::vector<Address> bonded() override
    {
        return bonds;
    }

    void answer_confirm(const Address& address, bool accept) override
    {
        add(accept ? "confirm" : "refuse", address);
    }

    void answer_pin(const Address& address, bool accept) override
    {
        add(accept ? "pin" : "nopin", address);
    }

    void send(MediaCommand command) override
    {
        calls_.emplace_back(command == MediaCommand::Check ? "check" : (command == MediaCommand::Start ? "start" : "suspend"));
    }

    void send_volume(std::uint8_t level) override
    {
        calls_.push_back("volume " + std::to_string(level));
    }

    std::string take()
    {
        std::string out;
        for (const std::string& call : std::exchange(calls_, {})) {
            out += out.empty() ? call : ", " + call;
        }
        return out;
    }

    std::vector<Address> bonds;
    bool accepting = true;

private:
    void add(const char* what, const Address& address)
    {
        calls_.push_back(std::string{what} + " " + static_cast<char>(address[0]));
    }

    std::vector<std::string> calls_;
};

}
