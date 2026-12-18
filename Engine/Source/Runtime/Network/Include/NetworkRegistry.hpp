#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "TEReplicatedProperty.hpp"

class TE_API NetworkRegistry
{
public:
    static NetworkRegistry& Get()
    {
        static NetworkRegistry s_Instance;
        return s_Instance;
    }

    template <typename ClassType, typename MemberType>
    void RegisterReplicatedProperty(
        const TEString& className,
        const TEString& propertyName,
        const TEString& typeName,
        size_t offset,
        size_t size,
        uint8_t slotIndex,
        TEReplicatedProperty::OnRepCallbackFn onRepFn = nullptr)
    {
        TEReplicatedProperty prop(
            propertyName,
            typeName,
            offset,
            size,
            slotIndex,
            [offset](const void* inst, BitStreamWriter& writer)
            {
                const auto* obj = reinterpret_cast<const ClassType*>(inst);
                const auto* valPtr = reinterpret_cast<const MemberType*>(reinterpret_cast<const uint8_t*>(obj) + offset);
                // Specialized serialization for known types or raw values
                writer.WriteValue<MemberType>(*valPtr);
            },
            [offset](void* inst, BitStreamReader& reader)
            {
                auto* obj = reinterpret_cast<ClassType*>(inst);
                auto* valPtr = reinterpret_cast<MemberType*>(reinterpret_cast<uint8_t*>(obj) + offset);
                *valPtr = reader.ReadValue<MemberType>();
            },
            onRepFn
        );

        m_ClassReplicatedProperties[className].Add(prop);
    }

    void AddReplicatedProperty(const TEString& className, const TEReplicatedProperty& prop)
    {
        m_ClassReplicatedProperties[className].Add(prop);
    }

    const TEArray<TEReplicatedProperty>* GetReplicatedProperties(const TEString& className) const
    {
        return m_ClassReplicatedProperties.Find(className);
    }

private:
    TEMap<TEString, TEArray<TEReplicatedProperty>> m_ClassReplicatedProperties;
};
