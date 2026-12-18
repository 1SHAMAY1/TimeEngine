#pragma once

#include "PreRequisites.h"
#include "NetworkRegistry.hpp"

// Replicated Property Macros matching T_PROPERTY
#define T_REPLICATED_PROPERTY(Type, Name, DisplayName, DefaultVal) \
    T_PROPERTY(Type, Name, DisplayName, DefaultVal)

#define T_REPLICATED_PROPERTY_NOTIFY(Type, Name, DisplayName, DefaultVal, OnRepFunc) \
    T_PROPERTY(Type, Name, DisplayName, DefaultVal)

#define T_REGISTER_REPLICATED_PROPERTY(Class, Type, PropertyName, DisplayName, SlotIdx) \
    inline static bool s_##Class##_##PropertyName##_NetReg = []() { \
        ::NetworkRegistry::Get().AddReplicatedProperty(#Class, ::TEReplicatedProperty( \
            #PropertyName, #Type, offsetof(Class, PropertyName), sizeof(Type), SlotIdx, \
            [](const void* inst, ::BitStreamWriter& writer) { \
                const auto* obj = reinterpret_cast<const Class*>(inst); \
                writer.WriteValue<Type>(obj->PropertyName); \
            }, \
            [](void* inst, ::BitStreamReader& reader) { \
                auto* obj = reinterpret_cast<Class*>(inst); \
                obj->PropertyName = reader.ReadValue<Type>(); \
            }, \
            nullptr \
        )); \
        return true; \
    }();

#define T_REGISTER_REPLICATED_PROPERTY_NOTIFY(Class, Type, PropertyName, DisplayName, SlotIdx, OnRepFunc) \
    inline static bool s_##Class##_##PropertyName##_NetReg = []() { \
        ::NetworkRegistry::Get().AddReplicatedProperty(#Class, ::TEReplicatedProperty( \
            #PropertyName, #Type, offsetof(Class, PropertyName), sizeof(Type), SlotIdx, \
            [](const void* inst, ::BitStreamWriter& writer) { \
                const auto* obj = reinterpret_cast<const Class*>(inst); \
                writer.WriteValue<Type>(obj->PropertyName); \
            }, \
            [](void* inst, ::BitStreamReader& reader) { \
                auto* obj = reinterpret_cast<Class*>(inst); \
                obj->PropertyName = reader.ReadValue<Type>(); \
            }, \
            [](void* inst, const void* oldValPtr) { \
                auto* obj = reinterpret_cast<Class*>(inst); \
                const auto& oldVal = *reinterpret_cast<const Type*>(oldValPtr); \
                obj->OnRepFunc(oldVal); \
            } \
        )); \
        return true; \
    }();
