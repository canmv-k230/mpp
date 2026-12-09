#include "assert.h"
#include "RtspPusherImpl.h"
#include <chrono>
#include <iostream>
#include <unistd.h>
#include <string.h>
#include <sys/time.h>

extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
}

bool RTSPPusherImpl::m_bFfmpegInit = false;

static void SPSPPSPrint3(const char* strInfo, char* pBuf, int nLen)
{
	char strSPSPPS[1024] = { 0 };
	if (nLen > 0 && nLen * 3 < (int)sizeof(strSPSPPS))
	{
		for (int i = 0; i < nLen; i++)
		{
			sprintf(strSPSPPS + 3 * i, "%02x ", (uint8_t)pBuf[i]);
		}
		printf("-----%s: %s\n", strInfo, strSPSPPS);
	}
}

RTSPPusherImpl::RTSPPusherImpl()
{
	if (!m_bFfmpegInit)
	{
		av_register_all();
		avformat_network_init();
		m_bFfmpegInit = true;
	}

	m_nSPSPPSLen = 0;
	m_bInited = false;
	m_bNeedIframe = true;
	m_nPushFrameFailCnt = 0;

	m_sUrl[0] = '\0';
	m_sTransport[0] = '\0';
	m_nVideoWidth = 0;
	m_nVideoHeight = 0;
	m_nfps = 25;
	m_hConnectThread = 0;
	m_threadRunning = false;
	outputContext = NULL;
	m_headerWritten = false;
}

int RTSPPusherImpl::init(const char* rtspurl, int video_width, int video_height, int fps, const char* transport, bool with_audio)
{
	if (rtspurl == NULL || strlen(rtspurl) >= sizeof(m_sUrl))
	{
		printf("rtsp url invalid or too long\n");
		return -1;
	}

	bool need_deinit = false;
	{
		std::lock_guard<std::mutex> lock(m_stateMutex);
		need_deinit = m_threadRunning;
	}
	if (need_deinit)
	{
		deinit();
	}

	{
		std::lock_guard<std::mutex> lock(m_stateMutex);
		with_audio_ = with_audio;
		strncpy(m_sUrl, rtspurl, sizeof(m_sUrl) - 1);
		m_sUrl[sizeof(m_sUrl) - 1] = '\0';
		m_nfps = (fps > 0 && fps <= 120) ? fps : 25;
		if (transport != NULL && strcmp(transport, "udp") == 0)
		{
			strncpy(m_sTransport, "udp", sizeof(m_sTransport) - 1);
		}
		else
		{
			strncpy(m_sTransport, "tcp", sizeof(m_sTransport) - 1);
		}
		m_sTransport[sizeof(m_sTransport) - 1] = '\0';
		m_nVideoWidth = video_width;
		m_nVideoHeight = video_height;

		m_state = State::Closed;
		m_openRequested = false;
		m_reconnectRequested = false;
		m_stopRequested = false;
		m_connecting = false;
		m_attemptSeq = 0;
		m_closeGen = 0;

		printf("zlmedia url: %s, w: %d, h: %d, fps: %d, transport: %s\n",
			m_sUrl, m_nVideoWidth, m_nVideoHeight, m_nfps, m_sTransport);

		m_threadRunning = true;
		if (pthread_create(&m_hConnectThread, NULL, ReconnectThread, this) != 0)
		{
			m_threadRunning = false;
			printf("pthread_create ReconnectThread failed\n");
			return -1;
		}
	}

	return 0;
}

int RTSPPusherImpl::open()
{
	std::unique_lock<std::mutex> lock(m_stateMutex);
	if (!m_threadRunning || m_stopRequested)
	{
		return -1;
	}

	if (m_state == State::Open && m_openRequested && !m_reconnectRequested)
	{
		return 0;
	}

	m_openRequested = true;

	if (m_state == State::Reconnecting || m_reconnectRequested)
	{
		// ReconnectThread already owns retry backoff / reconnection;
		// do not race it or stall the caller for the retry interval.
		return -1;
	}

	if (m_state == State::Closed)
	{
		m_state = State::Opening;
		m_stateCv.notify_all();
	}

	const uint64_t wait_seq = m_attemptSeq;
	m_stateCv.wait(lock, [this, wait_seq]() {
		return m_attemptSeq != wait_seq || !m_openRequested || m_stopRequested ||
			(m_state == State::Open && !m_reconnectRequested);
	});

	return (m_state == State::Open && m_openRequested && !m_stopRequested && !m_reconnectRequested) ? 0 : -1;
}

int RTSPPusherImpl::_openOutputContext(AVFormatContext** out_ctx, AVStream** out_video, AVStream** out_audio)
{
	*out_ctx = nullptr;
	*out_video = nullptr;
	*out_audio = nullptr;

	char spspps_copy[sizeof(m_pSPSPPS)];
	int spspps_len = 0;
	{
		std::lock_guard<std::mutex> lock(m_stateMutex);
		spspps_len = m_nSPSPPSLen;
		if (spspps_len > 0 && spspps_len <= (int)sizeof(spspps_copy))
		{
			memcpy(spspps_copy, m_pSPSPPS, spspps_len);
		}
		else
		{
			spspps_len = 0;
		}
	}

	AVFormatContext* ctx = nullptr;
	avformat_alloc_output_context2(&ctx, 0, "rtsp", m_sUrl);
	if (!ctx)
	{
		printf("open video output failed\n");
		return -1;
	}

	av_dict_set(&ctx->metadata, "rtsp_transport", m_sTransport, 0);
	av_dict_set(&ctx->metadata, "buffer_size", "4096000", 0);
	av_dict_set(&ctx->metadata, "stimeout", "5000000", 0);
	av_opt_set(ctx->priv_data, "rtsp_transport", m_sTransport, 0);

	AVStream* vstream = nullptr;
	AVStream* astream = nullptr;
	int nRet = -1;
	do
	{
		vstream = avformat_new_stream(ctx, 0);
		if (!vstream)
			break;
		vstream->id = ctx->nb_streams - 1;

		// Manually fill codec parameters (no encoder needed, MPP hardware does encoding)
		AVCodecParameters* par = vstream->codecpar;
		par->codec_type = AVMEDIA_TYPE_VIDEO;
		par->codec_id = AV_CODEC_ID_H264;
		par->width = m_nVideoWidth;
		par->height = m_nVideoHeight;
		par->format = AV_PIX_FMT_YUV420P;
		par->video_delay = 0;

		vstream->time_base = (AVRational){ 1, m_nfps };
		vstream->avg_frame_rate = (AVRational){ m_nfps, 1 };

		if (ctx->oformat->flags & AVFMT_GLOBALHEADER)
			vstream->codec->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;

		// Use SPS/PPS from MPP hardware encoder (Annex-B format)
		if (spspps_len > 0)
		{
			par->extradata = (uint8_t*)av_mallocz(spspps_len + AV_INPUT_BUFFER_PADDING_SIZE);
			if (par->extradata)
			{
				memcpy(par->extradata, spspps_copy, spspps_len);
				par->extradata_size = spspps_len;
			}
		}

		printf("extradata: %p, size: %d\n", vstream->codecpar->extradata, vstream->codecpar->extradata_size);
		if (vstream->codecpar->extradata)
			SPSPPSPrint3(m_sUrl, (char*)vstream->codecpar->extradata, vstream->codecpar->extradata_size);

		if (with_audio_)
		{
			astream = avformat_new_stream(ctx, nullptr);
			if (!astream)
				break;
			auto* audio = astream->codecpar;
			audio->codec_type = AVMEDIA_TYPE_AUDIO;
			audio->codec_id = AV_CODEC_ID_PCM_MULAW;
			audio->sample_rate = 8000;
			audio->channels = 1;
			audio->bits_per_coded_sample = 8;
			audio->block_align = 1;
			astream->time_base = AVRational{ 1, 8000 };
		}

		nRet = _connectRtspServer(ctx);
	} while (0);

	if (nRet != 0)
	{
		printf("open rtsp streams failed\n");
		_releaseOutputContext(ctx, false);
		return -1;
	}

	*out_ctx = ctx;
	*out_video = vstream;
	*out_audio = astream;
	return 0;
}

int RTSPPusherImpl::_connectRtspServer(AVFormatContext* ctx)
{
	assert(NULL != ctx);

	AVDictionary* opts = nullptr;
	av_dict_set(&opts, "rtsp_transport", m_sTransport, 0);
	av_dict_set(&opts, "buffer_size", "4194304", 0);
	av_dict_set(&opts, "stimeout", "5000000", 0);
	av_dict_set(&opts, "muxdelay", "0", 0);
	int ret = avformat_write_header(ctx, &opts);
	av_dict_free(&opts);
	return ret;
}

void RTSPPusherImpl::_releaseOutputContext(AVFormatContext* ctx, bool write_trailer)
{
	if (!ctx)
		return;
	if (write_trailer)
	{
		av_write_trailer(ctx);
	}
	avformat_free_context(ctx);
}

void RTSPPusherImpl::_detachAndReleaseOutput()
{
	AVFormatContext* old_ctx = nullptr;
	bool had_header = false;
	{
		std::lock_guard<std::mutex> io_lock(m_ioMutex);
		m_bInited.store(false, std::memory_order_release);
		old_ctx = outputContext;
		had_header = m_headerWritten;
		outputContext = nullptr;
		videoStream = nullptr;
		audioStream = nullptr;
		m_headerWritten = false;
		pts_origin_set_ = false;
		m_haveVideoDts = false;
		m_lastVideoDts = 0;
		m_haveAudioDts = false;
		m_lastAudioDts = 0;
		m_nPushFrameFailCnt = 0;
	}
	_releaseOutputContext(old_ctx, had_header);
}

void RTSPPusherImpl::_requestReconnectFromPush()
{
	std::lock_guard<std::mutex> lock(m_stateMutex);
	if (m_openRequested && !m_stopRequested && m_state == State::Open)
	{
		m_reconnectRequested = true;
		m_state = State::Reconnecting;
		m_stateCv.notify_all();
	}
}

void RTSPPusherImpl::setSPSPPS(char* pSPSBuf, int nSPSLen, char* pPPSBuf, int nPPSLen)
{
	if (nSPSLen < 0 || nPPSLen < 0 || nSPSLen + nPPSLen > (int)sizeof(m_pSPSPPS) ||
		(nSPSLen > 0 && pSPSBuf == NULL) || (nPPSLen > 0 && pPPSBuf == NULL))
	{
		printf("setSPSPPS invalid size, sps:%d pps:%d max:%d\n", nSPSLen, nPPSLen, (int)sizeof(m_pSPSPPS));
		return;
	}
	std::lock_guard<std::mutex> lock(m_stateMutex);
	m_nSPSPPSLen = nSPSLen + nPPSLen;
	if (nSPSLen > 0)
		memcpy(m_pSPSPPS, pSPSBuf, nSPSLen);
	if (nPPSLen > 0)
		memcpy(m_pSPSPPS + nSPSLen, pPPSBuf, nPPSLen);
}

void RTSPPusherImpl::setSPSPPS_EX(char* pSPSPPSBuf, int nLen)
{
	if (nLen < 0 || nLen > (int)sizeof(m_pSPSPPS) || (nLen > 0 && pSPSPPSBuf == NULL))
	{
		printf("setSPSPPS_EX invalid size:%d max:%d\n", nLen, (int)sizeof(m_pSPSPPS));
		return;
	}
	std::lock_guard<std::mutex> lock(m_stateMutex);
	m_nSPSPPSLen = nLen;
	if (nLen > 0)
		memcpy(m_pSPSPPS, pSPSPPSBuf, nLen);
}

long long RTSPPusherImpl::relativePTS(unsigned long long pts)
{
	if (!pts_origin_set_) {
		pts_origin_ = pts;
		pts_origin_set_ = true;
	}
	// Zero may be an unstamped packet; never subtract the capture epoch from it.
	return pts >= pts_origin_ ? static_cast<long long>(pts - pts_origin_) : 0;
}

int RTSPPusherImpl::pushAudio(char* pBuf, int nLen, unsigned long long pts)
{
	if (!pBuf || nLen <= 0 || pts > INT64_MAX)
		return -1;

	bool trigger_reconnect = false;
	int fail_cnt = 0;
	int ret = -1;
	AVPacket packet;
	av_init_packet(&packet);

	{
		std::lock_guard<std::mutex> io_lock(m_ioMutex);
		if (!m_bInited.load(std::memory_order_acquire) || !outputContext || !audioStream) {
			return -1;
		}
		if (m_bNeedIframe.load(std::memory_order_acquire) ||
		    (pts_origin_set_ && pts != 0 && pts < pts_origin_)) {
			return 0;
		}
		packet.stream_index = audioStream->index;
		packet.data = reinterpret_cast<uint8_t*>(pBuf);
		packet.size = nLen;
		int64_t audio_ts = av_rescale_q(relativePTS(pts), AVRational{ 1, 1000000 }, audioStream->time_base);
		if (m_haveAudioDts && audio_ts <= m_lastAudioDts) {
			audio_ts = m_lastAudioDts + 1;
		}
		packet.pts = packet.dts = audio_ts;
		packet.duration = av_rescale_q(nLen, AVRational{ 1, 8000 }, audioStream->time_base);
		packet.flags = AV_PKT_FLAG_KEY;
		ret = av_interleaved_write_frame(outputContext, &packet);
		if (ret < 0) {
			m_nPushFrameFailCnt++;
			fail_cnt = m_nPushFrameFailCnt;
			if (m_nPushFrameFailCnt >= 100) {
				m_nPushFrameFailCnt = 0;
				m_bInited.store(false, std::memory_order_release);
				trigger_reconnect = true;
			}
		} else {
			m_lastAudioDts = audio_ts;
			m_haveAudioDts = true;
			if (m_nPushFrameFailCnt > 0) {
				m_nPushFrameFailCnt = 0;
			}
		}
	}

	av_packet_unref(&packet);
	if (ret < 0) {
		char buf[1024] = { 0 };
		av_strerror(ret, buf, sizeof(buf) - 1);
		std::cout << "av_write_frame audio failed.  " << buf << "  ,datalen:" << nLen << ",url:" << m_sUrl << ",push failed count:" << fail_cnt << std::endl;
		if (trigger_reconnect) {
			printf("reconnet server:%s\n", m_sUrl);
			_requestReconnectFromPush();
		}
	}
	return ret;
}

int RTSPPusherImpl::pushVideo(char* pBuf, int nLen, bool bKey, unsigned long long nTimeStamp)
{
	if (pBuf == NULL || nLen <= 0 || nTimeStamp > INT64_MAX)
		return -1;

	bool trigger_reconnect = false;
	int fail_cnt = 0;
	int nRet = -1;
	long long write_ms = 0;
	AVPacket packet;
	av_init_packet(&packet);

	{
		std::lock_guard<std::mutex> io_lock(m_ioMutex);
		if (!m_bInited.load(std::memory_order_acquire) || outputContext == NULL || videoStream == NULL)
		{
			return -1;
		}

		if (m_bNeedIframe.load(std::memory_order_acquire) && !bKey)
		{
			return 0;
		}
		else
		{
			m_bNeedIframe.store(false, std::memory_order_release);
		}

		long long nRealTimeStamp = relativePTS(nTimeStamp);

		packet.stream_index = videoStream->id;
		packet.data = reinterpret_cast<uint8_t*>(pBuf);
		packet.size = nLen;
		packet.flags = bKey ? AV_PKT_FLAG_KEY : 0;

		AVRational srcTimeBase = { 1, 1000000 };
		int64_t video_ts = av_rescale_q(nRealTimeStamp, srcTimeBase, videoStream->time_base);
		if (m_haveVideoDts && video_ts <= m_lastVideoDts) {
			video_ts = m_lastVideoDts + 1;
		}
		packet.pts = video_ts;
		packet.dts = video_ts;
		AVRational frameTimeBase = { 1, m_nfps };
		packet.duration = av_rescale_q(1, frameTimeBase, videoStream->time_base);

		struct timeval write_start;
		struct timeval write_end;
		gettimeofday(&write_start, NULL);
		nRet = av_interleaved_write_frame(outputContext, &packet);
		gettimeofday(&write_end, NULL);
		write_ms = (write_end.tv_sec - write_start.tv_sec) * 1000LL +
			(write_end.tv_usec - write_start.tv_usec) / 1000LL;

		if (nRet < 0)
		{
			m_nPushFrameFailCnt++;
			fail_cnt = m_nPushFrameFailCnt;
			if (m_nPushFrameFailCnt >= 100)
			{
				m_nPushFrameFailCnt = 0;
				m_bInited.store(false, std::memory_order_release);
				trigger_reconnect = true;
			}
		}
		else
		{
			m_lastVideoDts = video_ts;
			m_haveVideoDts = true;
			if (m_nPushFrameFailCnt > 0)
			{
				m_nPushFrameFailCnt = 0;
			}
		}
	}

	if (write_ms > 20)
	{
		printf("rtsp pusher slow write: %lld ms, fps:%d, url:%s, datalen:%d, key:%d\n",
			write_ms, m_nfps, m_sUrl, nLen, bKey);
	}

	av_packet_unref(&packet);
	if (nRet < 0)
	{
		char buf[1024] = { 0 };
		av_strerror(nRet, buf, sizeof(buf) - 1);
		std::cout << "av_write_frame failed.  " << buf << "  ,datalen:" << nLen << ",key:" << bKey << ",url:" << m_sUrl << ",push failed count:" << fail_cnt << std::endl;

		if (trigger_reconnect)
		{
			printf("reconnet server:%s\n", m_sUrl);
			_requestReconnectFromPush();
		}
	}

	return nRet;
}

void RTSPPusherImpl::close()
{
	AVFormatContext* old_ctx = nullptr;
	bool had_header = false;
	{
		std::unique_lock<std::mutex> lock(m_stateMutex);
		m_openRequested = false;
		m_reconnectRequested = false;
		++m_closeGen;
		++m_attemptSeq;
		{
			std::lock_guard<std::mutex> io_lock(m_ioMutex);
			m_bInited.store(false, std::memory_order_release);
			old_ctx = outputContext;
			had_header = m_headerWritten;
			outputContext = nullptr;
			videoStream = nullptr;
			audioStream = nullptr;
			m_headerWritten = false;
			pts_origin_set_ = false;
			m_haveVideoDts = false;
			m_lastVideoDts = 0;
			m_haveAudioDts = false;
			m_lastAudioDts = 0;
			m_nPushFrameFailCnt = 0;
		}
		m_stateCv.notify_all();
		m_stateCv.wait(lock, [this]() {
			return !m_connecting;
		});
		if (!m_stopRequested && !m_openRequested)
		{
			m_state = State::Closed;
		}
		m_stateCv.notify_all();
	}
	_releaseOutputContext(old_ctx, had_header);
}

int RTSPPusherImpl::deinit()
{
	pthread_t tid = 0;
	bool should_join = false;
	{
		std::lock_guard<std::mutex> lock(m_stateMutex);
		m_stopRequested = true;
		m_openRequested = false;
		m_reconnectRequested = false;
		if (m_threadRunning)
		{
			tid = m_hConnectThread;
			should_join = true;
		}
		m_stateCv.notify_all();
	}

	if (should_join)
	{
		pthread_join(tid, NULL);
		std::lock_guard<std::mutex> lock(m_stateMutex);
		m_hConnectThread = 0;
		m_threadRunning = false;
		m_state = State::Closed;
	}

	_detachAndReleaseOutput();
	return 0;
}

RTSPPusherImpl::~RTSPPusherImpl()
{
	close();
	deinit();
}

void* RTSPPusherImpl::ReconnectThread(void* pParam)
{
	RTSPPusherImpl* pThis = (RTSPPusherImpl*)pParam;
	pThis->_DoReconnect();
	return NULL;
}

void RTSPPusherImpl::_DoReconnect()
{
	while (true)
	{
		uint64_t start_close_gen = 0;
		{
			std::unique_lock<std::mutex> lock(m_stateMutex);
			bool should_stop = false;
			while (true)
			{
				if (m_stopRequested)
				{
					m_state = State::Stopping;
					m_stateCv.notify_all();
					should_stop = true;
					break;
				}
				if (!m_openRequested)
				{
					m_state = State::Closed;
					m_stateCv.notify_all();
					m_stateCv.wait(lock, [this]() {
						return m_stopRequested || m_openRequested;
					});
					continue;
				}
				if (m_state == State::Opening || m_reconnectRequested)
				{
					m_reconnectRequested = false;
					m_connecting = true;
					start_close_gen = m_closeGen;
					break;
				}
				if (m_state == State::Reconnecting)
				{
					m_stateCv.wait_for(lock, std::chrono::seconds(5), [this]() {
						return m_stopRequested || !m_openRequested ||
							m_reconnectRequested || m_state == State::Opening;
					});
					if (m_stopRequested)
					{
						m_state = State::Stopping;
						m_stateCv.notify_all();
						should_stop = true;
						break;
					}
					if (!m_openRequested)
					{
						m_state = State::Closed;
						m_stateCv.notify_all();
						continue;
					}
					m_reconnectRequested = false;
					m_connecting = true;
					start_close_gen = m_closeGen;
					break;
				}
				m_stateCv.wait(lock, [this]() {
					return m_stopRequested || !m_openRequested ||
						m_reconnectRequested || m_state != State::Open;
				});
			}
			if (should_stop)
			{
				break;
			}
		}

		printf("rtsp pusher connecting, url: %s\n", m_sUrl);
		_detachAndReleaseOutput();

		AVFormatContext* ctx = nullptr;
		AVStream* vstream = nullptr;
		AVStream* astream = nullptr;
		int ret = _openOutputContext(&ctx, &vstream, &astream);

		AVFormatContext* cancel_ctx = nullptr;
		bool cancel_had_header = false;
		{
			std::unique_lock<std::mutex> lock(m_stateMutex);
			m_connecting = false;
			const bool cancelled_by_close = (m_closeGen != start_close_gen);
			if (ret == 0 && m_openRequested && !m_stopRequested && !cancelled_by_close)
			{
				{
					std::lock_guard<std::mutex> io_lock(m_ioMutex);
					outputContext = ctx;
					videoStream = vstream;
					audioStream = astream;
					m_headerWritten = true;
					pts_origin_set_ = false;
					m_haveVideoDts = false;
					m_lastVideoDts = 0;
					m_haveAudioDts = false;
					m_lastAudioDts = 0;
					m_bNeedIframe.store(true, std::memory_order_release);
					m_nPushFrameFailCnt = 0;
					m_bInited.store(true, std::memory_order_release);
				}
				m_state = State::Open;
				m_reconnectRequested = false;
				++m_attemptSeq;
				printf("rtsp pusher init/reconnect success, url: %s\n", m_sUrl);
			}
			else
			{
				if (ret == 0)
				{
					cancel_ctx = ctx;
					cancel_had_header = true;
				}
				if (m_stopRequested)
				{
					m_state = State::Stopping;
					++m_attemptSeq;
				}
				else if (cancelled_by_close && m_openRequested)
				{
					// A newer open() arrived after close(); immediately retry without backoff.
					m_state = State::Opening;
				}
				else if (m_openRequested)
				{
					m_state = State::Reconnecting;
					++m_attemptSeq;
				}
				else
				{
					m_state = State::Closed;
					++m_attemptSeq;
				}
			}
			m_stateCv.notify_all();
		}

		if (cancel_ctx)
		{
			_releaseOutputContext(cancel_ctx, cancel_had_header);
		}
	}

	_detachAndReleaseOutput();
}
