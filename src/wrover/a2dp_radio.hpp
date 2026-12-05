#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "core/pcm_buffer.hpp"
#include "platform/radio.hpp"

namespace wrover {

class A2dpRadio final : public platform::Radio, public platform::MediaControl, public platform::RemoteVolume {
public:
    [[nodiscard]] bool begin(const char* device_name, core::PcmBuffer& source);
    void end();
    [[nodiscard]] std::optional<platform::RadioEvent> next();

    void start_inquiry() override;
    void cancel_inquiry() override;
    void request_name(const platform::Address& address) override;
    void accept_calls(bool accept) override;
    void connect(const platform::Address& address) override;
    void disconnect(const platform::Address& address) override;
    void forget(const platform::Address& address) override;
    [[nodiscard]] std::vector<platform::Address> bonded() override;
    void answer_confirm(const platform::Address& address, bool accept) override;
    void answer_pin(const platform::Address& address, bool accept) override;
    void send(platform::MediaCommand command) override;
    void send_volume(std::uint8_t level) override;
};

}
