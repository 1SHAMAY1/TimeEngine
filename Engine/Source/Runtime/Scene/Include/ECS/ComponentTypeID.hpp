#pragma once
#include <cstdint>
#include "EngineTypes/TENumeric.hpp"
#include "EngineTypes/TEPlumbing.hpp"

using ComponentID = uint32_t;
inline constexpr ComponentID NullComponentID = TECast<ComponentID>(-1);

struct ComponentTypeID
{
    static ComponentID GetNextID()
    {
        static ComponentID s_Counter = 0;
        return s_Counter++;
    }

    template <typename T> static ComponentID Get()
    {
        using CleanT = TERemoveRef_t<T>;
        static const ComponentID s_ID = GetNextID();
        return s_ID;
    }
};
