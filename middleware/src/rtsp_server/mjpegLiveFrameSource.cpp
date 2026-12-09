#include <iostream>
#include <MediaSink.hh>
#include "mjpegLiveFrameSource.h"

static struct timeval addUsToTimeval(const struct timeval &base, uint64_t delta_us) {
    struct timeval ref = base;
    ref.tv_sec += delta_us / 1000000;
    ref.tv_usec += delta_us % 1000000;
    if (ref.tv_usec >= 1000000) {
        ref.tv_sec++;
        ref.tv_usec -= 1000000;
    }
    return ref;
}

MjpegLiveVideoSource *MjpegLiveVideoSource::createNew(UsageEnvironment &env, size_t queue_size) {
    return new MjpegLiveVideoSource(env, queue_size);
}

MjpegLiveVideoSource::MjpegLiveVideoSource(UsageEnvironment &env, size_t queue_size) :
    JPEGVideoSource(env), fQueueSize(queue_size) {
    OutPacketBuffer::increaseMaxSizeTo(2 * 1024 * 1024);
    fEventTriggerId = envir().taskScheduler().createEventTrigger(deliverFrame0);
    fThread = std::thread([this](){
        while(this->fNeedReadFrame) {
            this->getFrame();
        }
    });
}

MjpegLiveVideoSource::~MjpegLiveVideoSource() {
    fNeedReadFrame.store(false);
    fCondRaw.notify_all();
    if(fThread.joinable()) {
        fThread.join();
    }
    while (!fFramePacketQueue.empty()) {
        fFramePacketQueue.pop_front();
    }
    while (!fRawDataQueue.empty()) {
        fRawDataQueue.pop_front();
    }
    if(fEventTriggerId) {
        envir().taskScheduler().deleteEventTrigger(fEventTriggerId);
        fEventTriggerId = 0;
    }
}

template <typename T>
std::shared_ptr<T> make_shared_array(size_t size) {
    return std::shared_ptr<T>(new T[size], std::default_delete<T[]>());
}
void MjpegLiveVideoSource::pushData(const uint8_t *data, size_t data_size, uint64_t timestamp) {
    if (data == nullptr || data_size == 0) {
        return;
    }
    if (data_size > maxFrameSize()) {
        std::cout << "MjpegLiveVideoSource::pushData() -- drop oversized frame " << data_size << std::endl;
        return;
    }
    std::shared_ptr<uint8_t> buf = make_shared_array<uint8_t>(data_size);
    memcpy(buf.get(), data, data_size); 

    RawData raw_data;
    raw_data.buffer_ = buf;
    raw_data.size_ = data_size;
    raw_data.timestamp_ = timestamp;
    std::unique_lock<std::mutex> lck(fMutexRaw);
    raw_data.reset_generation_ = fResetGeneration.load(std::memory_order_acquire);
    raw_data.clock_generation_ = media_clock_ ? media_clock_->Generation() : 0;
    while (fRawDataQueue.size() >= fQueueSize) {
        fRawDataQueue.pop_front();
        fRawDropCount++;
    }
    fRawDataQueue.push_back(raw_data);
    const size_t depth = fRawDataQueue.size();
    const bool new_max = depth > fMaxRawDepth.load();
    if (new_max) {
        fMaxRawDepth.store(depth);
    }
    // Past half full, report a new high-water mark at once and a backlog that
    // stays there at most once a second, not on every push while the consumer
    // is behind.
    if (depth >= fQueueSize / 2) {
        const auto now = std::chrono::steady_clock::now();
        if (new_max || now - fLastRawDepthLog >= std::chrono::seconds(1)) {
            fLastRawDepthLog = now;
            std::cout << "MjpegLiveVideoSource raw queue depth " << depth << "/"
                      << fQueueSize << ", raw_drop " << fRawDropCount.load()
                      << ", packet_drop " << fPacketDropCount.load() << std::endl;
        }
    }
    lck.unlock();
    fCondRaw.notify_one();
}

int MjpegLiveVideoSource::getFrame() {
    RawData raw_data;
    std::unique_lock<std::mutex> lck(fMutexRaw);
    fCondRaw.wait(lck, [this]() {
        return !fNeedReadFrame || !fRawDataQueue.empty();
    });
    if (!fNeedReadFrame && fRawDataQueue.empty()) {
        return 0;
    }
    if (!fRawDataQueue.empty()) {
        raw_data = fRawDataQueue.front();
        fRawDataQueue.pop_front();
    }
    lck.unlock();

    int frameSize = 0;
    if (raw_data.buffer_ && raw_data.size_) {
        if (raw_data.reset_generation_ != 0 &&
            raw_data.reset_generation_ != fResetGeneration.load(std::memory_order_acquire)) {
            return 0;
        }
        if (media_clock_ && raw_data.clock_generation_ != 0 &&
            raw_data.clock_generation_ != media_clock_->Generation()) {
            return 0;
        }
        uint64_t clock_gen = 0;
        struct timeval ref{0, 0};
        if (!tryPresentationTimeFor(raw_data.timestamp_, raw_data.clock_generation_, &ref, &clock_gen)) {
            return 0;
        }
        if (raw_data.reset_generation_ != 0 &&
            raw_data.reset_generation_ != fResetGeneration.load(std::memory_order_acquire)) {
            return 0;
        }
        frameSize = raw_data.size_;
        processFrame(raw_data.buffer_, frameSize, ref, clock_gen, raw_data.reset_generation_);
    }
    return frameSize;
}

void MjpegLiveVideoSource::clearQueuedFrames() {
    {
        std::unique_lock<std::mutex> lck(fMutexRaw);
        fResetGeneration.fetch_add(1, std::memory_order_release);
        fRawDataQueue.clear();
    }
    {
        std::unique_lock<std::mutex> lck(fMutex);
        fFramePacketQueue.clear();
    }
}

struct timeval MjpegLiveVideoSource::presentationTimeFor(uint64_t timestamp, uint64_t *clock_gen_out) {
    if (clock_gen_out)
        *clock_gen_out = 0;
    if (media_clock_)
        return media_clock_->PresentationTime(timestamp, clock_gen_out);
    struct timeval now;
    gettimeofday(&now, NULL);

    if (timestamp == 0) {
        return now;
    }

    if (!fHaveTimestampBase || timestamp <= fLastInputTimestamp) {
        fHaveTimestampBase = true;
        fTimestampBaseInput = timestamp;
        fTimestampBaseTime = now;
        fLastInputTimestamp = timestamp;
        fTimestampScaleToUs = 0;
        return now;
    }

    uint64_t step = timestamp - fLastInputTimestamp;
    fLastInputTimestamp = timestamp;
    if (fTimestampScaleToUs == 0) {
        fTimestampScaleToUs = (step < 10000) ? 1000 : 1;
    }

    uint64_t delta = timestamp - fTimestampBaseInput;
    if (fTimestampScaleToUs == 1000 && delta > (~(uint64_t)0) / 1000) {
        return now;
    }
    return addUsToTimeval(fTimestampBaseTime, delta * fTimestampScaleToUs);
}

bool MjpegLiveVideoSource::tryPresentationTimeFor(uint64_t timestamp, uint64_t expected_clock_gen,
                                                  struct timeval *out, uint64_t *clock_gen_out) {
    if (clock_gen_out)
        *clock_gen_out = 0;
    if (media_clock_) {
        struct timeval ref{0, 0};
        if (expected_clock_gen != 0) {
            if (!media_clock_->TryPresentationTime(timestamp, expected_clock_gen, &ref, clock_gen_out)) {
                return false;
            }
        } else {
            ref = media_clock_->PresentationTime(timestamp, clock_gen_out);
        }
        if (out)
            *out = ref;
        return true;
    }
    struct timeval ref = presentationTimeFor(timestamp, clock_gen_out);
    if (out)
        *out = ref;
    return true;
}

void MjpegLiveVideoSource::processFrame(std::shared_ptr<uint8_t> data, size_t size, const struct timeval &ref,
                                        uint64_t clock_gen, uint64_t reset_gen) {
    if (reset_gen != 0 && reset_gen != fResetGeneration.load(std::memory_order_acquire)) {
        return;
    }
    if (fParser.parse(const_cast<uint8_t*>(data.get()), size) == 0) {
        unsigned int len = 0;
        const uint8_t *frame_bits = fParser.scandata(len);
        FramePacket packet(data, frame_bits - data.get(), len, ref);
        packet.clock_generation_ = clock_gen;
        packet.reset_generation_ = reset_gen;
        queueFramePacket(packet);
    }
}

void MjpegLiveVideoSource::queueFramePacket(MjpegLiveVideoSource::FramePacket &packet) {
    std::unique_lock<std::mutex> lck(fMutex);
    if ((packet.reset_generation_ != 0 &&
         packet.reset_generation_ != fResetGeneration.load(std::memory_order_acquire)) ||
        (media_clock_ && packet.clock_generation_ != 0 &&
         packet.clock_generation_ != media_clock_->Generation())) {
        return;
    }
    while (fFramePacketQueue.size() >= fQueueSize) {
        fFramePacketQueue.pop_front();
        fPacketDropCount++;
    }
    fFramePacketQueue.push_back(packet);
    if (fFramePacketQueue.size() > fMaxPacketDepth.load()) {
        fMaxPacketDepth.store(fFramePacketQueue.size());
    }
    lck.unlock();
    // post an event to ask to deliver the frame
    envir().taskScheduler().triggerEvent(fEventTriggerId, this);
}

void MjpegLiveVideoSource::doGetNextFrame() {
    deliverFrame();
}

void MjpegLiveVideoSource::doStopGettingFrames() {
    FramedSource::doStopGettingFrames();
}

void MjpegLiveVideoSource::deliverFrame0(void *clientData) {
    ((MjpegLiveVideoSource*)clientData)->deliverFrame();
}

void MjpegLiveVideoSource::deliverFrame() {
    if (isCurrentlyAwaitingData()) {
        fDurationInMicroseconds = 0;
        fFrameSize = 0;

        FramePacket packet;
        const uint64_t cur_gen = media_clock_ ? media_clock_->Generation() : 0;
        const uint64_t cur_reset_gen = fResetGeneration.load(std::memory_order_acquire);
        std::unique_lock<std::mutex> lck(fMutex);
        while (!fFramePacketQueue.empty()) {
            FramePacket candidate = fFramePacketQueue.front();
            fFramePacketQueue.pop_front();
            if ((cur_gen != 0 && candidate.clock_generation_ != 0 && candidate.clock_generation_ != cur_gen) ||
                (candidate.reset_generation_ != 0 && candidate.reset_generation_ != cur_reset_gen)) {
                continue;
            }
            packet = candidate;
            break;
        }
        lck.unlock();

        if(packet.size_) {
            if (packet.size_ > fMaxSize) {
                fFrameSize = fMaxSize;
                fNumTruncatedBytes = packet.size_ - fMaxSize;
                std::cout << "MjpegLiveVideoSource::deliverFrame() -- truncate bytes " << fNumTruncatedBytes << std::endl;
            } else {
                fFrameSize = packet.size_;
            }

            fPresentationTime = packet.timestamp_;
            memcpy(fTo, packet.buffer_.get() + packet.offset_, fFrameSize);
        }

        if (fFrameSize > 0) {
            fDeliverCount++;
            if (fDeliverCount % 300 == 0) {
                std::cout << "MjpegLiveVideoSource stats delivered " << fDeliverCount.load()
                          << ", raw_drop " << fRawDropCount.load()
                          << ", packet_drop " << fPacketDropCount.load()
                          << ", max_raw_depth " << fMaxRawDepth.load()
                          << ", max_packet_depth " << fMaxPacketDepth.load() << std::endl;
            }
            FramedSource::afterGetting(this);
            // envir().taskScheduler().scheduleDelayedTask(0, (TaskFunc*)FramedSource::afterGetting, this);
        }
    }
}
