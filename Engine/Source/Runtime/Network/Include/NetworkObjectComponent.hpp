#pragma once

#include "PreRequisites.h"
#include "TComponent.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "BitStream.hpp"
#include "NetworkRegistry.hpp"

using NetId = uint32_t;
using ClientId = uint16_t;

// ============================================================================
// Network Entity Roles (UE5-Style 3-Role Paradigm)
// ============================================================================
enum class ENetworkRole : uint8_t
{
    None = 0,
    Authority,        // Server/Host authoritative entity owning world truth
    AutonomousProxy,  // Local controlling player entity running client prediction
    SimulatedProxy    // Remote peer entity running snapshot interpolation
};

// ============================================================================
// Network Object Component
// ============================================================================
class TE_API NetworkObjectComponent : public TComponent
{
public:
    NetId NetworkId = 0;
    ClientId OwnerClientId = 0;
    ENetworkRole Role = ENetworkRole::None;
    uint64_t DirtyMask = 0;

    // Authority and Ownership Helpers
    bool HasAuthority() const { return Role == ENetworkRole::Authority; }
    bool IsLocalPlayer() const { return Role == ENetworkRole::AutonomousProxy; }
    bool IsServer() const { return Role == ENetworkRole::Authority; }

    // Initializes target metadata for push-dirty replication (zero shadow buffer)
    void InitializeTarget(const TEString& targetClassName, void* componentInstance, size_t instanceSize)
    {
        m_TargetClassName = targetClassName;
        m_InstancePtr = componentInstance;
        m_InstanceSize = instanceSize;
    }

    void MarkPropertyDirty(uint32_t slotIndex)
    {
        if (slotIndex < 64)
            DirtyMask |= (uint64_t(1) << slotIndex);
    }

    // Serializes only dirty properties into outgoing bitstream
    void SerializeDirty(BitStreamWriter& writer)
    {
        writer.WriteBits(DirtyMask, 64);
        if (m_TargetClassName.IsEmpty() || !m_InstancePtr || DirtyMask == 0) return;

        const auto* repProps = NetworkRegistry::Get().GetReplicatedProperties(m_TargetClassName);
        if (!repProps) return;

        for (size_t i = 0; i < repProps->Size(); ++i)
        {
            const auto& prop = (*repProps)[i];
            if ((DirtyMask & (uint64_t(1) << prop.GetSlotIndex())) != 0)
            {
                prop.Serialize(m_InstancePtr, writer);
            }
        }
        DirtyMask = 0;
    }

    // Deserializes dirty properties received from authoritative server
    void Deserialize(BitStreamReader& reader)
    {
        uint64_t incomingDirtyMask = reader.ReadBits(64);
        if (m_TargetClassName.IsEmpty() || !m_InstancePtr || incomingDirtyMask == 0) return;

        const auto* repProps = NetworkRegistry::Get().GetReplicatedProperties(m_TargetClassName);
        if (!repProps) return;

        for (size_t i = 0; i < repProps->Size(); ++i)
        {
            const auto& prop = (*repProps)[i];
            if ((incomingDirtyMask & (uint64_t(1) << prop.GetSlotIndex())) != 0)
            {
                prop.Deserialize(m_InstancePtr, reader, nullptr);
            }
        }
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
    inline static const TEString StaticClassName = "NetworkObjectComponent";

private:
    TEString m_TargetClassName;
    void* m_InstancePtr = nullptr;
    size_t m_InstanceSize = 0;
};
