#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "FramedSource.hh"
#include "LiveFrameSource.h"
#include "g711LiveFrameSource.h"
#include "h264LiveFrameSource.h"
#include "h265LiveFrameSource.h"

namespace {

class H264Probe : public H264LiveFrameSource {
  public:
    H264Probe(UsageEnvironment& env, size_t q) : H264LiveFrameSource(env, q) {}
    using H264LiveFrameSource::extractFrame;
    using H264LiveFrameSource::parseFrame;
    using H264LiveFrameSource::presentationTimeFor;
    using H264LiveFrameSource::markAccessUnitEnd;
};

class H265Probe : public H265LiveFrameSource {
  public:
    H265Probe(UsageEnvironment& env, size_t q) : H265LiveFrameSource(env, q) {}
    using H265LiveFrameSource::extractFrame;
    using H265LiveFrameSource::parseFrame;
};

}  // namespace

TEST(RtspServerFrameSourceTest, G711FactoryAndEncodeType) {
    UsageEnvironment env;
    LiveFrameSource* source = G711LiveFrameSource::createNew(env, 4);
    ASSERT_NE(source, nullptr);
    EXPECT_EQ(source->GetEncodeType(), EncodeType::G711U);
}

TEST(RtspServerH264Test, ParseFrameExtractsSpsPpsAndRepeatsForIdr) {
    UsageEnvironment env;
    H264Probe probe(env, 8);

    const std::vector<uint8_t> data = {
        0x00, 0x00, 0x00, 0x01, 0x67, 0x42, 0x00, 0x1e,
        0x00, 0x00, 0x00, 0x01, 0x68, 0xce, 0x06, 0xe2,
        0x00, 0x00, 0x00, 0x01, 0x65, 0x88, 0x84
    };

    auto shared = make_shared_array<uint8_t>(data.size());
    std::copy(data.begin(), data.end(), shared.get());
    const timeval ref{1, 2};

    auto packets = probe.parseFrame(shared, data.size(), ref);
    EXPECT_EQ(packets.size(), 3U);
    EXPECT_FALSE(probe.getAuxLine().empty());

    // Multi-slice IDR repeats SPS/PPS only once before the first slice.
    const std::vector<uint8_t> multi_slice_idr = {
        0x00, 0x00, 0x00, 0x01, 0x65, 0x88, 0x84,
        0x00, 0x00, 0x00, 0x01, 0x65, 0x44, 0x22
    };
    auto multi = make_shared_array<uint8_t>(multi_slice_idr.size());
    std::copy(multi_slice_idr.begin(), multi_slice_idr.end(), multi.get());
    auto multi_packets = probe.parseFrame(multi, multi_slice_idr.size(), ref);
    ASSERT_EQ(multi_packets.size(), 4U);
    auto it = multi_packets.begin();
    EXPECT_EQ(it->buffer_.get()[it->offset_] & 0x1f, 7); ++it;
    EXPECT_EQ(it->buffer_.get()[it->offset_] & 0x1f, 8); ++it;
    EXPECT_EQ(it->buffer_.get()[it->offset_] & 0x1f, 5); ++it;
    EXPECT_EQ(it->buffer_.get()[it->offset_] & 0x1f, 5);
}

TEST(RtspServerH264Test, ExtractFrameHandlesMissingMarker) {
    UsageEnvironment env;
    H264Probe probe(env, 8);

    std::vector<uint8_t> data = {0x11, 0x22, 0x33};
    size_t size = data.size();
    size_t outsize = 0;
    uint8_t* out = probe.extractFrame(data.data(), size, outsize);

    EXPECT_EQ(out, nullptr);
    EXPECT_EQ(outsize, 0U);
}

TEST(RtspServerH264Test, EqualFramePtsRemainMonotonic) {
    UsageEnvironment env;
    H264Probe probe(env, 8);

    const timeval first = probe.presentationTimeFor(1000000);
    const timeval next = probe.presentationTimeFor(1033333);
    const timeval same = probe.presentationTimeFor(1033333);
    const timeval after_same = probe.presentationTimeFor(1066666);
    const timeval decreasing = probe.presentationTimeFor(1000000);

    const auto delta_us = [](const timeval& left, const timeval& right) {
        return (left.tv_sec - right.tv_sec) * 1000000LL +
               (left.tv_usec - right.tv_usec);
    };
    EXPECT_EQ(delta_us(next, first), 33333);
    EXPECT_EQ(delta_us(same, next), 33333);
    EXPECT_EQ(delta_us(after_same, same), 33333);
    EXPECT_EQ(delta_us(decreasing, after_same), 33333);
}

TEST(RtspServerH264Test, MarksOnlyLastVclNalAsAccessUnitEnd) {
    UsageEnvironment env;
    H264Probe probe(env, 8);

    const std::vector<uint8_t> first_slice = {0x00, 0x00, 0x00, 0x01, 0x65, 0x88, 0x84};
    const std::vector<uint8_t> second_slice = {0x00, 0x00, 0x00, 0x01, 0x65, 0x44, 0x22};
    auto first = make_shared_array<uint8_t>(first_slice.size());
    auto second = make_shared_array<uint8_t>(second_slice.size());
    std::copy(first_slice.begin(), first_slice.end(), first.get());
    std::copy(second_slice.begin(), second_slice.end(), second.get());

    const timeval ref{1, 2};
    auto packets = probe.parseFrame(first, first_slice.size(), ref);
    auto trailing_packets = probe.parseFrame(second, second_slice.size(), ref);
    packets.splice(packets.end(), trailing_packets);
    probe.markAccessUnitEnd(packets);

    ASSERT_EQ(packets.size(), 2U);
    auto it = packets.begin();
    EXPECT_FALSE(it->ends_access_unit_);
    ++it;
    EXPECT_TRUE(it->ends_access_unit_);
}

TEST(RtspServerH265Test, ParseFrameExtractsVpsSpsPpsAndRepeatsForIdr) {
    UsageEnvironment env;
    H265Probe probe(env, 8);

    const std::vector<uint8_t> data = {
        0x00, 0x00, 0x00, 0x01, 0x40, 0x01, 0xaa, 0xbb,
        0x00, 0x00, 0x00, 0x01, 0x42, 0x01, 0xcc, 0xdd,
        0x00, 0x00, 0x00, 0x01, 0x44, 0x01, 0xee, 0xff,
        0x00, 0x00, 0x00, 0x01, 0x26, 0x01, 0x12, 0x34
    };

    auto shared = make_shared_array<uint8_t>(data.size());
    std::copy(data.begin(), data.end(), shared.get());
    const timeval ref{3, 4};

    auto packets = probe.parseFrame(shared, data.size(), ref);
    EXPECT_EQ(packets.size(), 4U);
    EXPECT_FALSE(probe.getAuxLine().empty());

    // Multi-slice HEVC BLA (NAL type 16 = 0x20) repeats VPS/SPS/PPS once before first slice.
    const std::vector<uint8_t> multi_slice_bla = {
        0x00, 0x00, 0x00, 0x01, 0x20, 0x01, 0x11, 0x22,
        0x00, 0x00, 0x00, 0x01, 0x20, 0x01, 0x33, 0x44
    };
    auto multi = make_shared_array<uint8_t>(multi_slice_bla.size());
    std::copy(multi_slice_bla.begin(), multi_slice_bla.end(), multi.get());
    auto multi_packets = probe.parseFrame(multi, multi_slice_bla.size(), ref);
    ASSERT_EQ(multi_packets.size(), 5U);
    auto it = multi_packets.begin();
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 32); ++it;
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 33); ++it;
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 34); ++it;
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 16); ++it;
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 16);
}

TEST(RtspServerH264Test, ClearQueuedFramesDropsPreKeyframePFrames) {
    UsageEnvironment env;
    H264Probe probe(env, 8);
    const timeval ref{5, 6};

    // Prime SPS/PPS.
    const std::vector<uint8_t> init = {
        0x00, 0x00, 0x00, 0x01, 0x67, 0x42, 0x00, 0x1e,
        0x00, 0x00, 0x00, 0x01, 0x68, 0xce, 0x06, 0xe2,
        0x00, 0x00, 0x00, 0x01, 0x65, 0x88, 0x84
    };
    auto init_buf = make_shared_array<uint8_t>(init.size());
    std::copy(init.begin(), init.end(), init_buf.get());
    ASSERT_EQ(probe.parseFrame(init_buf, init.size(), ref).size(), 3U);

    // Client connect resets queues and arms wait-for-keyframe.
    probe.clearQueuedFrames();

    // Trailing P-frame before requested IDR must be dropped without emitting SPS/PPS.
    const std::vector<uint8_t> pframe = {0x00, 0x00, 0x00, 0x01, 0x41, 0x9a, 0x01};
    auto p_buf = make_shared_array<uint8_t>(pframe.size());
    std::copy(pframe.begin(), pframe.end(), p_buf.get());
    EXPECT_TRUE(probe.parseFrame(p_buf, pframe.size(), ref).empty());

    // First IDR after reset emits [SPS, PPS, IDR] once.
    const std::vector<uint8_t> idr = {0x00, 0x00, 0x00, 0x01, 0x65, 0x88, 0x84};
    auto idr_buf = make_shared_array<uint8_t>(idr.size());
    std::copy(idr.begin(), idr.end(), idr_buf.get());
    auto idr_pkts = probe.parseFrame(idr_buf, idr.size(), ref);
    ASSERT_EQ(idr_pkts.size(), 3U);
    auto it = idr_pkts.begin();
    EXPECT_EQ(it->buffer_.get()[it->offset_] & 0x1f, 7); ++it;
    EXPECT_EQ(it->buffer_.get()[it->offset_] & 0x1f, 8); ++it;
    EXPECT_EQ(it->buffer_.get()[it->offset_] & 0x1f, 5);

    // Subsequent P-frame passes through without repeating SPS/PPS.
    auto p2_pkts = probe.parseFrame(p_buf, pframe.size(), ref);
    ASSERT_EQ(p2_pkts.size(), 1U);
    EXPECT_EQ(p2_pkts.front().buffer_.get()[p2_pkts.front().offset_] & 0x1f, 1);
}

TEST(RtspServerH265Test, ClearQueuedFramesDropsPreKeyframeTrailingSlices) {
    UsageEnvironment env;
    H265Probe probe(env, 8);
    const timeval ref{7, 8};

    // Prime VPS/SPS/PPS.
    const std::vector<uint8_t> init = {
        0x00, 0x00, 0x00, 0x01, 0x40, 0x01, 0xaa, 0xbb,
        0x00, 0x00, 0x00, 0x01, 0x42, 0x01, 0xcc, 0xdd,
        0x00, 0x00, 0x00, 0x01, 0x44, 0x01, 0xee, 0xff,
        0x00, 0x00, 0x00, 0x01, 0x26, 0x01, 0x12, 0x34
    };
    auto init_buf = make_shared_array<uint8_t>(init.size());
    std::copy(init.begin(), init.end(), init_buf.get());
    ASSERT_EQ(probe.parseFrame(init_buf, init.size(), ref).size(), 4U);

    probe.clearQueuedFrames();

    // TRAIL_R (NAL type 1 = 0x02) before requested IRAP is dropped.
    const std::vector<uint8_t> trail = {0x00, 0x00, 0x00, 0x01, 0x02, 0x01, 0x99, 0x88};
    auto t_buf = make_shared_array<uint8_t>(trail.size());
    std::copy(trail.begin(), trail.end(), t_buf.get());
    EXPECT_TRUE(probe.parseFrame(t_buf, trail.size(), ref).empty());

    // First IDR_W_RADL (NAL type 19 = 0x26) emits [VPS, SPS, PPS, IDR] once.
    const std::vector<uint8_t> idr = {0x00, 0x00, 0x00, 0x01, 0x26, 0x01, 0x12, 0x34};
    auto idr_buf = make_shared_array<uint8_t>(idr.size());
    std::copy(idr.begin(), idr.end(), idr_buf.get());
    auto idr_pkts = probe.parseFrame(idr_buf, idr.size(), ref);
    ASSERT_EQ(idr_pkts.size(), 4U);
    auto it = idr_pkts.begin();
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 32); ++it;
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 33); ++it;
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 34); ++it;
    EXPECT_EQ((it->buffer_.get()[it->offset_] >> 1) & 0x3f, 19);

    // Subsequent TRAIL_R passes through cleanly.
    auto t2_pkts = probe.parseFrame(t_buf, trail.size(), ref);
    ASSERT_EQ(t2_pkts.size(), 1U);
    EXPECT_EQ((t2_pkts.front().buffer_.get()[t2_pkts.front().offset_] >> 1) & 0x3f, 1);
}
