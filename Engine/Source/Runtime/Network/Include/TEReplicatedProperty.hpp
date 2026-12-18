#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "BitStream.hpp"

class TE_API TEReplicatedProperty
{
public:
    using OnRepCallbackFn = TEFunction<void(void* instance, const void* oldValue)>;
    using SerializePropertyFn = TEFunction<void(const void* instance, BitStreamWriter& writer)>;
    using DeserializePropertyFn = TEFunction<void(void* instance, BitStreamReader& reader)>;

    TEReplicatedProperty() = default;
    TEReplicatedProperty(
        const TEString& name,
        const TEString& typeName,
        size_t offset,
        size_t size,
        uint8_t slotIndex,
        SerializePropertyFn serializeFn,
        DeserializePropertyFn deserializeFn,
        OnRepCallbackFn onRepFn = nullptr)
        : m_Name(name),
          m_TypeName(typeName),
          m_Offset(offset),
          m_Size(size),
          m_SlotIndex(slotIndex),
          m_SerializeFn(serializeFn),
          m_DeserializeFn(deserializeFn),
          m_OnRepFn(onRepFn)
    {
    }

    const TEString& GetName() const { return m_Name; }
    const TEString& GetTypeName() const { return m_TypeName; }
    size_t GetOffset() const { return m_Offset; }
    size_t GetSize() const { return m_Size; }
    uint8_t GetSlotIndex() const { return m_SlotIndex; }
    bool HasOnRep() const { return m_OnRepFn != nullptr; }

    void Serialize(const void* instance, BitStreamWriter& writer) const
    {
        if (m_SerializeFn && instance)
        {
            m_SerializeFn(instance, writer);
        }
    }

    void Deserialize(void* instance, BitStreamReader& reader, void* shadowBuffer) const
    {
        if (!instance || !m_DeserializeFn) return;

        void* propLocation = static_cast<void*>(static_cast<uint8_t*>(instance) + m_Offset);

        TEArray<uint8_t> oldValue;
        if (m_OnRepFn)
        {
            oldValue.Resize(m_Size);
            TEMemory::Copy(oldValue.Data(), propLocation, m_Size);
        }

        m_DeserializeFn(instance, reader);

        if (m_OnRepFn && TEMemory::Compare(oldValue.Data(), propLocation, m_Size) != 0)
        {
            m_OnRepFn(instance, oldValue.Data());
        }

        if (shadowBuffer)
        {
            void* shadowPropLocation = static_cast<void*>(static_cast<uint8_t*>(shadowBuffer) + m_Offset);
            TEMemory::Copy(shadowPropLocation, propLocation, m_Size);
        }
    }

private:
    TEString m_Name;
    TEString m_TypeName;
    size_t m_Offset = 0;
    size_t m_Size = 0;
    uint8_t m_SlotIndex = 0;
    SerializePropertyFn m_SerializeFn;
    DeserializePropertyFn m_DeserializeFn;
    OnRepCallbackFn m_OnRepFn;
};
