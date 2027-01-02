#pragma once

#include "PreRequisites.h"
#include "VideoRecorderTypes.hpp"

class TE_API IVideoRecorderBackend
{
public:
    virtual ~IVideoRecorderBackend() = default;

    virtual bool Open(const VideoRecordConfig &config) = 0;
    virtual bool WriteFrame(const uint8 *pixels, uint32 width, uint32 height, uint32 strideBytes,
                            uint64 timestampNs) = 0;
    virtual bool WriteAudioSamples(const int16 *pcmData, uint32 frameCount, uint32 channels, uint32 sampleRate)
    {
        (void)pcmData;
        (void)frameCount;
        (void)channels;
        (void)sampleRate;
        return true;
    }
    virtual void Close() = 0;

    virtual const char *GetBackendName() const = 0;
    virtual uint64 GetBytesWritten() const { return 0; }
};
