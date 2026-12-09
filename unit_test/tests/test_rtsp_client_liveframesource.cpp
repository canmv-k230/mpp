#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <thread>
#include <vector>

#include "FramedSource.hh"
#include "LiveFrameSource.h"
#include "g711LiveFrameSource.h"

using namespace kd_rtsp_client;

namespace {

class ClientLiveFrameSourceProbe : public LiveFrameSource {
  public:
    ClientLiveFrameSourceProbe(UsageEnvironment& env, size_t q) : LiveFrameSource(env, q) {}

    using LiveFrameSource::parseFrame;
    using LiveFrameSource::presentationTimeFor;
    using LiveFrameSource::presentationTimeForMs;
    using LiveFrameSource::queueFramePacket;

    size_t PacketQueueSize() {
        std::lock_guard<std::mutex> lck(fMutex);
        return fFramePacketQueue.size();
    }

    bool WaitForPackets(size_t count, std::vector<LiveFrameSource::FramePacket>& out, int timeout_ms = 500) {
        const auto start = std::chrono::steady_clock::now();
        while (true) {
            {
                std::lock_guard<std::mutex> lck(fMutex);
                if (fFramePacketQueue.size() >= count) {
                    out.assign(fFramePacketQueue.begin(), fFramePacketQueue.end());
                    return true;
                }
            }
            if (std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - start)
                    .count() > timeout_ms) {
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
};

}  // namespace

TEST(RtspClientLiveFrameSourceTest, ParseFrameProducesSinglePacket) {
    UsageEnvironment env;
    ClientLiveFrameSourceProbe probe(env, 4);

    std::vector<uint8_t> bytes = {0x01, 0x02, 0x03, 0x04};
    auto shared = make_shared_array<uint8_t>(bytes.size());
    std::copy(bytes.begin(), bytes.end(), shared.get());
    const timeval ref{9, 10};

    auto packets = probe.parseFrame(shared, bytes.size(), ref);
    ASSERT_EQ(packets.size(), 1U);
    const auto& pkt = packets.front();
    EXPECT_EQ(pkt.offset_, 0U);
    EXPECT_EQ(pkt.size_, bytes.size());
    EXPECT_EQ(pkt.timestamp_.tv_sec, ref.tv_sec);
    EXPECT_EQ(pkt.timestamp_.tv_usec, ref.tv_usec);
}

TEST(RtspClientLiveFrameSourceTest, QueuePacketDropsOldestWhenFull) {
    UsageEnvironment env;
    ClientLiveFrameSourceProbe probe(env, 2);

    auto buf1 = make_shared_array<uint8_t>(1);
    auto buf2 = make_shared_array<uint8_t>(1);
    auto buf3 = make_shared_array<uint8_t>(1);
    const timeval ts{0, 0};

    LiveFrameSource::FramePacket p1(buf1, 0, 1, ts);
    LiveFrameSource::FramePacket p2(buf2, 0, 1, ts);
    LiveFrameSource::FramePacket p3(buf3, 0, 1, ts);

    probe.queueFramePacket(p1);
    probe.queueFramePacket(p2);
    probe.queueFramePacket(p3);

    EXPECT_EQ(probe.PacketQueueSize(), 2U);
}

TEST(RtspClientLiveFrameSourceTest, G711FactoryAndEncodeType) {
    UsageEnvironment env;
    LiveFrameSource* source = G711LiveFrameSource::createNew(env, 4);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(source->GetEncodeType(), EncodeType::G711U);
}

TEST(RtspClientLiveFrameSourceTest, MicrosecondTimestampsAdvanceInMicroseconds) {
    UsageEnvironment env;
    ClientLiveFrameSourceProbe probe(env, 4);

    const timeval t0 = probe.presentationTimeFor(50000000ULL);
    const timeval t1 = probe.presentationTimeFor(50040000ULL);  // +40 ms
    const int64_t diff_us =
        (static_cast<int64_t>(t1.tv_sec) - static_cast<int64_t>(t0.tv_sec)) * 1000000LL +
        (static_cast<int64_t>(t1.tv_usec) - static_cast<int64_t>(t0.tv_usec));
    EXPECT_EQ(diff_us, 40000LL);
}

TEST(RtspClientLiveFrameSourceTest, LegacyMillisecondTimestampsAdvanceInMilliseconds) {
    UsageEnvironment env;
    ClientLiveFrameSourceProbe probe(env, 4);

    const timeval t0 = probe.presentationTimeForMs(1000ULL);
    const timeval t1 = probe.presentationTimeForMs(1040ULL);  // +40 ms
    const int64_t diff_us =
        (static_cast<int64_t>(t1.tv_sec) - static_cast<int64_t>(t0.tv_sec)) * 1000000LL +
        (static_cast<int64_t>(t1.tv_usec) - static_cast<int64_t>(t0.tv_usec));
    EXPECT_EQ(diff_us, 40000LL);

    // Overflowing ms timestamp falls back safely to wall clock without wrapping.
    const timeval overflow_ts = probe.presentationTimeForMs(std::numeric_limits<uint64_t>::max());
    EXPECT_GT(overflow_ts.tv_sec, 0);
}

TEST(RtspClientLiveFrameSourceTest, PushDataUsesMsAndPushDataUsUsesUs) {
    const uint8_t payload[4] = {0x11, 0x22, 0x33, 0x44};

    {
        UsageEnvironment env;
        ClientLiveFrameSourceProbe probe(env, 4);
        probe.pushData(payload, sizeof(payload), 2000ULL);
        probe.pushData(payload, sizeof(payload), 2040ULL);  // +40 ms
        std::vector<LiveFrameSource::FramePacket> packets;
        ASSERT_TRUE(probe.WaitForPackets(2, packets));
        const int64_t diff_us =
            (static_cast<int64_t>(packets[1].timestamp_.tv_sec) -
             static_cast<int64_t>(packets[0].timestamp_.tv_sec)) * 1000000LL +
            (static_cast<int64_t>(packets[1].timestamp_.tv_usec) -
             static_cast<int64_t>(packets[0].timestamp_.tv_usec));
        EXPECT_EQ(diff_us, 40000LL);
    }

    {
        UsageEnvironment env;
        ClientLiveFrameSourceProbe probe(env, 4);
        probe.pushDataUs(payload, sizeof(payload), 50000000ULL);
        probe.pushDataUs(payload, sizeof(payload), 50040000ULL);  // +40 ms in us
        std::vector<LiveFrameSource::FramePacket> packets;
        ASSERT_TRUE(probe.WaitForPackets(2, packets));
        const int64_t diff_us =
            (static_cast<int64_t>(packets[1].timestamp_.tv_sec) -
             static_cast<int64_t>(packets[0].timestamp_.tv_sec)) * 1000000LL +
            (static_cast<int64_t>(packets[1].timestamp_.tv_usec) -
             static_cast<int64_t>(packets[0].timestamp_.tv_usec));
        EXPECT_EQ(diff_us, 40000LL);
    }
}
