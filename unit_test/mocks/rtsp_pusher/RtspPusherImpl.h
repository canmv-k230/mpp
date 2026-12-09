#pragma once

#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

struct MockRtspPusherCall {
    std::vector<char> data;
    bool key_frame{false};
    unsigned long long timestamp{0};
};

class RTSPPusherImpl {
  public:
    inline static std::mutex mock_mutex_;
    inline static std::vector<MockRtspPusherCall> push_calls_;
    inline static int init_calls_{0};
    inline static int open_calls_{0};
    inline static int close_calls_{0};
    inline static int deinit_calls_{0};
    inline static int open_failures_remaining_{0};
    inline static std::vector<char> last_sps_pps_;

    static void ResetMockState() {
        std::lock_guard<std::mutex> lock(mock_mutex_);
        push_calls_.clear();
        init_calls_ = 0;
        open_calls_ = 0;
        close_calls_ = 0;
        deinit_calls_ = 0;
        open_failures_remaining_ = 0;
        last_sps_pps_.clear();
    }

    RTSPPusherImpl() = default;
    ~RTSPPusherImpl() = default;

    int init(const char* url, int, int, int, const char*, bool) {
        std::lock_guard<std::mutex> lock(mock_mutex_);
        ++init_calls_;
        last_url_ = (url ? url : "");
        return 0;
    }

    int pushVideo(char* buf, int len, bool key, unsigned long long ts) {
        std::lock_guard<std::mutex> lock(mock_mutex_);
        MockRtspPusherCall call;
        if (buf && len > 0) {
            call.data.assign(buf, buf + len);
        }
        call.key_frame = key;
        call.timestamp = ts;
        push_calls_.push_back(call);
        return 0;
    }

    int pushAudio(char* buf, int len, unsigned long long ts) {
        return pushVideo(buf, len, false, ts);
    }

    int open() {
        std::lock_guard<std::mutex> lock(mock_mutex_);
        ++open_calls_;
        if (open_failures_remaining_ > 0) {
            --open_failures_remaining_;
            return -1;
        }
        return 0;
    }

    void close() {
        std::lock_guard<std::mutex> lock(mock_mutex_);
        ++close_calls_;
    }

    int deinit() {
        std::lock_guard<std::mutex> lock(mock_mutex_);
        ++deinit_calls_;
        return 0;
    }

    void setSPSPPS(char*, int, char*, int) {}
    void setSPSPPS_EX(char* buf, int len) {
        std::lock_guard<std::mutex> lock(mock_mutex_);
        if (buf && len > 0) {
            last_sps_pps_.assign(buf, buf + len);
        } else {
            last_sps_pps_.clear();
        }
    }

  private:
    std::string last_url_;
};
