#pragma once

#include "EngineTypes/TEArray.hpp"
#include "MathEngine.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"
#include "Framebuffer.hpp"

enum class EToneMappingMode : uint8_t
{
    None = 0,
    Reinhard = 1,
    ACES = 2
};

struct PostProcessSettings
{
    bool Enabled = false;
    bool BloomEnabled = true;
    float BloomThreshold = 1.0f;
    float BloomIntensity = 0.45f;
    int BloomMipPasses = 4;
    float Exposure = 1.0f;
    EToneMappingMode ToneMapping = EToneMappingMode::ACES;
    float Saturation = 1.0f;
    float Contrast = 1.0f;
    TEVector4 ColorTint = {1.0f, 1.0f, 1.0f, 1.0f};
};

class TE_API PostProcessStack
{
public:
    PostProcessStack() = default;
    ~PostProcessStack();

    void SetSettings(const PostProcessSettings &settings) { m_Settings = settings; }
    const PostProcessSettings &GetSettings() const { return m_Settings; }
    PostProcessSettings &GetSettings() { return m_Settings; }

    void BeginFrame(uint32_t width, uint32_t height);
    bool Execute(const TERef<Framebuffer> &source, const TERef<Framebuffer> &target);
    void EndFrame();
    void Shutdown();

    bool IsInitialized() const { return m_Initialized; }

private:
    PostProcessSettings m_Settings;
    bool m_Initialized = false;
    uint32_t m_Width = 0;
    uint32_t m_Height = 0;

    TERef<Framebuffer> m_HDRTarget;
    TEArray<TERef<Framebuffer>> m_BloomMipTargets;
};
