#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "Graph/PCGGraph.hpp"
#include "EngineTypes/TEString.hpp"

class PCGVolumeComponent : public TComponent
{
public:
    GENERATED_BODY(PCGVolumeComponent)

    TE_PROPERTY(TEString, GraphAssetPath, "PCG Graph Asset", "")
    TE_PROPERTY(float, BoundsWidth, "Bounds Width", 100.0f)
    TE_PROPERTY(float, BoundsHeight, "Bounds Height", 100.0f)
    TE_PROPERTY(int, Seed, "Random Seed", 1337)
    TE_PROPERTY(bool, AutoGenerateOnPlay, "Auto Generate On Play", true)

    PCGVolumeComponent() = default;
    virtual ~PCGVolumeComponent() override = default;

    virtual void OnInitialize() override;
    virtual void Tick(float deltaTime) override;

    bool Generate(TERef<Scene> scene = nullptr);
    void ClearGenerated();

    const PCGGraph &GetRuntimeGraph() const { return m_RuntimeGraph; }
    PCGGraph &GetRuntimeGraph() { return m_RuntimeGraph; }

private:
    PCGGraph m_RuntimeGraph;
    bool m_HasGenerated = false;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(PCGVolumeComponent, "PCG Volume Component")
TE_REGISTER_PROPERTY(PCGVolumeComponent, TEString, GraphAssetPath, "PCG Graph Asset")
TE_REGISTER_PROPERTY(PCGVolumeComponent, float, BoundsWidth, "Bounds Width")
TE_REGISTER_PROPERTY(PCGVolumeComponent, float, BoundsHeight, "Bounds Height")
TE_REGISTER_PROPERTY(PCGVolumeComponent, int, Seed, "Random Seed")
TE_REGISTER_PROPERTY(PCGVolumeComponent, bool, AutoGenerateOnPlay, "Auto Generate On Play")
#endif
