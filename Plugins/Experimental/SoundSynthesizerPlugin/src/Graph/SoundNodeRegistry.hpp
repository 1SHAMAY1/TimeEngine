#pragma once

#include "Nodes/DSPNodes.hpp"
#include "Nodes/TriggerSequencerNode.hpp"
#include "Nodes/WavePlayerNode.hpp"
#include "EngineTypes/TEFunction.hpp"

struct SoundNodeInfo
{
    TEString TypeName;
    TEString Category;
    TEFunction<TERef<SoundGraphNode>()> Factory;
};

class SoundNodeRegistry
{
public:
    static void RegisterNode(const TEString &typeName, const TEString &category,
                             TEFunction<TERef<SoundGraphNode>()> factory);

    static TERef<SoundGraphNode> CreateNode(const TEString &typeName);
    static const TEMap<TEString, SoundNodeInfo> &GetRegisteredNodes();
    static void InitializeDefaults();
};
