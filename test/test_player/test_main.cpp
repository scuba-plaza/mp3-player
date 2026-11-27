#include <unity.h>

#include <cstdint>

#include "core/player.hpp"
#include "platform/fake_audio.hpp"
#include "platform/fake_clock.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::PlayState;
using core::TrackId;

constexpr std::uint32_t song_ms = 60'000;

struct Rig {
    platform::FakeClock clock;
    platform::FakeAudio audio{clock, [](TrackId) { return song_ms; }};
    core::Player player{audio, clock};

    void run(std::uint32_t ms)
    {
        for (std::uint32_t t = 0; t < ms; t += 100) {
            clock.advance(100);
            player.tick();
        }
    }
};

void starting_a_list_plays_the_song_and_its_end_moves_to_the_next()
{
    Rig rig;
    rig.player.start({10, 11}, 0);
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Playing);
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{10});
    TEST_ASSERT_TRUE(rig.audio.playing());
    rig.run(song_ms + 100);
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{11});
    TEST_ASSERT_TRUE(rig.audio.playing());
}

void end_of_the_list_with_repeat_off_pauses_on_the_last_song()
{
    Rig rig;
    rig.player.start({10, 11}, 1);
    rig.run(song_ms + 100);
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Paused);
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{11});
    TEST_ASSERT_EQUAL_UINT32(0, rig.player.position_ms());
    rig.player.toggle();
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Playing);
    TEST_ASSERT_TRUE(rig.audio.playing());
    rig.player.toggle();
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Paused);
    TEST_ASSERT_FALSE(rig.audio.playing());
}

void previous_restarts_the_song_after_3_s_and_goes_back_within_3_s()
{
    Rig rig;
    rig.player.start({10, 11, 12}, 0);
    rig.player.next();
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{11});
    rig.run(3100);
    rig.player.previous();
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{11});
    TEST_ASSERT_EQUAL_UINT32(0, rig.player.position_ms());
    rig.run(2000);
    rig.player.previous();
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{10});
    TEST_ASSERT_TRUE(rig.audio.playing());
    rig.player.previous();
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{10});
}

void losing_the_headphones_pauses_and_center_plays_only_once_connected()
{
    Rig rig;
    rig.player.start({10}, 0);
    rig.player.set_headphones(false);
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Paused);
    TEST_ASSERT_FALSE(rig.audio.playing());
    rig.player.toggle();
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Paused);
    rig.player.set_headphones(true);
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Paused);
    rig.player.toggle();
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Playing);
}

void sleep_timer_pauses_after_the_time_and_reports_it_once()
{
    Rig rig;
    rig.player.start({10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26}, 0);
    rig.player.set_sleep(core::Sleep::Minutes15);
    rig.clock.advance(15 * 60'000 - 1);
    TEST_ASSERT_FALSE(rig.player.tick().has_value());
    rig.clock.advance(1);
    TEST_ASSERT_TRUE(rig.player.tick() == core::Notice::SleepEnded);
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Paused);
    TEST_ASSERT_TRUE(rig.player.sleep() == core::Sleep::Off);
    TEST_ASSERT_FALSE(rig.player.tick().has_value());
}

void sleep_at_end_of_song_pauses_on_the_next_song()
{
    Rig rig;
    rig.player.start({10, 11}, 0);
    rig.player.set_sleep(core::Sleep::EndOfSong);
    rig.clock.advance(song_ms);
    TEST_ASSERT_TRUE(rig.player.tick() == core::Notice::SleepEnded);
    TEST_ASSERT_TRUE(rig.player.state() == PlayState::Paused);
    TEST_ASSERT_TRUE(rig.audio.track() == TrackId{11});
    TEST_ASSERT_EQUAL_UINT32(0, rig.player.position_ms());
}

void power_off_saves_the_song_and_position_and_restores_them_paused()
{
    Rig before;
    before.player.start({10, 11, 12}, 0);
    before.player.queue().add_to_queue(30);
    before.player.queue().set_repeat(core::Repeat::All);
    before.player.set_volume(35);
    before.run(42'000);
    const core::Session session = before.player.save();

    Rig after;
    after.player.restore(session);
    TEST_ASSERT_TRUE(after.player.state() == PlayState::Paused);
    TEST_ASSERT_TRUE(after.audio.track() == TrackId{10});
    TEST_ASSERT_EQUAL_UINT32(42'000, after.player.position_ms());
    TEST_ASSERT_EQUAL_UINT8(35, after.audio.volume());
    TEST_ASSERT_TRUE(after.player.queue().repeat() == core::Repeat::All);
    TEST_ASSERT_EQUAL_size_t(3, after.player.queue().upcoming().size());
    TEST_ASSERT_TRUE(after.player.queue().upcoming()[0].by_hand);
    after.player.toggle();
    after.run(song_ms);
    TEST_ASSERT_TRUE(after.audio.track() == TrackId{30});
}

void volume_moves_in_5_percent_steps_within_0_and_100()
{
    Rig rig;
    rig.player.set_volume(60);
    rig.player.step_volume(1);
    TEST_ASSERT_EQUAL_UINT8(65, rig.player.volume());
    TEST_ASSERT_EQUAL_UINT8(65, rig.audio.volume());
    for (int i = 0; i < 10; ++i) {
        rig.player.step_volume(1);
    }
    TEST_ASSERT_EQUAL_UINT8(100, rig.player.volume());
    for (int i = 0; i < 30; ++i) {
        rig.player.step_volume(-1);
    }
    TEST_ASSERT_EQUAL_UINT8(0, rig.player.volume());
}

void seeking_moves_the_position_and_stays_within_the_song()
{
    Rig rig;
    rig.player.start({10}, 0);
    rig.run(5000);
    rig.player.seek_by(10'000);
    TEST_ASSERT_EQUAL_UINT32(15'000, rig.player.position_ms());
    rig.player.seek_by(-60'000);
    TEST_ASSERT_EQUAL_UINT32(0, rig.player.position_ms());
    TEST_ASSERT_TRUE(rig.audio.playing());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(starting_a_list_plays_the_song_and_its_end_moves_to_the_next);
    RUN_TEST(end_of_the_list_with_repeat_off_pauses_on_the_last_song);
    RUN_TEST(previous_restarts_the_song_after_3_s_and_goes_back_within_3_s);
    RUN_TEST(losing_the_headphones_pauses_and_center_plays_only_once_connected);
    RUN_TEST(sleep_timer_pauses_after_the_time_and_reports_it_once);
    RUN_TEST(sleep_at_end_of_song_pauses_on_the_next_song);
    RUN_TEST(power_off_saves_the_song_and_position_and_restores_them_paused);
    RUN_TEST(volume_moves_in_5_percent_steps_within_0_and_100);
    RUN_TEST(seeking_moves_the_position_and_stays_within_the_song);
    return UNITY_END();
}
