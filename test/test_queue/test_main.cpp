#include <unity.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "core/queue.hpp"

void setUp()
{
}

void tearDown()
{
}

namespace {

using core::Queue;
using core::QueueEntry;
using core::TrackId;

void assert_upcoming(const std::vector<QueueEntry>& expected, const Queue& queue)
{
    const auto& actual = queue.upcoming();
    TEST_ASSERT_EQUAL_size_t(expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_EQUAL_UINT32(expected[i].track, actual[i].track);
        TEST_ASSERT_EQUAL(expected[i].by_hand, actual[i].by_hand);
    }
}

void starting_a_song_replaces_the_queue_with_the_rest_of_its_list()
{
    Queue queue;
    queue.start({10, 11, 12, 13}, 1);
    TEST_ASSERT_TRUE(queue.current() == TrackId{11});
    assert_upcoming({{12, false}, {13, false}}, queue);
    queue.start({20, 21}, 0);
    TEST_ASSERT_TRUE(queue.current() == TrackId{20});
    assert_upcoming({{21, false}}, queue);
}

void play_next_goes_first_and_add_to_queue_goes_after_hand_queued_songs()
{
    Queue queue;
    queue.start({10, 11, 12}, 0);
    queue.add_to_queue(30);
    queue.play_next(31);
    queue.add_to_queue(32);
    assert_upcoming({{31, true}, {30, true}, {32, true}, {11, false}, {12, false}}, queue);
}

void next_takes_hand_queued_songs_first_and_stops_at_the_end_of_the_list()
{
    Queue queue;
    queue.start({10, 11}, 0);
    queue.add_to_queue(30);
    TEST_ASSERT_TRUE(queue.skip());
    TEST_ASSERT_TRUE(queue.current() == TrackId{30});
    TEST_ASSERT_TRUE(queue.finish());
    TEST_ASSERT_TRUE(queue.current() == TrackId{11});
    TEST_ASSERT_FALSE(queue.finish());
    TEST_ASSERT_FALSE(queue.skip());
    TEST_ASSERT_TRUE(queue.current() == TrackId{11});
    assert_upcoming({}, queue);
}

void repeat_one_loops_the_song_when_it_ends_but_next_still_moves_on()
{
    Queue queue;
    queue.start({10, 11}, 0);
    queue.set_repeat(core::Repeat::One);
    TEST_ASSERT_TRUE(queue.finish());
    TEST_ASSERT_TRUE(queue.current() == TrackId{10});
    TEST_ASSERT_TRUE(queue.skip());
    TEST_ASSERT_TRUE(queue.current() == TrackId{11});
}

void repeat_all_starts_the_list_again_after_its_last_song()
{
    Queue queue;
    queue.start({10, 11, 12}, 2);
    queue.set_repeat(core::Repeat::All);
    queue.add_to_queue(30);
    TEST_ASSERT_TRUE(queue.finish());
    TEST_ASSERT_TRUE(queue.current() == TrackId{30});
    TEST_ASSERT_TRUE(queue.finish());
    TEST_ASSERT_TRUE(queue.current() == TrackId{10});
    assert_upcoming({{11, false}, {12, false}}, queue);
}

void shuffle_keeps_hand_queued_songs_first_and_never_stops()
{
    std::size_t calls = 0;
    Queue queue{[&calls](std::size_t n) {
        ++calls;
        return calls % n;
    }};
    queue.start({10, 11, 12, 13}, 0);
    queue.add_to_queue(30);
    queue.set_repeat(core::Repeat::Shuffle);
    TEST_ASSERT_TRUE(queue.upcoming().front().track == 30);
    std::vector<TrackId> rest;
    for (std::size_t i = 1; i < queue.upcoming().size(); ++i) {
        rest.push_back(queue.upcoming()[i].track);
    }
    std::ranges::sort(rest);
    TEST_ASSERT_TRUE((rest == std::vector<TrackId>{11, 12, 13}));
    for (int i = 0; i < 20; ++i) {
        TEST_ASSERT_TRUE(queue.finish());
    }
    TEST_ASSERT_TRUE(queue.current().has_value());
}

void previous_goes_back_through_played_songs_and_puts_them_back_in_the_queue()
{
    Queue queue;
    queue.start({10, 11, 12}, 0);
    queue.play_next(30);
    queue.skip();
    queue.skip();
    TEST_ASSERT_TRUE(queue.current() == TrackId{11});
    TEST_ASSERT_TRUE(queue.previous());
    TEST_ASSERT_TRUE(queue.current() == TrackId{30});
    assert_upcoming({{11, false}, {12, false}}, queue);
    TEST_ASSERT_TRUE(queue.previous());
    TEST_ASSERT_TRUE(queue.current() == TrackId{10});
    assert_upcoming({{30, true}, {11, false}, {12, false}}, queue);
    TEST_ASSERT_FALSE(queue.previous());
}

void queue_rows_can_be_played_from_removed_and_cleared()
{
    Queue queue;
    queue.start({10, 11, 12, 13, 14}, 0);
    queue.add_to_queue(30);
    queue.play_from(2);
    TEST_ASSERT_TRUE(queue.current() == TrackId{12});
    assert_upcoming({{13, false}, {14, false}}, queue);
    queue.remove(0);
    assert_upcoming({{14, false}}, queue);
    queue.clear();
    assert_upcoming({}, queue);
    TEST_ASSERT_TRUE(queue.current() == TrackId{12});
    TEST_ASSERT_TRUE(queue.previous());
    TEST_ASSERT_TRUE(queue.current() == TrackId{10});
}


void playing_or_removing_past_the_end_of_the_queue_does_nothing()
{
    Queue queue;
    queue.start({10, 11, 12}, 0);
    queue.play_from(2);
    queue.remove(2);
    TEST_ASSERT_TRUE(queue.current() == TrackId{10});
    assert_upcoming({{11, false}, {12, false}}, queue);
}

void a_song_brought_back_by_previous_ahead_of_queued_songs_stays_ahead_of_new_ones()
{
    Queue queue;
    queue.start({10, 11, 12}, 0);
    queue.skip();
    queue.add_to_queue(30);
    queue.previous();
    queue.add_to_queue(31);
    assert_upcoming({{11, true}, {30, true}, {31, true}, {12, false}}, queue);
}

}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(starting_a_song_replaces_the_queue_with_the_rest_of_its_list);
    RUN_TEST(play_next_goes_first_and_add_to_queue_goes_after_hand_queued_songs);
    RUN_TEST(next_takes_hand_queued_songs_first_and_stops_at_the_end_of_the_list);
    RUN_TEST(repeat_one_loops_the_song_when_it_ends_but_next_still_moves_on);
    RUN_TEST(repeat_all_starts_the_list_again_after_its_last_song);
    RUN_TEST(shuffle_keeps_hand_queued_songs_first_and_never_stops);
    RUN_TEST(previous_goes_back_through_played_songs_and_puts_them_back_in_the_queue);
    RUN_TEST(queue_rows_can_be_played_from_removed_and_cleared);
    RUN_TEST(playing_or_removing_past_the_end_of_the_queue_does_nothing);
    RUN_TEST(a_song_brought_back_by_previous_ahead_of_queued_songs_stays_ahead_of_new_ones);
    return UNITY_END();
}
