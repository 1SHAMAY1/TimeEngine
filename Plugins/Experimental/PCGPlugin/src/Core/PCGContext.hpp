#pragma once

#include "Core/PCGPointData.hpp"
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEThreading.hpp"

class Scene;

struct PCGExecutionContext
{
    uint32_t Seed = 1337;
    TEVector BoundsMin = {-50.0f, -50.0f, 0.0f};
    TEVector BoundsMax = {50.0f, 50.0f, 0.0f};
    TEVector Origin = {0.0f, 0.0f, 0.0f};

    Scene *TargetScene = nullptr;
    uint32_t TargetEntityID = 0;

    TEAtomic<bool> Cancelled{false};

    // Cache of output point datasets per Pin ID
    TEMap<uint64_t, PCGPointDataRef> PinDataCache;

    PCGExecutionContext() = default;
    PCGExecutionContext(uint32_t seed, const TEVector &bMin, const TEVector &bMax, Scene *scene = nullptr)
        : Seed(seed), BoundsMin(bMin), BoundsMax(bMax), TargetScene(scene)
    {
    }

    void SetPinData(uint64_t pinId, PCGPointDataRef data) { PinDataCache[pinId] = data; }

    PCGPointDataRef GetPinData(uint64_t pinId) const
    {
        auto it = PinDataCache.Find(pinId);
        if (it != nullptr)
            return *it;
        return nullptr;
    }

    void ClearCache() { PinDataCache.Clear(); }

    float RandomFloat(float minVal = 0.0f, float maxVal = 1.0f)
    {
        return ::RandomFloat(minVal, maxVal);
    }

    int RandomInt(int minVal, int maxVal)
    {
        return ::RandomInt(minVal, maxVal);
    }
};
