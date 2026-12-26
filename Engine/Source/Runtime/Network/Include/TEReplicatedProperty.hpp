#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "Reflection/TETypeIds.hpp"
#include "BitStream.hpp"

class TE_API TEReplicatedProperty
{
public:
    using OnRepCallbackFn = TEFunction<void(void *instance, const void *oldValue)>;
    using SerializePropertyFn = TEFunction<void(const void *instance, BitStreamWriter &writer)>;
    using DeserializePropertyFn = TEFunction<void(void *instance, BitStreamReader &reader)>;

    TEReplicatedProperty() = default;
    TEReplicatedProperty(const TEString &name, const TEString &typeName, size_t offset, size_t size, uint32_t slotIndex,
                         SerializePropertyFn serializeFn, DeserializePropertyFn deserializeFn,
                         OnRepCallbackFn onRepFn = nullptr, uint32_t flags = TEProp_Replicated)
        : m_Name(name), m_TypeName(typeName), m_Offset(offset), m_Size(size), m_SlotIndex(slotIndex),
          m_Flags(flags | TEProp_Replicated), m_SerializeFn(TEMove(serializeFn)),
          m_DeserializeFn(TEMove(deserializeFn)), m_OnRepFn(TEMove(onRepFn))
    {
        if (m_OnRepFn)
            m_Flags |= TEProp_OnRep;
    }

    const TEString &GetName() const { return m_Name; }
    const TEString &GetTypeName() const { return m_TypeName; }
    size_t GetOffset() const { return m_Offset; }
    size_t GetSize() const { return m_Size; }
    uint32_t GetSlotIndex() const { return m_SlotIndex; }
    uint32_t GetFlags() const { return m_Flags; }
    bool HasFlag(uint32_t flag) const { return (m_Flags & flag) != 0; }
    bool HasOnRep() const { return m_OnRepFn != nullptr; }
    bool IsUnreliable() const { return HasFlag(TEProp_Unreliable); }
    bool IsReliable() const { return !IsUnreliable(); }
    bool IsServerOnly() const { return HasFlag(TEProp_ServerOnly); }

    bool ShouldReplicateToClient(bool isOwner, bool isInitialBaseline) const
    {
        if (HasFlag(TEProp_ServerOnly))
            return false;
        if (HasFlag(TEProp_InitialOnly) && !isInitialBaseline)
            return false;
        if (HasFlag(TEProp_OwnerOnly) && !isOwner)
            return false;
        if (HasFlag(TEProp_SkipOwner) && isOwner)
            return false;
        return true;
    }

    void Serialize(const void *instance, BitStreamWriter &writer) const
    {
        if (m_SerializeFn && instance)
            m_SerializeFn(instance, writer);
    }

    // Zero heap allocations for all properties <= 64 bytes (primitives, enums, vectors, colors, handles).
    void Deserialize(void *instance, BitStreamReader &reader) const
    {
        if (!instance || !m_DeserializeFn)
            return;

        if (!m_OnRepFn || m_Size == 0)
        {
            m_DeserializeFn(instance, reader);
            return;
        }

        void *propLocation = static_cast<void *>(static_cast<uint8_t *>(instance) + m_Offset);
        if (m_Size <= 64)
        {
            alignas(16) uint8_t stackOld[64];
            TEMemory::Copy(stackOld, propLocation, m_Size);
            m_DeserializeFn(instance, reader);
            if (TEMemory::Compare(stackOld, propLocation, m_Size) != 0)
                m_OnRepFn(instance, stackOld);
        }
        else
        {
            TEArray<uint8_t> heapOld;
            heapOld.Resize(m_Size);
            TEMemory::Copy(heapOld.Data(), propLocation, m_Size);
            m_DeserializeFn(instance, reader);
            if (TEMemory::Compare(heapOld.Data(), propLocation, m_Size) != 0)
                m_OnRepFn(instance, heapOld.Data());
        }
    }

private:
    TEString m_Name;
    TEString m_TypeName;
    size_t m_Offset = 0;
    size_t m_Size = 0;
    uint32_t m_SlotIndex = 0;
    uint32_t m_Flags = TEProp_Replicated;
    SerializePropertyFn m_SerializeFn;
    DeserializePropertyFn m_DeserializeFn;
    OnRepCallbackFn m_OnRepFn;
};
