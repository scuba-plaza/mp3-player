#include <unity.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/player.hpp"
#include "core/streamer.hpp"
#include "platform/fake_clock.hpp"
#include "platform/fake_mp3.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

constexpr std::uint32_t length_ms = 2612;

std::vector<std::uint8_t> song(std::uint8_t marker, int count)
{
    std::vector<std::uint8_t> out;
    for (int i = 0; i < count; ++i) {
        platform::append_fake_frame(out, marker);
    }
    return out;
}

struct Rig {
    platform::FakeClock clock;
    platform::MemoryMusicFiles files;
    platform::FakeMp3Decoder decoder;
    core::Streamer streamer{files, decoder, clock, [](core::TrackId track) -> std::optional<core::TrackFile> {
        if (track > 3) {
            return std::nullopt;
        }
        return core::TrackFile{"/" + std::to_string(track) + ".mp3", length_ms};
    }, 4096};

    Rig()
    {
        files.add("/0.mp3", song(100, 100));
        files.add("/1.mp3", song(101, 20));
    }

    void pump()
    {
        for (int i = 0; i < 1000 && streamer.pump(); ++i) {
        }
    }

    std::vector<std::int16_t> listen(std::size_t frames)
    {
        std::vector<std::int16_t> out(2 * frames);
        pump();
        const std::size_t read = streamer.pcm().read(out);
        out.resize(read);
        return out;
    }

    void play_out()
    {
        for (int i = 0; i < 1000 && !streamer.ended(); ++i) {
            listen(2048);
        }
    }
};

void a_loaded_track_reports_its_start_position_at_once()
{
    Rig rig;
    TEST_ASSERT_EQUAL_UINT32(0, rig.streamer.position_ms());
    TEST_ASSERT_FALSE(rig.streamer.ended());
    rig.streamer.load(0, 1500);
    TEST_ASSERT_EQUAL_UINT32(1500, rig.streamer.position_ms());
    TEST_ASSERT_EQUAL_INT(0, rig.files.opened());
}

void playing_moves_audio_to_the_reader_and_advances_the_position()
{
    Rig rig;
    rig.streamer.set_volume(100);
    rig.streamer.load(0, 0);
    TEST_ASSERT_TRUE(rig.listen(100).empty());
    rig.streamer.resume();
    const std::vector<std::int16_t> heard = rig.listen(4410);
    TEST_ASSERT_EQUAL_size_t(8192, heard.size());
    TEST_ASSERT_EQUAL_INT16(100, heard[0]);
    TEST_ASSERT_EQUAL_UINT32(92, rig.streamer.position_ms());
    rig.streamer.pause();
    TEST_ASSERT_TRUE(rig.listen(100).empty());
    TEST_ASSERT_EQUAL_UINT32(92, rig.streamer.position_ms());
}

void it_ends_when_the_file_is_played_out()
{
    Rig rig;
    rig.streamer.load(1, 0);
    rig.streamer.resume();
    rig.play_out();
    TEST_ASSERT_TRUE(rig.streamer.ended());
    TEST_ASSERT_UINT32_WITHIN(2, 522, rig.streamer.position_ms());
}

void only_the_newest_of_many_seeks_is_decoded_and_the_file_is_reused()
{
    Rig rig;
    rig.streamer.load(0, 0);
    rig.pump();
    rig.streamer.load(0, 400);
    rig.streamer.load(0, 800);
    rig.streamer.load(0, 1200);
    rig.streamer.resume();
    TEST_ASSERT_FALSE(rig.listen(512).empty());
    TEST_ASSERT_UINT32_WITHIN(15, 1211, rig.streamer.position_ms());
    TEST_ASSERT_EQUAL_INT(1, rig.files.opened());
}

void a_missing_file_ends_only_after_a_pause()
{
    Rig rig;
    rig.streamer.load(2, 0);
    rig.streamer.resume();
    rig.pump();
    TEST_ASSERT_FALSE(rig.streamer.ended());
    rig.clock.advance(core::Streamer::skip_broken_after_ms - 1);
    TEST_ASSERT_FALSE(rig.streamer.ended());
    rig.clock.advance(1);
    TEST_ASSERT_TRUE(rig.streamer.ended());
}

void an_unknown_track_and_a_file_of_noise_end_only_after_a_pause()
{
    Rig rig;
    std::vector<std::uint8_t> refused;
    platform::append_fake_frame(refused, platform::fake_refused_marker);
    platform::append_fake_frame(refused, platform::fake_refused_marker);
    rig.files.add("/3.mp3", refused);
    for (const core::TrackId track : {core::TrackId{9}, core::TrackId{3}}) {
        rig.streamer.load(track, 0);
        rig.streamer.resume();
        rig.pump();
        TEST_ASSERT_FALSE(rig.streamer.ended());
        rig.clock.advance(core::Streamer::skip_broken_after_ms);
        TEST_ASSERT_TRUE(rig.streamer.ended());
    }
}

void volume_is_applied_unless_the_headphones_do_it()
{
    Rig rig;
    rig.streamer.load(0, 0);
    rig.streamer.resume();
    rig.streamer.set_volume(50);
    TEST_ASSERT_EQUAL_INT16(25, rig.listen(4)[0]);
    rig.streamer.set_headphone_volume(true);
    TEST_ASSERT_EQUAL_INT16(100, rig.listen(4)[0]);
    rig.streamer.set_volume(10);
    TEST_ASSERT_EQUAL_INT16(100, rig.listen(4)[0]);
    rig.streamer.set_headphone_volume(false);
    TEST_ASSERT_EQUAL_INT16(1, rig.listen(4)[0]);
}

void the_player_moves_to_the_next_song_at_the_end()
{
    Rig rig;
    core::Player player{rig.streamer, rig.clock};
    player.start({1, 0}, 0);
    rig.play_out();
    player.tick();
    TEST_ASSERT_TRUE(player.queue().current() == core::TrackId{0});
    TEST_ASSERT_FALSE(rig.streamer.ended());
    TEST_ASSERT_FALSE(rig.listen(16).empty());
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(a_loaded_track_reports_its_start_position_at_once);
    RUN_TEST(playing_moves_audio_to_the_reader_and_advances_the_position);
    RUN_TEST(it_ends_when_the_file_is_played_out);
    RUN_TEST(only_the_newest_of_many_seeks_is_decoded_and_the_file_is_reused);
    RUN_TEST(a_missing_file_ends_only_after_a_pause);
    RUN_TEST(an_unknown_track_and_a_file_of_noise_end_only_after_a_pause);
    RUN_TEST(volume_is_applied_unless_the_headphones_do_it);
    RUN_TEST(the_player_moves_to_the_next_song_at_the_end);
    return UNITY_END();
}
