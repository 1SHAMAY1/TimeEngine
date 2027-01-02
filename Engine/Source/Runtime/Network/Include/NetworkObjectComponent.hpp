#pragma once

#include "PreRequisites.h"
#include "ECS/ComponentTypeID.hpp"
#include "ECS/EntityHandle.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "Reflection/TETypeIds.hpp"
#include "BitStream.hpp"
#include "NetworkRegistry.hpp"

using NetId = uint32_t;
using ClientId = uint16_t;

enum class ENetworkRole : uint8_t
{
    None = 0,
    Authority,
    AutonomousProxy,
    SimulatedProxy
};

class TE_API NetworkObjectComponent
{
public:
    NetId NetworkId = 0;
    ClientId OwnerClientId = 0;
    ENetworkRole Role = ENetworkRole::None;
    TEInlineBitset DirtyMask;
    TEVector2 WorldPosition = {0.0f, 0.0f};
    int32_t RelevancyCellRadius = 1;
    bool AlwaysRelevant = false;
    bool IsInDirtyList = false;
    uint32_t NetPriority = 1;

    bool HasAuthority() const { return Role == ENetworkRole::Authority; }
    bool IsLocalPlayer() const { return Role == ENetworkRole::AutonomousProxy; }
    bool IsServer() const { return Role == ENetworkRole::Authority; }
    bool HasDirtyProperties() const { return DirtyMask.IsAnySet(); }
    const TEString &GetTargetClassName() const { return m_TargetClassName; }
    ComponentID GetTargetComponentID() const { return m_TargetComponentID; }

    void InitializeTarget(const TEString &targetClassName, ComponentID targetComponentID, size_t instanceSize = 0)
    {
        m_TargetClassName = targetClassName;
        m_TargetComponentID = targetComponentID;
        m_InstanceSize = instanceSize;
    }

    void MarkPropertyDirty(uint32_t slotIndex) { DirtyMask.SetBit(slotIndex); }

    void ClearDirty() { DirtyMask.ClearAll(); }

    // Serializes only dirty properties matching client visibility flags. Returns count written.
    uint32_t SerializeFiltered(BitStreamWriter &writer, ClientId clientId, bool isInitialBaseline,
                               const void *instancePtr) const
    {
        if (m_TargetClassName.IsEmpty() || !instancePtr)
        {
            writer.WriteValue<uint32_t>(0u);
            return 0;
        }

        const auto *repProps = NetworkRegistry::Get().GetReplicatedProperties(m_TargetClassName);
        if (!repProps || repProps->IsEmpty())
        {
            writer.WriteValue<uint32_t>(0u);
            return 0;
        }

        const bool isOwner = (clientId == OwnerClientId);
        TEInlineBitset sendMask;
        uint32_t count = 0;

        if (isInitialBaseline)
        {
            for (size_t i = 0; i < repProps->Num(); ++i)
            {
                const auto &prop = (*repProps)[i];
                if (prop.ShouldReplicateToClient(isOwner, true))
                {
                    sendMask.SetBit(prop.GetSlotIndex());
                    ++count;
                }
            }
        }
        else
        {
            DirtyMask.ForEachSetBit(
                [&](uint32_t slot)
                {
                    const auto *prop = NetworkRegistry::Get().FindPropertyBySlot(m_TargetClassName, slot);
                    if (prop && prop->ShouldReplicateToClient(isOwner, false))
                    {
                        sendMask.SetBit(slot);
                        ++count;
                    }
                });
        }

        if (count == 0)
        {
            writer.WriteValue<uint32_t>(0u);
            return 0;
        }

        uint32_t wordCount = sendMask.GetWordCount();
        writer.WriteValue<uint32_t>(wordCount);
        for (uint32_t w = 0; w < wordCount; ++w)
            writer.WriteValue<uint64_t>(sendMask.GetWord(w));

        sendMask.ForEachSetBit(
            [&](uint32_t slot)
            {
                if (const auto *prop = NetworkRegistry::Get().FindPropertyBySlot(m_TargetClassName, slot))
                    prop->Serialize(const_cast<void *>(instancePtr), writer);
            });
        return count;
    }

    // Convenience direct delta serializer (used in unit tests or custom broadcasts).
    void SerializeDirty(BitStreamWriter &writer, const void *instancePtr)
    {
        SerializeFiltered(writer, OwnerClientId, false, instancePtr);
        DirtyMask.ClearAll();
    }

    void Deserialize(BitStreamReader &reader, void *instancePtr)
    {
        uint32_t wordCount = reader.ReadValue<uint32_t>();
        if (wordCount == 0)
            return;

        TEInlineBitset incomingMask;
        for (uint32_t w = 0; w < wordCount; ++w)
            incomingMask.SetWord(w, reader.ReadValue<uint64_t>());

        if (m_TargetClassName.IsEmpty() || !instancePtr)
            return;

        incomingMask.ConsumeSetBits(
            [&](uint32_t slot)
            {
                if (const auto *prop = NetworkRegistry::Get().FindPropertyBySlot(m_TargetClassName, slot))
                    prop->Deserialize(instancePtr, reader);
            });
    }

    inline static const TEStringView StaticClassName = "NetworkObjectComponent";

private:
    TEString m_TargetClassName;
    ComponentID m_TargetComponentID = NullComponentID;
    size_t m_InstanceSize = 0;
};
