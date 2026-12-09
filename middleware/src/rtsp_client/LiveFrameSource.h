#ifndef _CLIENT_LIVEFRAMESOURCE_H
#define _CLIENT_LIVEFRAMESOURCE_H

#include "FramedSource.hh"
#include <list>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <memory>
#include <string>

// rtsp_server 下有一组同名的类，两者成员布局不同。放进独立命名空间，避免链接期取错定义。
namespace kd_rtsp_client {

enum class EncodeType {
   INVALID = 0,
   H264 = 1,
   H265 = 2,
   G711U = 100,
   BOTTOM
};

template <typename T>
std::shared_ptr<T> make_shared_array(size_t size) {
    return std::shared_ptr<T>(new T[size], std::default_delete<T[]>());
}

class LiveFrameSource : public FramedSource {
  public:
    static LiveFrameSource *createNew(UsageEnvironment &env, size_t queue_size);
    // Legacy millisecond timestamp (0 uses wall clock).
    void pushData(const uint8_t *data, size_t data_size, uint64_t timestamp_ms);
    // Explicit microsecond timestamp (0 uses wall clock).
    void pushDataUs(const uint8_t *data, size_t data_size, uint64_t timestamp_us);
    std::string getAuxLine() { return fAuxLine; };
    virtual EncodeType GetEncodeType() { return EncodeType::INVALID;}

  public:
    struct FramePacket {
      FramePacket() = default;
      FramePacket(std::shared_ptr<uint8_t> buffer, size_t offset, size_t size, struct timeval timestamp) :
        buffer_(buffer), offset_(offset), size_(size), timestamp_(timestamp) {}
      std::shared_ptr<uint8_t> buffer_{nullptr};
      size_t offset_{0};
      size_t size_{0};
      struct timeval timestamp_{0, 0};
    };

    struct RawData {
        std::shared_ptr<uint8_t> buffer_{nullptr};
        size_t size_{0};
        uint64_t timestamp_{0};
    };

  protected:
    LiveFrameSource(UsageEnvironment &env, size_t queue_size);
    virtual ~LiveFrameSource();

    virtual void doGetNextFrame();
    virtual void doStopGettingFrames();

    virtual unsigned maxFrameSize() const {
      return 2 * 1024 * 1024;
    }
    static void deliverFrame0(void *clientData);
    void deliverFrame();

    int getFrame();
    struct timeval presentationTimeFor(uint64_t timestamp_us);
    struct timeval presentationTimeForMs(uint64_t timestamp_ms);
    void processFrame(std::shared_ptr<uint8_t> data, size_t size, const struct timeval &ref);
    virtual std::list<FramePacket> parseFrame(std::shared_ptr<uint8_t> data, size_t size, const struct timeval &ref);
    void queueFramePacket(FramePacket &packet);

  protected:
    std::list<FramePacket> fFramePacketQueue;
    std::list<RawData> fRawDataQueue;
    EventTriggerId fEventTriggerId = 0;
    size_t fQueueSize;

    std::thread fThread;
    std::mutex fMutex;
    std::mutex fMutexRaw;
    std::condition_variable fCondRaw;
    std::atomic<bool> fNeedReadFrame{true};
    bool fHaveTimestampBase{false};
    uint64_t fTimestampBaseUs{0};
    struct timeval fWallBase{0, 0};
    std::string fAuxLine;
};

}  // namespace kd_rtsp_client

#endif  // _CLIENT_LIVEFRAMESOURCE_H
