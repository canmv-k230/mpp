#ifndef _CLIENT_G711_LIVEFRAMESOURCE_H
#define _CLIENT_G711_LIVEFRAMESOURCE_H

#include "LiveFrameSource.h"

namespace kd_rtsp_client {

class G711LiveFrameSource : public LiveFrameSource {
  public:
    static G711LiveFrameSource *createNew(UsageEnvironment &env, size_t queue_size);

  protected:
    G711LiveFrameSource(UsageEnvironment &env, size_t queue_size);
    virtual EncodeType GetEncodeType() override { return EncodeType::G711U;}
};

}  // namespace kd_rtsp_client

#endif  // _CLIENT_G711_LIVEFRAMESOURCE_H
