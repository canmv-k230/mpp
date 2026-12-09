#pragma once
#include <pthread.h>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
//
class AVStream;
class AVFormatContext;
class RTSPPusherImpl {
public:
	RTSPPusherImpl();

	~RTSPPusherImpl();

	int  init(const char* url, int video_width, int video_height, int fps, const char* transport, bool with_audio);
	int  pushVideo(char* pBuf, int nLen, bool bKey, unsigned long long nTimeStamp);
	int  pushAudio(char* pBuf, int nLen, unsigned long long nTimeStamp);
	int  open();
	void close();
	int  deinit();

	void setSPSPPS(char* pSPSBuf, int nSPSLen, char* pPPSBuf, int nPPSLen);
	void setSPSPPS_EX(char* pSPSPPSBuf,int nLen);
protected:
	static void* ReconnectThread(void* pParam);
	void _DoReconnect();

private:
	enum class State {
		Closed,
		Opening,
		Open,
		Reconnecting,
		Stopping,
	};

	int  _openOutputContext(AVFormatContext** out_ctx, AVStream** out_video, AVStream** out_audio);
	int  _connectRtspServer(AVFormatContext* ctx);
	void _releaseOutputContext(AVFormatContext* ctx, bool write_trailer);
	void _detachAndReleaseOutput();
	void _requestReconnectFromPush();
	long long relativePTS(unsigned long long pts);

private:
	char m_sUrl[256];
	char m_sTransport[8];
	int m_nVideoWidth;
	int m_nVideoHeight;
	AVFormatContext* outputContext;
	AVStream* videoStream = nullptr;
	AVStream* audioStream = nullptr;
	bool m_headerWritten{false};

	unsigned long long pts_origin_{0};
	bool pts_origin_set_{false};
	int64_t m_lastVideoDts{0};
	bool m_haveVideoDts{false};
	int64_t m_lastAudioDts{0};
	bool m_haveAudioDts{false};
	bool with_audio_{false};

	char m_pSPSPPS[1024];
	int m_nSPSPPSLen;
	std::atomic<bool> m_bInited;
	std::atomic<bool> m_bNeedIframe;
	int m_nfps;

	int m_nPushFrameFailCnt;

	std::mutex m_stateMutex;
	std::condition_variable m_stateCv;
	State m_state{State::Closed};
	bool m_openRequested{false};
	bool m_reconnectRequested{false};
	bool m_stopRequested{false};
	bool m_connecting{false};
	uint64_t m_attemptSeq{0};
	uint64_t m_closeGen{0};

	std::mutex m_ioMutex;
	pthread_t m_hConnectThread;
	bool m_threadRunning{false};
	static bool m_bFfmpegInit;
};
