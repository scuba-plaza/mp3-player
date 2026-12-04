#include <unity.h>

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

#include "core/app.hpp"
#include "core/headphones.hpp"
#include "platform/fake_audio.hpp"
#include "platform/fake_clock.hpp"
#include "platform/fake_radio.hpp"
#include "platform/folder_card.hpp"
#include "platform/memory_storage.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using platform::fake_address;

constexpr std::uint32_t headset = 0x240418;
constexpr std::uint32_t phone = 0x5A020C;

struct Rig {
    platform::FakeClock clock;
    platform::FakeRadio radio;
    platform::MemoryStorage storage;
    core::Headphones headphones{radio, clock, storage};

    std::string pass(std::uint32_t ms = 0)
    {
        clock.advance(ms);
        headphones.poll();
        return radio.take();
    }

    void found(char id, const char* name, std::uint32_t cod = headset)
    {
        headphones.discovered(fake_address(id), name, cod);
    }

    void pair(char id, const char* name)
    {
        headphones.scan(true);
        found(id, name);
        headphones.scan(false);
        headphones.inquiry_stopped();
        headphones.connect(name);
        pass();
        headphones.linked(fake_address(id));
        radio.take();
    }

    void drop(char id)
    {
        headphones.unlinked(fake_address(id), false);
    }

    void lose(char id)
    {
        headphones.unlinked(fake_address(id), true);
    }
};

Rig& ready(Rig& rig)
{
    rig.headphones.ready();
    rig.radio.take();
    return rig;
}

void assert_calls(const char* expected, const std::string& actual)
{
    TEST_ASSERT_EQUAL_STRING(expected, actual.c_str());
}

void assert_names(std::initializer_list<const char*> expected, const std::vector<std::string>& actual)
{
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    std::size_t i = 0;
    for (const char* name : expected) {
        TEST_ASSERT_EQUAL_STRING(name, actual[i++].c_str());
    }
}

void assert_connected(const char* expected, const Rig& rig)
{
    TEST_ASSERT_TRUE(rig.headphones.connected().has_value());
    TEST_ASSERT_EQUAL_STRING(expected, rig.headphones.connected()->c_str());
}

void classes_of_audio_devices()
{
    TEST_ASSERT_TRUE(core::is_audio_device(headset));
    TEST_ASSERT_TRUE(core::is_audio_device(0x240404));
    TEST_ASSERT_TRUE(core::is_audio_device(0x040000));
    TEST_ASSERT_FALSE(core::is_audio_device(phone));
    TEST_ASSERT_FALSE(core::is_audio_device(0x002540));
}

void scanning_lists_only_audio_devices_and_asks_for_missing_names()
{
    Rig rig;
    ready(rig);
    rig.headphones.scan(true);
    assert_calls("inquiry", rig.pass());
    rig.found('P', "Phone", phone);
    rig.found('A', "Bose QC35 II");
    rig.found('A', "Bose QC35 II");
    rig.found('B', "");
    assert_names({"Bose QC35 II"}, rig.headphones.found());
    rig.headphones.inquiry_stopped();
    assert_calls("name B", rig.pass());
    rig.headphones.named(fake_address('B'), "Speaker");
    assert_names({"Bose QC35 II", "Speaker"}, rig.headphones.found());
    assert_calls("inquiry", rig.pass());
    rig.headphones.scan(false);
    assert_calls("cancel_inquiry", rig.pass());
    TEST_ASSERT_TRUE(rig.headphones.found().empty());
}

void a_name_request_that_gets_no_answer_lets_the_scan_go_on()
{
    Rig rig;
    ready(rig);
    rig.headphones.scan(true);
    rig.pass();
    rig.found('B', "");
    rig.headphones.inquiry_stopped();
    assert_calls("name B", rig.pass());
    assert_calls("", rig.pass(5'999));
    assert_calls("inquiry", rig.pass(1));
}

void an_inquiry_that_never_reports_back_is_started_again()
{
    Rig rig;
    ready(rig);
    rig.headphones.scan(true);
    assert_calls("inquiry", rig.pass());
    assert_calls("", rig.pass(14'999));
    assert_calls("inquiry", rig.pass(1));
}

void pairing_from_a_scan_stops_the_inquiry_first_and_remembers_the_device()
{
    Rig rig;
    ready(rig);
    rig.headphones.scan(true);
    rig.pass();
    rig.found('A', "Bose QC35 II");
    rig.headphones.scan(false);
    rig.headphones.connect("Bose QC35 II");
    assert_calls("cancel_inquiry", rig.pass());
    assert_calls("", rig.pass(100));
    rig.headphones.inquiry_stopped();
    assert_calls("connect A", rig.pass());
    rig.headphones.confirm_requested(fake_address('A'));
    assert_calls("confirm A", rig.radio.take());
    TEST_ASSERT_TRUE(rig.headphones.paired().empty());
    rig.headphones.linked(fake_address('A'));
    assert_connected("Bose QC35 II", rig);
    assert_names({"Bose QC35 II"}, rig.headphones.paired());
    core::Headphones again{rig.radio, rig.clock, rig.storage};
    assert_names({"Bose QC35 II"}, again.paired());
    TEST_ASSERT_FALSE(again.connected().has_value());
}

void equal_and_awkward_names_get_distinct_rows()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "Buds");
    rig.headphones.scan(true);
    rig.found('B', "Buds");
    rig.found('C', "  Buds \n");
    rig.found('D', "0123456789012345678901234567890123456789012345\xD8\xA7\xD8\xA7");
    assert_names({"Buds 2", "Buds 3", "0123456789012345678901234567890123456789012345\xD8\xA7"}, rig.headphones.found());
}

void connecting_another_device_drops_the_current_one_first()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.headphones.disconnect();
    rig.drop('A');
    rig.pair('B', "Two");
    rig.headphones.connect("One");
    TEST_ASSERT_FALSE(rig.headphones.connected().has_value());
    assert_calls("disconnect B", rig.pass());
    assert_calls("", rig.pass(100));
    rig.drop('B');
    assert_calls("connect A", rig.pass());
    rig.headphones.linked(fake_address('A'));
    assert_connected("One", rig);
}

void a_failed_attempt_is_tried_again_until_cancelled()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.headphones.disconnect();
    rig.drop('A');
    rig.radio.take();
    rig.headphones.connect("One");
    assert_calls("connect A", rig.pass());
    rig.drop('A');
    assert_calls("", rig.pass(999));
    assert_calls("connect A", rig.pass(1));
    assert_calls("disconnect A", rig.pass(12'000));
    assert_calls("", rig.pass(4'000));
    assert_calls("connect A", rig.pass(1'000));
    rig.headphones.cancel();
    assert_calls("disconnect A", rig.radio.take());
    rig.drop('A');
    assert_calls("", rig.pass(60'000));
}

void a_link_that_arrives_after_cancel_is_refused()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.headphones.disconnect();
    rig.drop('A');
    rig.pass(40'000);
    rig.headphones.connect("One");
    rig.pass();
    rig.headphones.cancel();
    rig.radio.take();
    rig.headphones.linked(fake_address('A'));
    assert_calls("disconnect A", rig.radio.take());
    TEST_ASSERT_FALSE(rig.headphones.connected().has_value());
    rig.pass(6'000);
    rig.headphones.linked(fake_address('A'));
    assert_calls("disconnect A", rig.radio.take());
}

void at_start_up_the_last_device_is_called_once()
{
    Rig first;
    ready(first);
    first.pair('A', "One");
    Rig rig;
    const auto saved = first.storage.read(core::Headphones::file);
    rig.storage.write(core::Headphones::file, *saved);
    core::Headphones headphones{rig.radio, rig.clock, rig.storage};
    rig.radio.bonds = {fake_address('A'), fake_address('Z')};
    headphones.ready();
    headphones.poll();
    assert_calls("forget Z, connect A", rig.radio.take());
    headphones.unlinked(fake_address('A'), false);
    rig.clock.advance(600'000);
    headphones.poll();
    assert_calls("", rig.radio.take());
    TEST_ASSERT_TRUE(rig.radio.accepting);
}

void a_lost_link_is_called_for_twenty_seconds_and_then_only_listened_for()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.lose('A');
    assert_calls("connect A", rig.pass(2'000));
    rig.pass(5'000);
    rig.lose('A');
    assert_calls("connect A", rig.pass(5'000));
    rig.pass(5'000);
    rig.lose('A');
    for (int i = 0; i < 100; ++i) {
        assert_calls("", rig.pass(1'000));
    }
    TEST_ASSERT_TRUE(rig.radio.accepting);
    rig.headphones.linked(fake_address('A'));
    assert_connected("One", rig);
}

void a_lost_link_held_back_by_a_scan_is_not_called_after_twenty_seconds()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.lose('A');
    rig.headphones.scan(true);
    rig.pass(25'000);
    rig.headphones.scan(false);
    rig.pass();
    rig.headphones.inquiry_stopped();
    assert_calls("", rig.pass());
}

void scanning_holds_back_automatic_reconnecting()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.lose('A');
    rig.headphones.scan(true);
    assert_calls("inquiry", rig.pass(5'000));
    rig.headphones.scan(false);
    assert_calls("cancel_inquiry", rig.pass());
    rig.headphones.inquiry_stopped();
    assert_calls("connect A", rig.pass());
}

void after_disconnect_the_device_is_held_off_for_a_while()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.headphones.disconnect();
    assert_calls("disconnect A", rig.radio.take());
    TEST_ASSERT_FALSE(rig.headphones.connected().has_value());
    rig.drop('A');
    assert_calls("", rig.pass(10'000));
    rig.headphones.linked(fake_address('A'));
    assert_calls("disconnect A", rig.radio.take());
    rig.pass(30'000);
    rig.headphones.linked(fake_address('A'));
    assert_connected("One", rig);
}

void forgetting_removes_the_bond_the_record_and_any_reconnecting()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.headphones.forget("One");
    assert_calls("forget A, disconnect A", rig.radio.take());
    TEST_ASSERT_TRUE(rig.headphones.paired().empty());
    TEST_ASSERT_FALSE(rig.headphones.connected().has_value());
    rig.drop('A');
    assert_calls("", rig.pass(60'000));
    core::Headphones again{rig.radio, rig.clock, rig.storage};
    TEST_ASSERT_TRUE(again.paired().empty());
}

void strangers_are_refused()
{
    Rig rig;
    ready(rig);
    rig.headphones.confirm_requested(fake_address('S'));
    rig.headphones.pin_requested(fake_address('S'));
    rig.headphones.linked(fake_address('S'));
    assert_calls("refuse S, nopin S, disconnect S", rig.radio.take());
    TEST_ASSERT_FALSE(rig.headphones.connected().has_value());
    rig.pair('A', "One");
    rig.headphones.pin_requested(fake_address('A'));
    rig.headphones.linked(fake_address('S'));
    assert_calls("pin A, disconnect S", rig.radio.take());
    assert_connected("One", rig);
}

void paired_headphones_may_call_in_by_themselves()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.drop('A');
    rig.headphones.linked(fake_address('A'));
    assert_connected("One", rig);
    assert_calls("", rig.pass(60'000));
}

void calls_are_taken_only_while_no_link_is_up_or_being_set_up()
{
    Rig rig;
    ready(rig);
    rig.pass();
    TEST_ASSERT_TRUE(rig.radio.accepting);
    rig.pair('A', "One");
    rig.pass();
    TEST_ASSERT_FALSE(rig.radio.accepting);
    rig.lose('A');
    rig.pass();
    TEST_ASSERT_TRUE(rig.radio.accepting);
    rig.pass(2'000);
    TEST_ASSERT_FALSE(rig.radio.accepting);
    rig.lose('A');
    rig.pass();
    TEST_ASSERT_TRUE(rig.radio.accepting);
    rig.headphones.connect("One");
    rig.pass();
    TEST_ASSERT_FALSE(rig.radio.accepting);
    rig.headphones.cancel();
    rig.pass();
    TEST_ASSERT_FALSE(rig.radio.accepting);
    rig.drop('A');
    rig.pass();
    TEST_ASSERT_TRUE(rig.radio.accepting);
}

void the_player_calls_the_last_device_at_start_up_without_taking_calls()
{
    platform::MemoryStorage storage;
    {
        Rig first;
        ready(first);
        first.pair('A', "One");
        storage = first.storage;
    }
    platform::FakeClock clock;
    platform::FakeRadio radio;
    core::Headphones headphones{radio, clock, storage};
    headphones.ready();
    headphones.poll();
    TEST_ASSERT_FALSE(radio.accepting);
}

void after_the_headphones_hang_up_the_player_only_listens()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.drop('A');
    assert_calls("", rig.pass(600'000));
    TEST_ASSERT_TRUE(rig.radio.accepting);
}

void a_lost_link_is_called_back_and_calls_are_taken_in_between()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.lose('A');
    rig.pass();
    TEST_ASSERT_TRUE(rig.radio.accepting);
    assert_calls("connect A", rig.pass(2'000));
    TEST_ASSERT_FALSE(rig.radio.accepting);
    rig.lose('A');
    rig.pass();
    TEST_ASSERT_TRUE(rig.radio.accepting);
    assert_calls("connect A", rig.pass(5'000));
}

void a_call_from_paired_headphones_is_given_time_before_the_player_calls_once()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.drop('A');
    rig.pass(60'000);
    rig.headphones.called(fake_address('A'));
    assert_calls("", rig.pass(3'999));
    assert_calls("connect A", rig.pass(1));
    rig.drop('A');
    assert_calls("", rig.pass(600'000));
}

void a_call_that_finishes_needs_no_call_back()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.drop('A');
    rig.pass(60'000);
    rig.headphones.called(fake_address('A'));
    rig.headphones.linked(fake_address('A'));
    assert_connected("One", rig);
    assert_calls("", rig.pass(10'000));
}

void a_call_during_a_lost_link_schedule_is_followed_up_and_the_schedule_goes_on()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.lose('A');
    rig.headphones.called(fake_address('A'));
    assert_calls("", rig.pass(3'999));
    assert_calls("connect A", rig.pass(1));
    rig.drop('A');
    assert_calls("", rig.pass(4'999));
    assert_calls("connect A", rig.pass(1));
}

void calls_from_strangers_and_held_off_devices_are_not_returned()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.headphones.disconnect();
    rig.drop('A');
    rig.radio.take();
    rig.headphones.called(fake_address('A'));
    rig.headphones.called(fake_address('Z'));
    assert_calls("", rig.pass(10'000));
}

void a_call_from_the_chosen_device_is_not_called_across()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.drop('A');
    rig.headphones.connect("One");
    assert_calls("connect A", rig.pass());
    rig.drop('A');
    rig.pass(500);
    rig.headphones.called(fake_address('A'));
    assert_calls("", rig.pass(3'999));
    assert_calls("connect A", rig.pass(1));
}

void choosing_a_device_that_is_just_calling_waits_for_its_call()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.drop('A');
    rig.headphones.called(fake_address('A'));
    rig.pass(500);
    rig.headphones.connect("One");
    assert_calls("", rig.pass());
    assert_calls("", rig.pass(3'499));
    assert_calls("connect A", rig.pass(1));
}

void headphones_calling_after_the_player_gave_up_are_accepted()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.drop('A');
    rig.headphones.connect("One");
    rig.pass();
    rig.headphones.cancel();
    rig.drop('A');
    rig.radio.take();
    rig.headphones.called(fake_address('A'));
    rig.headphones.linked(fake_address('A'));
    assert_connected("One", rig);
    assert_calls("", rig.pass());
}

void only_eight_devices_are_remembered()
{
    Rig rig;
    ready(rig);
    for (char id = 'A'; id < 'A' + 9; ++id) {
        const std::string name{id};
        rig.pair(id, name.c_str());
        rig.headphones.disconnect();
        rig.drop(id);
    }
    TEST_ASSERT_EQUAL_size_t(8, rig.headphones.paired().size());
    TEST_ASSERT_EQUAL_STRING("B", rig.headphones.paired().front().c_str());
}

void shutting_down_drops_the_link_and_stays_down()
{
    Rig rig;
    ready(rig);
    rig.pair('A', "One");
    rig.headphones.shut_down();
    assert_calls("disconnect A", rig.radio.take());
    rig.drop('A');
    assert_calls("", rig.pass(60'000));
}

const platform::FolderCard card{"fixtures/card"};

struct AppRig {
    Rig radio;
    platform::FakeAudio audio{radio.clock, [](core::TrackId) { return 200'000U; }};
    core::Player player{audio, radio.clock};
    platform::MemoryStorage storage;
    core::App app{player, radio.clock, storage, radio.headphones, []() { return core::Card{true, core::Library::open(card)}; }};

    AppRig()
    {
        app.load();
        ready(radio);
    }

    void press(core::Key key, int times = 1)
    {
        for (int i = 0; i < times; ++i) {
            app.handle({key, core::Press::Short});
        }
    }

    std::string pass(std::uint32_t ms = 0)
    {
        const std::string calls = radio.pass(ms);
        app.tick();
        return calls;
    }
};

void app_pairs_headphones_found_by_a_scan()
{
    AppRig rig;
    rig.press(core::Key::Down, 5);
    rig.press(core::Key::Center, 2);
    rig.press(core::Key::Center);
    assert_calls("inquiry", rig.pass());
    rig.radio.found('A', "Bose QC35 II");
    TEST_ASSERT_EQUAL_STRING("New, Center pairs", rig.app.view().rows[0].detail.c_str());
    rig.press(core::Key::Center);
    assert_calls("cancel_inquiry", rig.pass());
    TEST_ASSERT_EQUAL_STRING("Connecting", rig.app.view().empty->title.c_str());
    rig.radio.headphones.inquiry_stopped();
    assert_calls("connect A", rig.pass(500));
    rig.radio.headphones.linked(fake_address('A'));
    rig.pass(500);
    const core::View view = rig.app.view();
    TEST_ASSERT_EQUAL_STRING("Bluetooth", view.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Connected", view.rows[0].detail.c_str());
    TEST_ASSERT_EQUAL_STRING("Bose QC35 II", view.status.device.c_str());
}

void app_gives_up_after_15_s_and_cancels_the_attempt()
{
    AppRig rig;
    rig.press(core::Key::Down, 5);
    rig.press(core::Key::Center, 2);
    rig.press(core::Key::Center);
    rig.pass();
    rig.radio.found('A', "One");
    rig.press(core::Key::Center);
    rig.radio.headphones.inquiry_stopped();
    rig.pass();
    rig.radio.drop('A');
    rig.pass(1'000);
    assert_calls("disconnect A", rig.pass(14'000));
    TEST_ASSERT_EQUAL_STRING("Couldn't connect", rig.app.view().empty->title.c_str());
    TEST_ASSERT_TRUE(rig.radio.headphones.paired().empty());
}

void app_pauses_when_the_link_drops()
{
    AppRig rig;
    rig.radio.pair('A', "One");
    rig.pass();
    rig.press(core::Key::Center, 2);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Playing);
    rig.radio.drop('A');
    rig.pass();
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Paused);
    TEST_ASSERT_EQUAL_STRING("Headphones disconnected", rig.app.view().toast->c_str());
    rig.radio.headphones.linked(fake_address('A'));
    rig.pass(100);
    TEST_ASSERT_TRUE(rig.app.view().status.connected);
    TEST_ASSERT_TRUE(rig.player.state() == core::PlayState::Paused);
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(classes_of_audio_devices);
    RUN_TEST(scanning_lists_only_audio_devices_and_asks_for_missing_names);
    RUN_TEST(a_name_request_that_gets_no_answer_lets_the_scan_go_on);
    RUN_TEST(an_inquiry_that_never_reports_back_is_started_again);
    RUN_TEST(pairing_from_a_scan_stops_the_inquiry_first_and_remembers_the_device);
    RUN_TEST(equal_and_awkward_names_get_distinct_rows);
    RUN_TEST(connecting_another_device_drops_the_current_one_first);
    RUN_TEST(a_failed_attempt_is_tried_again_until_cancelled);
    RUN_TEST(a_link_that_arrives_after_cancel_is_refused);
    RUN_TEST(at_start_up_the_last_device_is_called_once);
    RUN_TEST(a_lost_link_is_called_for_twenty_seconds_and_then_only_listened_for);
    RUN_TEST(a_lost_link_held_back_by_a_scan_is_not_called_after_twenty_seconds);
    RUN_TEST(scanning_holds_back_automatic_reconnecting);
    RUN_TEST(after_disconnect_the_device_is_held_off_for_a_while);
    RUN_TEST(forgetting_removes_the_bond_the_record_and_any_reconnecting);
    RUN_TEST(strangers_are_refused);
    RUN_TEST(paired_headphones_may_call_in_by_themselves);
    RUN_TEST(calls_are_taken_only_while_no_link_is_up_or_being_set_up);
    RUN_TEST(after_the_headphones_hang_up_the_player_only_listens);
    RUN_TEST(a_lost_link_is_called_back_and_calls_are_taken_in_between);
    RUN_TEST(a_call_from_paired_headphones_is_given_time_before_the_player_calls_once);
    RUN_TEST(a_call_that_finishes_needs_no_call_back);
    RUN_TEST(a_call_from_the_chosen_device_is_not_called_across);
    RUN_TEST(choosing_a_device_that_is_just_calling_waits_for_its_call);
    RUN_TEST(headphones_calling_after_the_player_gave_up_are_accepted);
    RUN_TEST(a_call_during_a_lost_link_schedule_is_followed_up_and_the_schedule_goes_on);
    RUN_TEST(calls_from_strangers_and_held_off_devices_are_not_returned);
    RUN_TEST(the_player_calls_the_last_device_at_start_up_without_taking_calls);
    RUN_TEST(only_eight_devices_are_remembered);
    RUN_TEST(shutting_down_drops_the_link_and_stays_down);
    RUN_TEST(app_pairs_headphones_found_by_a_scan);
    RUN_TEST(app_gives_up_after_15_s_and_cancels_the_attempt);
    RUN_TEST(app_pauses_when_the_link_drops);
    return UNITY_END();
}
