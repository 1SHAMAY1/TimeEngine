#pragma once

#include "Video/Include/IVideoRecorderBackend.hpp"
#include "PreRequisites.h"

class ImageSequenceBackend final : public IVideoRecorderBackend
{
public:
    ImageSequenceBackend() = default;
    ~ImageSequenceBackend() override;

    bool Open(const VideoRecordConfig &config) override;
    bool WriteFrame(const uint8 *pixels, uint32 width, uint32 height, uint32 strideBytes,
                    uint64 timestampNs) override;
    void Close() override;

    const char *GetBackendName() const override { return "ImageSequence (PPM P6)"; }
    uint64 GetBytesWritten() const override { return m_BytesWritten; }

private:
    TEString m_OutputDirectory;
    uint64 m_FrameIndex = 0;
    uint64 m_BytesWritten = 0;
    bool m_bOpen = false;
    bool m_bFlipVertically = false;
};
