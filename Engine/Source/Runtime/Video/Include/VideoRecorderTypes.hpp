#pragma once

#include "PreRequisites.h"

enum class EVideoBackend : uint8
{
    Auto = 0,
    ImageSequence,
    OpenH264MP4,
    MediaFoundation,
    AVFoundation
};

enum class EVideoPixelFormat : uint8
{
    RGBA8 = 0,
    BGRA8
};

struct VideoRecordConfig
{
    TEString OutputPath;
    uint32 Width = 1280;
    uint32 Height = 720;
    uint32 TargetFps = 60;
    uint32 BitrateBps = 8000000;
    uint32 RingBufferSlots = 4;
    EVideoBackend Backend = EVideoBackend::Auto;
    EVideoPixelFormat PixelFormat = EVideoPixelFormat::RGBA8;
    bool bFlipVertically = false;
    bool bCaptureAudio = false;
    bool bFixedTimestep = true;
};

struct VideoRecorderStats
{
    uint64 FramesCaptured = 0;
    uint64 FramesWritten = 0;
    uint64 DroppedFrames = 0;
    uint64 AudioFramesCaptured = 0;
    uint64 BytesWritten = 0;
    bool bIsRecording = false;
};
