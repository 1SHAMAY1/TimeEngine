#pragma once
#include "PreRequisites.h"
#include "Asset.hpp"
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
    AssetHandle TextureHandle = 0;
    TEString TexturePath;
    TEVector4 UVRect = {0.0f, 0.0f, 1.0f, 1.0f}; // Min U, Min V, Max U, Max V
    float Duration = 0.1f;                       // Duration in seconds
    TEString EventTrigger;                       // Optional event marker (e.g. "Footstep", "HitboxOn")
};

TE_CLASS()
class TE_API FlipBookAnimation : public Asset
{
public:
    GENERATED_BODY(FlipBookAnimation)

    FlipBookAnimation() = default;
    FlipBookAnimation(const TEString &name) : m_Name(name) {}
    virtual ~FlipBookAnimation() override = default;

    // Asset Interface Overrides
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return s_AssetType; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }
    virtual TEString GetDefaultExtension() const override { return ".teflipbook"; }
    virtual TEString GetDefaultIconPath() const override { return "Resources/Editor/Icons/Assets/2D/FlipBookIcon.png"; }

    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    FlipBookLoopMode GetLoopMode() const { return m_LoopMode; }
    void SetLoopMode(FlipBookLoopMode mode) { m_LoopMode = mode; }

    float GetFramesPerSecond() const { return m_FramesPerSecond; }
    void SetFramesPerSecond(float fps) { m_FramesPerSecond = fps > 0.0f ? fps : 12.0f; }

    const TEArray<FlipBookFrame> &GetFrames() const { return m_Frames; }
    TEArray<FlipBookFrame> &GetFrames() { return m_Frames; }
    size_t GetFrameCount() const { return m_Frames.Size(); }

    void AddFrame(const FlipBookFrame &frame) { m_Frames.Add(frame); }
    void RemoveFrame(size_t index)
    {
        if (index < m_Frames.Size())
            m_Frames.RemoveAt(index);
    }
    void ClearFrames() { m_Frames.Clear(); }

    const FlipBookFrame *GetFrame(size_t index) const
    {
        if (index < m_Frames.Size())
            return &m_Frames[index];
        return nullptr;
    }

    FlipBookFrame *GetFrame(size_t index)
    {
        if (index < m_Frames.Size())
            return &m_Frames[index];
        return nullptr;
    }

    float GetTotalDuration() const
    {
        float total = 0.0f;
        for (size_t i = 0; i < m_Frames.Size(); ++i)
        {
            total += m_Frames[i].Duration;
        }
        return total;
    }

    int GetFrameIndexAtTime(float time) const;
    const FlipBookFrame *GetFrameAtTime(float time) const;

    bool SaveToFile(const TEString &filePath);
    bool LoadFromFile(const TEString &filePath);

private:
    inline static const TEString s_AssetType = "FlipBookAnimation";
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewFlipBook";
    TEString m_Description = "2D FlipBook Animation Asset";
    FlipBookLoopMode m_LoopMode = FlipBookLoopMode::Looping;
    float m_FramesPerSecond = 12.0f;
    TEArray<FlipBookFrame> m_Frames;
};
