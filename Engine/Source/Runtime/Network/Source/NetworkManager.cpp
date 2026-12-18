#include "PreRequisites.h"
#include "NetworkManager.hpp"
#include "BitStream.hpp"

NetworkManager::NetworkManager(TERef<ITransport> transport)
    : m_Transport(transport)
{
}

NetworkManager::~NetworkManager()
{
    Shutdown();
}

bool NetworkManager::StartHost(uint16_t port, uint16_t maxClients)
{
    if (!m_Transport) return false;
    auto res = m_Transport->StartServer(port, maxClients);
    return res.IsOk();
}

bool NetworkManager::StartServer(uint16_t port, uint16_t maxClients)
{
    if (!m_Transport) return false;
    auto res = m_Transport->StartServer(port, maxClients);
    return res.IsOk();
}

bool NetworkManager::StartClient(const TEString& serverIp, uint16_t port)
{
    if (!m_Transport) return false;
    auto res = m_Transport->ConnectClient(serverIp, port);
    return res.IsOk();
}

void NetworkManager::Shutdown()
{
    if (m_Transport)
    {
        m_Transport->Shutdown();
    }
    m_NetworkObjects.Clear();
}

void NetworkManager::OnFixedTick(float deltaFixedTime)
{
    m_CurrentTick++;

    if (!m_Transport) return;

    // 1. Poll Inbound network packets
    m_Transport->PollEvents([this](const NetEvent& evt)
    {
        HandleInboundPacket(evt);
    });

    // 2. If Server / Host, poll dirty variables on registered entities & broadcast
    if (m_Transport->IsServer())
    {
        for (auto& pair : m_NetworkObjects)
        {
            NetworkObjectComponent* obj = pair.second;
            if (obj && obj->HasAuthority())
            {
                obj->PollDirtyProperties();
                if (obj->DirtyMask != 0)
                {
                    BitStreamWriter writer;
                    writer.WriteValue<uint32_t>(m_CurrentTick);
                    writer.WriteValue<NetId>(obj->NetworkId);
                    obj->SerializeDirty(writer);

                    // Broadcast delta packet to client
                    m_Transport->SendPacket(1, ENetChannel::UnreliableSequenced, writer.GetData(), writer.GetByteLength());
                }
            }
        }
    }
}

NetId NetworkManager::RegisterNetworkObject(NetworkObjectComponent* netObj, ClientId owner)
{
    if (!netObj) return 0;

    NetId assignedId = m_NextNetId++;
    netObj->NetworkId = assignedId;
    netObj->OwnerClientId = owner;
    if (m_Transport && m_Transport->IsServer())
    {
        netObj->Role = ENetworkRole::Authority;
    }
    else
    {
        netObj->Role = (m_Transport && owner == m_Transport->GetLocalClientId())
            ? ENetworkRole::AutonomousProxy
            : ENetworkRole::SimulatedProxy;
    }

    m_NetworkObjects[assignedId] = netObj;
    return assignedId;
}

void NetworkManager::UnregisterNetworkObject(NetId netId)
{
    m_NetworkObjects.Remove(netId);
    m_SpatialGrid.RemoveEntity(netId);
}

NetworkObjectComponent* NetworkManager::GetNetworkObject(NetId netId)
{
    if (m_NetworkObjects.Contains(netId))
    {
        return m_NetworkObjects[netId];
    }
    return nullptr;
}

void NetworkManager::HandleInboundPacket(const NetEvent& evt)
{
    if (evt.Type == ENetEventType::DataReceived && evt.Payload.Size() > 0)
    {
        BitStreamReader reader(evt.Payload.Data(), evt.Payload.Size());
        uint32_t packetTick = reader.ReadValue<uint32_t>();
        NetId targetNetId = reader.ReadValue<NetId>();

        if (m_NetworkObjects.Contains(targetNetId))
        {
            NetworkObjectComponent* targetObj = m_NetworkObjects[targetNetId];
            if (targetObj)
            {
                targetObj->Deserialize(reader);
            }
        }
    }
}
