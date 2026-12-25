#include "PreRequisites.h"
#include "Video/Include/VideoRecorder.hpp"

#include "Video/Source/Backends/ImageSequenceBackend.hpp"
#include "Video/Source/Backends/OpenH264MP4Backend.hpp"
#include "Log.h"

VideoRecorder::~VideoRecorder()
{
    Stop();
}

TEScope<IVideoRecorderBackend> VideoRecorder::CreateBackend(EVideoBackend backend)
{
    switch (backend)
    {
    case EVideoBackend::Auto:
    case EVideoBackend::OpenH264MP4:
        return CreateScope<OpenH264MP4Backend>();
    case EVideoBackend::ImageSequence:
        return CreateScope<ImageSequenceBackend>();
    case EVideoBackend::MediaFoundation:
    case EVideoBackend::AVFoundation:
        TE_CORE_ERROR("Requested video backend is not implemented yet.");
        return nullptr;
    default:
        return CreateScope<OpenH264MP4Backend>();
    }
}

bool VideoRecorder::Start(const VideoRecordConfig &config)
{
    if (m_Stats.bIsRecording)
    {
        Stop();
    }

    m_Config = config;
    m_Stats = VideoRecorderStats{};

    m_Backend = CreateBackend(config.Backend);
    if (!m_Backend || !m_Backend->Open(config))
    {
        m_Backend.Reset();
        return false;
    }

    m_RingBuffer.Initialize(config.Width, config.Height, 4, config.RingBufferSlots);
    m_Stats.bIsRecording = true;

    TE_CORE_INFO("VideoRecorder started ({}x{} @ {} fps) using {}", config.Width, config.Height, config.TargetFps,
                 m_Backend->GetBackendName());
    return true;
}

bool VideoRecorder::SubmitFrame(const uint8 *pixels, uint32 width, uint32 height, uint32 strideBytes,
                                uint64 timestampNs)
{
    if (!m_Stats.bIsRecording || !m_Backend || !pixels || width == 0 || height == 0)
    {
        return false;
    }

    VideoFrameSlot *slot = m_RingBuffer.TryAcquireWriteSlot();
    if (!slot)
    {
        if (!FlushOneFrame())
        {
            ++m_Stats.DroppedFrames;
            return false;
        }
        slot = m_RingBuffer.TryAcquireWriteSlot();
        if (!slot)
        {
            ++m_Stats.DroppedFrames;
            return false;
        }
    }

    const uint32 copyStride = strideBytes > 0 ? strideBytes : (width * 4);
    const size_t totalBytes = static_cast<size_t>(copyStride) * static_cast<size_t>(height);
    if (slot->Pixels.Size() < totalBytes)
    {
        slot->Pixels.Resize(totalBytes);
    }

    for (size_t i = 0; i < totalBytes; ++i)
    {
        slot->Pixels[i] = pixels[i];
    }

    slot->Width = width;
    slot->Height = height;
    slot->StrideBytes = copyStride;
    slot->TimestampNs = timestampNs;
    slot->FrameIndex = m_Stats.FramesCaptured;

    m_RingBuffer.CommitWriteSlot();
    ++m_Stats.FramesCaptured;

    FlushOneFrame();
    return true;
}

bool VideoRecorder::SubmitAudioSamples(const int16 *pcmData, uint32 frameCount, uint32 channels, uint32 sampleRate)
{
    if (!m_Stats.bIsRecording || !m_Backend || !m_Config.bCaptureAudio || !pcmData || frameCount == 0)
    {
        return false;
    }

    if (m_Backend->WriteAudioSamples(pcmData, frameCount, channels, sampleRate))
    {
        m_Stats.AudioFramesCaptured += frameCount;
        return true;
    }
    return false;
}

bool VideoRecorder::FlushOneFrame()
{
    const VideoFrameSlot *slot = m_RingBuffer.TryAcquireReadSlot();
    if (!slot || !m_Backend)
    {
        return false;
    }

    const bool ok = m_Backend->WriteFrame(slot->Pixels.Data(), slot->Width, slot->Height, slot->StrideBytes,
                                          slot->TimestampNs);
    m_RingBuffer.ReleaseReadSlot();

    if (ok)
    {
        ++m_Stats.FramesWritten;
        m_Stats.BytesWritten = m_Backend->GetBytesWritten();
    }
    return ok;
}

void VideoRecorder::Stop()
{
    if (!m_Stats.bIsRecording && !m_Backend)
    {
        return;
    }

    while (m_RingBuffer.GetQueuedCount() > 0)
    {
        FlushOneFrame();
    }

    if (m_Backend)
    {
        m_Stats.BytesWritten = m_Backend->GetBytesWritten();
        m_Backend->Close();
        m_Backend.Reset();
    }

    m_RingBuffer.Reset();
    m_Stats.bIsRecording = false;
    TE_CORE_INFO("VideoRecorder stopped: {} captured, {} written, {} dropped.", m_Stats.FramesCaptured,
                 m_Stats.FramesWritten, m_Stats.DroppedFrames);
}

const char *VideoRecorder::GetActiveBackendName() const
{
    return m_Backend ? m_Backend->GetBackendName() : "None";
}
