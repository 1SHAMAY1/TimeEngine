#pragma once

#include "PreRequisites.h"
#include "RenderPackets.hpp"
#include "ECS/ComponentMask.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEString.hpp"

class EntityManager;

using RenderExtractorFn = TEFunction<void(EntityManager &, RenderFrameData &, const ComponentMask *)>;

struct RenderExtractorEntry
{
    TEString Name;
    TEString OwnerPlugin;
    RenderExtractorFn Extract;
};

class TE_API RenderExtractorRegistry
{
public:
    static RenderExtractorRegistry &Get();

    void RegisterExtractor(const TEString &name, RenderExtractorFn fn, const TEString &ownerPlugin = "");
    void UnregisterExtractor(const TEString &name);
    void UnregisterByOwner(const TEString &ownerPlugin);
    const TEArray<RenderExtractorEntry> &GetExtractors() const { return m_Extractors; }

private:
    RenderExtractorRegistry() = default;
    TEArray<RenderExtractorEntry> m_Extractors;
};

class TE_API RenderWorld
{
public:
    RenderWorld();
    ~RenderWorld() = default;

    void BeginExtract();
    void ExtractFrom(EntityManager &em, const ComponentMask *hiddenMask = nullptr);
    void ExtractEntity(EntityManager &em, EntityID entityID, const ComponentMask *hiddenMask = nullptr);
    void SwapBuffers();

    RenderFrameData &GetWriteFrame() { return m_Frames[m_WriteIndex]; }
    const RenderFrameData &GetReadFrame() const { return m_Frames[m_ReadIndex]; }

    static void EnsureBuiltinExtractorsRegistered();

private:
    RenderFrameData m_Frames[2];
    uint32 m_WriteIndex = 0;
    uint32 m_ReadIndex = 1;
};
