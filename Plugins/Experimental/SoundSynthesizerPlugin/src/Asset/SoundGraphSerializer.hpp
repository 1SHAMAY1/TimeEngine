#pragma once

#include "../Graph/SoundGraph.hpp"
#include "EngineTypes/TEString.hpp"
class SoundGraphSerializer
{
public:
    static bool Serialize(TERef<SoundGraph> graph, const TEString &filepath);
    static bool Deserialize(TERef<SoundGraph> graph, const TEString &filepath);
};
