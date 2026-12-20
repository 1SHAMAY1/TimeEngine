#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "Reflection/TEReflection.hpp"
#include "TEReplicatedProperty.hpp"

class TE_API NetworkRegistry
{
public:
    static NetworkRegistry &Get()
    {
        static NetworkRegistry s_Instance;
        return s_Instance;
    }

    template <typename ClassType, typename MemberType>
    uint32_t RegisterReplicatedProperty(
        const TEString &className,
        const TEString &propertyName,
        const TEString &typeName,
        size_t offset,
        size_t size,
        uint32_t flags = TEProp_Replicated,
        TEReplicatedProperty::OnRepCallbackFn onRepFn = nullptr)
    {
        auto &props = m_ClassReplicatedProperties[className];
        for (size_t i = 0; i < props.Num(); ++i)
        {
            if (props[i].GetName() == propertyName)
                return props[i].GetSlotIndex();
        }

        uint32_t slotIndex = static_cast<uint32_t>(props.Num());
        TETypeId typeId = TEReflectionRegistry::Get().FindTypeId(typeName);

        TEReplicatedProperty prop(
            propertyName,
            typeName,
            offset,
            size,
            slotIndex,
            [offset, typeId](const void *inst, BitStreamWriter &writer)
            {
                const void *valPtr = static_cast<const uint8_t *>(inst) + offset;
                if (const TENetTypeSerializer *custom = TEReflectionRegistry::Get().FindNetSerializer(typeId))
                {
                    if (custom->SerializeFn)
                    {
                        custom->SerializeFn(valPtr, writer);
                        return;
                    }
                }
                writer.WriteValue<MemberType>(*reinterpret_cast<const MemberType *>(valPtr));
            },
            [offset, typeId](void *inst, BitStreamReader &reader)
            {
                void *valPtr = static_cast<uint8_t *>(inst) + offset;
                if (const TENetTypeSerializer *custom = TEReflectionRegistry::Get().FindNetSerializer(typeId))
                {
                    if (custom->DeserializeFn)
                    {
                        custom->DeserializeFn(valPtr, reader);
                        return;
                    }
                }
                *reinterpret_cast<MemberType *>(valPtr) = reader.ReadValue<MemberType>();
            },
            TEMove(onRepFn),
            flags);

        props.Add(TEMove(prop));
        return slotIndex;
    }

    void AddReplicatedProperty(const TEString &className, const TEReplicatedProperty &prop)
    {
        m_ClassReplicatedProperties[className].Add(prop);
    }

    const TEArray<TEReplicatedProperty> *GetReplicatedProperties(const TEString &className) const
    {
        return m_ClassReplicatedProperties.Find(className);
    }

    const TEReplicatedProperty *FindPropertyBySlot(const TEString &className, uint32_t slotIndex) const
    {
        const auto *props = GetReplicatedProperties(className);
        if (!props)
            return nullptr;
        if (slotIndex < props->Num() && (*props)[slotIndex].GetSlotIndex() == slotIndex)
            return &(*props)[slotIndex];
        for (size_t i = 0; i < props->Num(); ++i)
        {
            if ((*props)[i].GetSlotIndex() == slotIndex)
                return &(*props)[i];
        }
        return nullptr;
    }

    void ClearClass(const TEString &className)
    {
        m_ClassReplicatedProperties.Remove(className);
    }

private:
    TEMap<TEString, TEArray<TEReplicatedProperty>> m_ClassReplicatedProperties;
};
