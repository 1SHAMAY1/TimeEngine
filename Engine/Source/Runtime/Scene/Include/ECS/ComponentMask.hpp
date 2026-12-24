#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEBitSet.hpp"
#include "ECS/ComponentTypeID.hpp"

constexpr size_t MaxComponentTypes = 1024;

template <typename... Components> inline TEBitSet<MaxComponentTypes> MakeComponentBitSet()
{
    TEBitSet<MaxComponentTypes> mask;
    if constexpr (sizeof...(Components) > 0)
    {
        ((mask.Set(ComponentTypeID::Get<Components>())), ...);
    }
    return mask;
}
