#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MathUtils.hpp"

enum class FlipBookLoopMode
{
    Looping = 0,
    Once = 1,
    PingPong = 2
};

struct FlipBookFrame
{
    AssetHandle TextureHandle = NullAssetHandle;
    TEString TexturePath;
    TEVector4 UVRect = {0.0f, 0.0f, 1.0f, 1.0f}; // Min U, Min V, Max U, Max V
    float32 Duration = 0.1f;                     // Duration in seconds
    TEString EventTrigger;                       // Optional event marker (e.g. "Footstep", "HitboxOn")
};

// Pure-data 2D FlipBook Animation asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API FlipBookAnimation
{
    GENERATED_BODY(FlipBookAnimation)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewFlipBook";
    TE_PROPERTY(DisplayName = "Frames Per Second")
    float32 FramesPerSecond = 12.0f;

    FlipBookLoopMode LoopMode = FlipBookLoopMode::Looping;
    TEArray<FlipBookFrame> Frames;

    FlipBookAnimation() = default;
    explicit FlipBookAnimation(const TEString &name) : Name(name) {}

    const TEString &GetName() const { return Name; }
    void SetName(const TEString &name) { Name = name; }

    FlipBookLoopMode GetLoopMode() const { return LoopMode; }
    void SetLoopMode(FlipBookLoopMode mode) { LoopMode = mode; }

    float32 GetFramesPerSecond() const { return FramesPerSecond; }
    void SetFramesPerSecond(float32 fps) { FramesPerSecond = fps > 0.0f ? fps : 12.0f; }

    const TEArray<FlipBookFrame> &GetFrames() const { return Frames; }
    TEArray<FlipBookFrame> &GetFrames() { return Frames; }
    size_t GetFrameCount() const { return Frames.Size(); }

    void AddFrame(const FlipBookFrame &frame) { Frames.Add(frame); }
    void RemoveFrame(size_t index)
    {
        if (index < Frames.Size())
            Frames.RemoveAt(index);
    }
    void ClearFrames() { Frames.Clear(); }

    const FlipBookFrame *GetFrame(size_t index) const
    {
        if (index < Frames.Size())
            return &Frames[index];
        return nullptr;
    }

    FlipBookFrame *GetFrame(size_t index)
    {
        if (index < Frames.Size())
            return &Frames[index];
        return nullptr;
    }

    float32 GetTotalDuration() const
    {
        float32 total = 0.0f;
        for (size_t i = 0; i < Frames.Size(); ++i)
        {
            total += Frames[i].Duration;
        }
        return total;
    }

    int32 GetFrameIndexAtTime(float32 time) const;
    const FlipBookFrame *GetFrameAtTime(float32 time) const;

    bool SaveToFile(const TEString &filePath) const { return SaveToFile(*this, filePath); }
    bool LoadFromFile(const TEString &filePath) { return LoadFromFile(*this, filePath); }

    static bool SaveToFile(const FlipBookAnimation &asset, const TEString &filePath);
    static bool LoadFromFile(FlipBookAnimation &outAsset, const TEString &filePath);
};
