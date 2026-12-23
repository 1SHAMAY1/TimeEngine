#pragma once

#include "Core/Lighting2DTypes.hpp"
#include "EngineTypes/TEArray.hpp"
#include "PreRequisites.h"
#include "Framebuffer.hpp"

struct ShadowCaster2DData
{
    EShadowCasterType Type = EShadowCasterType::BoundingBox;
    TEVector2 Position = {0.0f, 0.0f};
    TEVector2 HalfExtents = {16.0f, 16.0f};
    float Radius = 16.0f;
    bool CastsShadows = true;
};

struct Lighting2DPassStats
{
    uint32_t LightCount = 0;
    uint32_t CasterCount = 0;
    uint32_t JumpFloodSteps = 0;
    ELightingTechnique Technique = ELightingTechnique::SDFRayTracing;
};

class Lighting2DPipeline
{
public:
    Lighting2DPipeline() = default;
    ~Lighting2DPipeline();

    void SetTechnique(ELightingTechnique technique) { m_Technique = technique; }
    ELightingTechnique GetTechnique() const { return m_Technique; }

    void BeginFrame(uint32_t width, uint32_t height);
    void Execute(const TEArray<Light2DData> &lights, const TEArray<ShadowCaster2DData> &casters);
    void EndFrame();

    const Lighting2DPassStats &GetStats() const { return m_Stats; }
    TERef<Framebuffer> GetLightingTarget() const { return m_LightingTarget; }

private:
    void ExecuteGBufferPass(const TEArray<ShadowCaster2DData> &casters);
    void ExecuteJumpFloodSDFPass();
    void ExecuteLightingResolvePass(const TEArray<Light2DData> &lights);

    ELightingTechnique m_Technique = ELightingTechnique::SDFRayTracing;
    uint32_t m_Width = 0;
    uint32_t m_Height = 0;
    Lighting2DPassStats m_Stats;

    TERef<Framebuffer> m_OccluderTarget;
    TERef<Framebuffer> m_EmissiveTarget;
    TERef<Framebuffer> m_SDFPingTarget;
    TERef<Framebuffer> m_SDFPongTarget;
    TERef<Framebuffer> m_LightingTarget;
};
