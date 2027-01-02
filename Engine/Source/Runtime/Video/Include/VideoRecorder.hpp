#pragma once

#include "IVideoRecorderBackend.hpp"
#include "PreRequisites.h"
#include "VideoFrameRingBuffer.hpp"
#include "VideoRecorderTypes.hpp"

class TE_API VideoRecorder
{
public:
    VideoRecorder() = default;
    ~VideoRecorder();

    VideoRecorder(const VideoRecorder &) = delete;
    VideoRecorder &operator=(const VideoRecorder &) = delete;

    bool Start(const VideoRecordConfig &config);
    bool SubmitFrame(const uint8 *pixels, uint32 width, uint32 height, uint32 strideBytes, uint64 timestampNs = 0);
    bool SubmitAudioSamples(const int16 *pcmData, uint32 frameCount, uint32 channels, uint32 sampleRate);
    void Stop();

    bool IsRecording() const { return m_Stats.bIsRecording; }
    const VideoRecorderStats &GetStats() const { return m_Stats; }
    const VideoRecordConfig &GetConfig() const { return m_Config; }
    const char *GetActiveBackendName() const;

    static TEScope<IVideoRecorderBackend> CreateBackend(EVideoBackend backend);

private:
    bool FlushOneFrame();

    VideoRecordConfig m_Config;
    VideoRecorderStats m_Stats;
    VideoFrameRingBuffer m_RingBuffer;
    TEScope<IVideoRecorderBackend> m_Backend;
};
