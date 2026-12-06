#include <unity.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/radio_hub.hpp"
#include "platform/fake_clock.hpp"
#include "platform/fake_mp3.hpp"
#include "platform/fake_radio.hpp"
#include "platform/memory_storage.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using platform::MediaCommand;
using platform::RadioEvent;
using platform::RemoteButton;
using platform::fake_address;

void assert_calls(const char* expected, const std::string& actual)
{
    TEST_ASSERT_EQUAL_STRING(expected, actual.c_str());
}

struct GateRig {
    platform::FakeClock clock;
    platform::FakeRadio radio;
    core::MediaGate gate{radio, clock};

    std::string pass(bool playing, std::uint32_t ms = 0, bool linked = true)
    {
        clock.advance(ms);
        gate.update(linked, playing);
        return radio.take();
    }

    void start()
    {
        pass(true);
        gate.acknowledged(MediaCommand::Check, true);
        gate.acknowledged(MediaCommand::Start, true);
        radio.take();
    }
};

void the_stream_is_checked_started_and_suspended_two_seconds_after_pausing()
{
    GateRig rig;
    assert_calls("", rig.pass(false));
    assert_calls("check", rig.pass(true));
    assert_calls("", rig.pass(true, 100));
    rig.gate.acknowledged(MediaCommand::Check, true);
    assert_calls("start", rig.radio.take());
    rig.gate.acknowledged(MediaCommand::Start, true);
    assert_calls("", rig.pass(true, 60'000));
    assert_calls("", rig.pass(false));
    assert_calls("", rig.pass(false, 1'999));
    assert_calls("", rig.pass(true));
    assert_calls("", rig.pass(false, 5'000));
    assert_calls("suspend", rig.pass(false, 2'000));
    rig.gate.stream_stopped();
    rig.gate.acknowledged(MediaCommand::Suspend, true);
    assert_calls("check", rig.pass(true));
}

void refusals_silence_and_suspends_from_the_headphones_are_retried()
{
    GateRig rig;
    rig.pass(true);
    rig.gate.acknowledged(MediaCommand::Check, false);
    assert_calls("", rig.pass(true, 499));
    assert_calls("check", rig.pass(true, 1));
    assert_calls("", rig.pass(true, 2'999));
    assert_calls("", rig.pass(true, 1));
    assert_calls("check", rig.pass(true, 500));
    rig.gate.acknowledged(MediaCommand::Check, true);
    rig.gate.acknowledged(MediaCommand::Start, true);
    rig.radio.take();
    rig.gate.stream_stopped();
    assert_calls("", rig.pass(true, 2'999));
    assert_calls("check", rig.pass(true, 1));
}

void losing_the_link_starts_over()
{
    GateRig rig;
    rig.start();
    assert_calls("", rig.pass(true, 0, false));
    assert_calls("check", rig.pass(true));
}

struct Rig {
    platform::FakeClock clock;
    platform::FakeRadio radio;
    platform::MemoryStorage storage;
    platform::MemoryMusicFiles files;
    platform::FakeMp3Decoder decoder;
    core::Streamer streamer{files, decoder, clock, [](core::TrackId) { return std::optional<core::TrackFile>{{"/a.mp3", 100'000}}; }, 64};
    core::Player player{streamer, clock};
    core::Headphones headphones{radio, clock, storage};
    core::MediaGate gate{radio, clock};
    core::VolumeSync volume{player, streamer, radio};
    core::RadioHub hub{headphones, gate, volume, player};

    void send(RadioEvent::Type type, char id = 'A')
    {
        RadioEvent event;
        event.type = type;
        event.address = fake_address(id);
        hub.handle(event);
    }

    std::string poll()
    {
        hub.poll();
        return radio.take();
    }

    void connect()
    {
        send(RadioEvent::Type::Ready);
        headphones.scan(true);
        RadioEvent found;
        found.type = RadioEvent::Type::Discovered;
        found.address = fake_address('A');
        found.class_of_device = 0x240418;
        constexpr std::string_view name = "Bose QC35 II";
        std::ranges::copy(name, found.name.begin());
        hub.handle(found);
        headphones.scan(false);
        headphones.connect("Bose QC35 II");
        hub.poll();
        send(RadioEvent::Type::Linked);
        player.set_headphones(true);
        radio.take();
    }

    void level(RadioEvent::Type type, std::uint8_t value)
    {
        RadioEvent event;
        event.type = type;
        event.level = value;
        hub.handle(event);
    }

    void button(RemoteButton pressed)
    {
        RadioEvent event;
        event.type = RadioEvent::Type::Button;
        event.button = pressed;
        hub.handle(event);
    }
};

void events_reach_the_headphones_and_the_stream_follows_the_player()
{
    Rig rig;
    rig.connect();
    TEST_ASSERT_EQUAL_STRING("Bose QC35 II", rig.headphones.connected()->c_str());
    assert_calls("", rig.poll());
    rig.player.start({0, 1}, 0);
    assert_calls("check", rig.poll());
    RadioEvent ack;
    ack.type = RadioEvent::Type::MediaAcknowledged;
    ack.command = MediaCommand::Check;
    ack.ok = true;
    rig.hub.handle(ack);
    assert_calls("start", rig.radio.take());
    rig.send(RadioEvent::Type::Unlinked);
    TEST_ASSERT_FALSE(rig.headphones.connected().has_value());
}

void headphone_buttons_drive_the_player()
{
    Rig rig;
    rig.connect();
    rig.player.start({0, 1, 2}, 0);
    rig.button(RemoteButton::Play);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Playing);
    rig.button(RemoteButton::Pause);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Paused);
    rig.button(RemoteButton::Pause);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Paused);
    rig.button(RemoteButton::Play);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Playing);
    rig.button(RemoteButton::Next);
    TEST_ASSERT_TRUE(rig.player.queue().current() == core::TrackId{1});
    rig.button(RemoteButton::Previous);
    TEST_ASSERT_TRUE(rig.player.queue().current() == core::TrackId{0});
    rig.send(RadioEvent::Type::Unlinked);
    rig.button(RemoteButton::Next);
    TEST_ASSERT_TRUE(rig.player.queue().current() == core::TrackId{0});
}

void a_call_and_a_lost_link_reach_the_headphones()
{
    Rig rig;
    rig.connect();
    rig.send(RadioEvent::Type::Unlinked);
    rig.poll();
    rig.clock.advance(60'000);
    assert_calls("", rig.poll());
    rig.send(RadioEvent::Type::Called);
    rig.clock.advance(4'000);
    assert_calls("connect A", rig.poll());
    rig.send(RadioEvent::Type::Linked);
    rig.poll();
    RadioEvent gone;
    gone.type = RadioEvent::Type::Unlinked;
    gone.address = fake_address('A');
    gone.lost = true;
    rig.hub.handle(gone);
    rig.poll();
    rig.clock.advance(2'000);
    assert_calls("connect A", rig.poll());
}

void absolute_volume_follows_the_player_and_the_headphones()
{
    Rig rig;
    rig.connect();
    rig.send(RadioEvent::Type::VolumeSupported);
    assert_calls("volume 76", rig.poll());
    rig.level(RadioEvent::Type::VolumeChanged, 10);
    TEST_ASSERT_EQUAL_UINT8(60, rig.player.volume());
    rig.send(RadioEvent::Type::VolumeConfirmed);
    assert_calls("", rig.poll());
    rig.player.step_volume(1);
    assert_calls("volume 83", rig.poll());
    rig.level(RadioEvent::Type::VolumeChanged, 127);
    TEST_ASSERT_EQUAL_UINT8(100, rig.player.volume());
    TEST_ASSERT_TRUE(rig.player.take_headphone_volume_change());
    TEST_ASSERT_FALSE(rig.player.take_headphone_volume_change());
    assert_calls("", rig.poll());
    rig.send(RadioEvent::Type::VolumeLost);
    rig.player.step_volume(-1);
    assert_calls("", rig.poll());
}

void every_volume_survives_the_trip_to_the_headphones_and_back()
{
    Rig rig;
    rig.send(RadioEvent::Type::VolumeSupported);
    rig.send(RadioEvent::Type::VolumeConfirmed);
    for (int percent = 0; percent <= 100; ++percent) {
        rig.player.set_volume(static_cast<std::uint8_t>(percent));
        rig.volume.poll();
        const std::string sent = rig.radio.take();
        const auto level = static_cast<std::uint8_t>(std::stoi(sent.substr(sent.rfind(' ') + 1)));
        rig.level(RadioEvent::Type::VolumeChanged, level);
        TEST_ASSERT_EQUAL_UINT8(percent, rig.player.volume());
    }
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(the_stream_is_checked_started_and_suspended_two_seconds_after_pausing);
    RUN_TEST(refusals_silence_and_suspends_from_the_headphones_are_retried);
    RUN_TEST(losing_the_link_starts_over);
    RUN_TEST(events_reach_the_headphones_and_the_stream_follows_the_player);
    RUN_TEST(headphone_buttons_drive_the_player);
    RUN_TEST(a_call_and_a_lost_link_reach_the_headphones);
    RUN_TEST(absolute_volume_follows_the_player_and_the_headphones);
    RUN_TEST(every_volume_survives_the_trip_to_the_headphones_and_back);
    return UNITY_END();
}
