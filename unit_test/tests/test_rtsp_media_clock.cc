#include "SessionMediaClock.h"
#include <cassert>

int main()
{
    SessionMediaClock first_audio;
    assert(first_audio.Map(0, 1000000) == 1000000);
    assert(first_audio.Map(5000, 2000000) == 1005000);
    assert(first_audio.Map(3000, 4000000) == 1003000);

    SessionMediaClock first_video;
    assert(first_video.Map(100000, 1000000) == 1000000);
    assert(first_video.Map(60000, 4000000) == 960000);
    assert(first_video.Map(120000, 2000000) == 1020000);

    /* Unstamped 0 after a large epoch PTS falls back to wall_us instead of 1970. */
    SessionMediaClock epoch;
    uint64_t gen1 = 0, gen2 = 0;
    assert(epoch.Map(50000000, 2000000, &gen1) == 2000000);
    assert(gen1 == epoch.Generation());
    assert(epoch.Map(0, 3000000) == 3000000);
    epoch.Reset();
    assert(epoch.Generation() == gen1 + 1);

    /* A stale frame tagged with gen1 must not seed the reset clock. */
    uint64_t stale_out = 123456;
    uint64_t observed_gen = 0;
    assert(!epoch.TryMap(50033333, 8000000, gen1, &stale_out, &observed_gen));
    assert(stale_out == 123456);
    assert(observed_gen == gen1 + 1);

    /* Next frame tagged with the new generation seeds cleanly from its own PTS/wall. */
    uint64_t seeded_us = 0;
    assert(epoch.TryMap(80000000, 9000000, gen1 + 1, &seeded_us, &gen2));
    assert(seeded_us == 9000000);
    assert(gen2 == gen1 + 1);
    assert(epoch.Map(80033333, 9500000) == 9033333);

    /* TryPresentationTime also rejects stale generations without seeding. */
    SessionMediaClock live_clock;
    const uint64_t initial_gen = live_clock.Generation();
    live_clock.Reset();
    struct timeval tv{0, 0};
    uint64_t live_gen = 0;
    assert(!live_clock.TryPresentationTime(1000000, initial_gen, &tv, &live_gen));
    assert(live_gen == initial_gen + 1);
    assert(live_clock.TryPresentationTime(2000000, initial_gen + 1, &tv, &live_gen));
    assert(live_gen == initial_gen + 1);
    assert(tv.tv_sec > 0);
}
