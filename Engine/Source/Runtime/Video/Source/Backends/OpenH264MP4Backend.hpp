#pragma once

#include "Video/Include/IVideoRecorderBackend.hpp"
#include "PreRequisites.h"

class OpenH264MP4Backend final : public IVideoRecorderBackend
{
public:
    OpenH264MP4Backend() = default;
    ~OpenH264MP4Backend() override;

    bool Open(const VideoRecordConfig &config) override;
    bool WriteFrame(const uint8 *pixels, uint32 width, uint32 height, uint32 strideBytes,
                    uint64 timestampNs) override;
    bool WriteAudioSamples(const int16 *pcmData, uint32 frameCount, uint32 channels, uint32 sampleRate) override;
    void Close() override;

    const char *GetBackendName() const override { return "OpenH264 + minimp4 (MP4)"; }
    uint64 GetBytesWritten() const override { return m_BytesWritten; }

    static bool IsCompiledIn();

private:
    TEString m_OutputPath;
    uint32 m_Width = 0;
    uint32 m_Height = 0;
    uint32 m_TargetFps = 60;
    uint64 m_FrameIndex = 0;
    uint64 m_BytesWritten = 0;
    bool m_bOpen = false;
    void *m_Encoder = nullptr;
    void *m_Muxer = nullptr;
    TEArray<uint8> m_I420Buffer;
};
