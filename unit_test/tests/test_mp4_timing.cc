#include "mp4_format.h"

extern "C" {
#include <libavformat/avformat.h>
}

#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

static size_t start_code(const uint8_t *data, size_t size)
{
    if (size >= 4 && std::memcmp(data, "\0\0\0\1", 4) == 0)
        return 4;
    if (size >= 3 && std::memcmp(data, "\0\0\1", 3) == 0)
        return 3;
    return 0;
}

static void split_h264(const k_mp4_frame_data_s &frame, std::vector<uint8_t> &header,
                       std::vector<uint8_t> &picture)
{
    const uint8_t *data = frame.data;
    size_t size = frame.data_length;
    for (size_t i = 0; i < size;) {
        size_t prefix = start_code(data + i, size - i);
        assert(prefix && i + prefix < size);
        unsigned int type = data[i + prefix] & 31;
        size_t next = i + prefix + 1;
        while (next < size && !start_code(data + next, size - next))
            ++next;
        if (type == 7 || type == 8)
            header.insert(header.end(), data + i, data + next);
        else if (type >= 1 && type <= 5)
            picture.insert(picture.end(), data + i, data + next);
        i = next;
    }
}

int main(int argc, char **argv)
{
    assert(argc == 3 || (argc == 4 && std::strcmp(argv[3], "--fragmented") == 0));
    KD_HANDLE in = nullptr, out = nullptr, audio = nullptr, video = nullptr;
    k_mp4_config_s cfg = {};
    cfg.config_type = K_MP4_CONFIG_DEMUXER;
    assert(std::strlen(argv[1]) < sizeof(cfg.demuxer_config.file_name));
    std::strcpy(cfg.demuxer_config.file_name, argv[1]);
    assert(kd_mp4_create(&in, &cfg) == 0);
    k_mp4_track_info_s info = {};
    assert(kd_mp4_get_track_by_index(in, 0, &info) == 0);
    assert(info.track_type == K_MP4_STREAM_VIDEO && info.video_info.codec_id == K_MP4_CODEC_ID_H264);

    cfg = {};
    cfg.config_type = K_MP4_CONFIG_MUXER;
    cfg.muxer_config.fmp4_flag = argc == 4;
    assert(std::strlen(argv[2]) < sizeof(cfg.muxer_config.file_name));
    std::strcpy(cfg.muxer_config.file_name, argv[2]);
    assert(kd_mp4_create(&out, &cfg) == 0);
    assert(kd_mp4_create_track(out, &video, &info) == 0);
    info = {};
    info.track_type = K_MP4_STREAM_AUDIO;
    info.time_scale = 8000;
    info.audio_info = {1, 8000, 8, 2, K_MP4_CODEC_ID_G711A};
    assert(kd_mp4_create_track(out, &audio, &info) == 0);

    uint8_t silence[320];
    std::memset(silence, 0xd5, sizeof(silence));
    const uint64_t epoch = 7200000000ULL;
    k_mp4_frame_data_s frame = {K_MP4_CODEC_ID_G711A, epoch, silence, sizeof(silence), 0};
    assert(kd_mp4_write_frame(out, audio, &frame) == 0);

    const int64_t pts[] = {200000, 400000, 300000};
    const int64_t dts[] = {100000, 200000, 300000};
    for (unsigned int i = 0; i < 3;) {
        assert(kd_mp4_get_frame(in, &frame) == 0 && !frame.eof);
        if (frame.codec_id != K_MP4_CODEC_ID_H264)
            continue;
        std::vector<uint8_t> header, picture;
        split_h264(frame, header, picture);
        if (!header.empty()) {
            k_mp4_frame_data_s h = {frame.codec_id, 0, header.data(), (uint32_t)header.size(), 0};
            assert(kd_mp4_write_frame(out, video, &h) == 0);
        }
        if (picture.empty())
            continue;
        k_mp4_frame_data_s v = {frame.codec_id, epoch + pts[i], picture.data(), (uint32_t)picture.size(), 0};
        assert(kd_mp4_write_frame_timed(out, video, &v, epoch + dts[i], 100000) == 0);
        ++i;
    }
    assert(kd_mp4_destroy(out) == 0);
    assert(kd_mp4_destroy(in) == 0);

    AVFormatContext *output = nullptr;
    assert(avformat_open_input(&output, argv[2], nullptr, nullptr) == 0);
    AVPacket *packet = av_packet_alloc();
    assert(packet);
    unsigned int videos = 0, audios = 0;
    int64_t first_video_pts = 0, first_video_dts = 0, first_audio_pts = 0;
    while (av_read_frame(output, packet) == 0) {
        AVStream *stream = output->streams[packet->stream_index];
        AVRational us = {1, 1000000};
        int64_t p = av_rescale_q(packet->pts, stream->time_base, us);
        int64_t d = av_rescale_q(packet->dts, stream->time_base, us);
        if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            if (audios++ == 0)
                first_audio_pts = p;
        } else {
            assert(videos < 3);
            if (videos == 0) {
                first_video_pts = p;
                first_video_dts = d;
            }
            assert(p - first_video_pts == pts[videos] - pts[0]);
            assert(d - first_video_dts == dts[videos] - dts[0]);
            ++videos;
        }
        av_packet_unref(packet);
    }
    assert(audios > 0 && videos == 3);
    assert(first_audio_pts >= 0 && first_video_pts >= 0 && first_video_dts >= 0);
    assert(first_video_pts - first_audio_pts == pts[0]);
    assert(first_video_pts - first_video_dts == pts[0] - dts[0]);
    av_packet_free(&packet);
    avformat_close_input(&output);
    std::puts("MP4 timing: leading audio and reordered video PTS/DTS preserved");
}
