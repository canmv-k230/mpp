#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <sys/time.h>

class SessionMediaClock {
public:
    struct timeval PresentationTime(uint64_t pts_us, uint64_t *generation_out = nullptr)
    {
        struct timeval now;
        gettimeofday(&now, nullptr);
        uint64_t us = Map(pts_us, static_cast<uint64_t>(now.tv_sec) * 1000000 + now.tv_usec, generation_out);
        struct timeval result = {};
        result.tv_sec = us / 1000000;
        result.tv_usec = us % 1000000;
        return result;
    }

    bool TryPresentationTime(uint64_t pts_us, uint64_t expected_generation,
                             struct timeval *out, uint64_t *generation_out = nullptr)
    {
        struct timeval now;
        gettimeofday(&now, nullptr);
        uint64_t us = 0;
        if (!TryMap(pts_us, static_cast<uint64_t>(now.tv_sec) * 1000000 + now.tv_usec,
                    expected_generation, &us, generation_out)) {
            return false;
        }
        if (out) {
            out->tv_sec = us / 1000000;
            out->tv_usec = us % 1000000;
        }
        return true;
    }

    uint64_t Generation() const
    {
        return generation_.load(std::memory_order_acquire);
    }

    void Reset()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        started_ = false;
        first_pts_ = 0;
        first_wall_ = 0;
        generation_.fetch_add(1, std::memory_order_release);
    }

    uint64_t Map(uint64_t pts_us, uint64_t wall_us, uint64_t *generation_out = nullptr)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (generation_out)
            *generation_out = generation_.load(std::memory_order_relaxed);
        return MapLocked(pts_us, wall_us);
    }

    bool TryMap(uint64_t pts_us, uint64_t wall_us, uint64_t expected_generation,
                uint64_t *out_us, uint64_t *generation_out = nullptr)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const uint64_t cur_gen = generation_.load(std::memory_order_relaxed);
        if (generation_out)
            *generation_out = cur_gen;
        if (cur_gen != expected_generation)
            return false;
        const uint64_t mapped = MapLocked(pts_us, wall_us);
        if (out_us)
            *out_us = mapped;
        return true;
    }

private:
    uint64_t MapLocked(uint64_t pts_us, uint64_t wall_us)
    {
        if (!started_) {
            started_ = true;
            first_pts_ = pts_us;
            first_wall_ = wall_us;
        } else if (pts_us == 0 && first_pts_ > 10000000ULL) {
            /* Guard against an unstamped 0 frame jumping far back from an epoch PTS. */
            return wall_us;
        }
        if (pts_us >= first_pts_) {
            uint64_t delta = pts_us - first_pts_;
            return first_wall_ + (delta > UINT64_MAX - first_wall_ ? UINT64_MAX - first_wall_ : delta);
        }
        uint64_t delta = first_pts_ - pts_us;
        return delta > first_wall_ ? 0 : first_wall_ - delta;
    }
    std::mutex mutex_;
    bool started_{false};
    uint64_t first_pts_{0}, first_wall_{0};
    std::atomic<uint64_t> generation_{1};
};
