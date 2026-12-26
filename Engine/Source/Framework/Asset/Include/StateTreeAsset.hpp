#pragma once

#include "PreRequisites.h"
#include "AI/StateTreeGraph.hpp"
#include "EngineTypes/TEString.hpp"

// Pure-data StateTree asset descriptor stored in AssetWorld ECS chunks.
// Heavy graph nodes remain handle-backed inside the StateTreeGraph ref.
TE_STRUCT()
struct TE_API StateTreeAsset
{
    GENERATED_BODY(StateTreeAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewStateTree";

    TERef<StateTreeGraph> Graph = nullptr;

    StateTreeAsset();
    explicit StateTreeAsset(const TEString &name);

    const TERef<StateTreeGraph> &GetGraph() const { return Graph; }
    void SetGraph(TERef<StateTreeGraph> graph) { Graph = graph; }

    static bool LoadFromFile(StateTreeAsset &outAsset, const TEString &path);
    static bool SaveToFile(const StateTreeAsset &asset, const TEString &path);
};
