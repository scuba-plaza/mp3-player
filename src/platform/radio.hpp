#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace platform {

using Address = std::array<std::uint8_t, 6>;

inline constexpr std::size_t radio_name_size = 64;

enum class MediaCommand : std::uint8_t {
    Check,
    Start,
    Suspend,
};

enum class RemoteButton : std::uint8_t {
    Play,
    Pause,
    Next,
    Previous,
};

struct RadioEvent {
    enum class Type : std::uint8_t {
        Ready,
        Discovered,
        Named,
        InquiryStopped,
        Called,
        Linked,
        Unlinked,
        ConfirmRequested,
        PinRequested,
        MediaAcknowledged,
        StreamStopped,
        VolumeSupported,
        VolumeConfirmed,
        VolumeChanged,
        VolumeLost,
        Button,
    };

    Type type = Type::Ready;
    Address address{};
    std::array<char, radio_name_size> name{};
    std::uint32_t class_of_device = 0;
    MediaCommand command = MediaCommand::Check;
    RemoteButton button = RemoteButton::Play;
    bool ok = false;
    bool lost = false;
    std::uint8_t level = 0;
};

class Radio {
public:
    virtual ~Radio() = default;
    virtual void start_inquiry() = 0;
    virtual void cancel_inquiry() = 0;
    virtual void request_name(const Address& address) = 0;
    virtual void accept_calls(bool accept) = 0;
    virtual void connect(const Address& address) = 0;
    virtual void disconnect(const Address& address) = 0;
    virtual void forget(const Address& address) = 0;
    [[nodiscard]] virtual std::vector<Address> bonded() = 0;
    virtual void answer_confirm(const Address& address, bool accept) = 0;
    virtual void answer_pin(const Address& address, bool accept) = 0;
};

class MediaControl {
public:
    virtual ~MediaControl() = default;
    virtual void send(MediaCommand command) = 0;
};

class RemoteVolume {
public:
    virtual ~RemoteVolume() = default;
    virtual void send_volume(std::uint8_t level) = 0;
};

}
