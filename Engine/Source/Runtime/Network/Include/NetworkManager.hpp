#pragma once

#include "PreRequisites.h"
#include "ITransport.hpp"
#include "NetworkObjectComponent.hpp"
#include "PredictionSubsystem.hpp"
#include "SpatialHashGrid.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "EngineTypes/TEMap.hpp"

class TE_API NetworkManager
{
public:
    NetworkManager(TERef<ITransport> transport = nullptr);
    ~NetworkManager();

    void SetTransport(TERef<ITransport> transport) { m_Transport = transport; }
    TERef<ITransport> GetTransport() const { return m_Transport; }

    bool StartHost(uint16_t port = 7777, uint16_t maxClients = 16);
    bool StartServer(uint16_t port = 7777, uint16_t maxClients = 16);
    bool StartClient(const TEString& serverIp = "127.0.0.1", uint16_t port = 7777);
    void Shutdown();

    void OnFixedTick(float deltaFixedTime);

    NetId RegisterNetworkObject(NetworkObjectComponent* netObj, ClientId owner = 0);
    void UnregisterNetworkObject(NetId netId);
    bool HasNetworkEntity(NetId netId) const { return m_NetworkObjects.Contains(netId); }
    NetworkObjectComponent* GetNetworkObject(NetId netId);

    bool IsServer() const { return m_Transport && m_Transport->IsServer(); }
    bool IsClient() const { return m_Transport && !m_Transport->IsServer() && m_Transport->IsConnected(); }
    uint32_t GetCurrentTick() const { return m_CurrentTick; }

private:
    void HandleInboundPacket(const NetEvent& evt);

    TERef<ITransport> m_Transport;
    PredictionSubsystem m_Prediction;
    SpatialHashGrid m_SpatialGrid;

    TEMap<NetId, NetworkObjectComponent*> m_NetworkObjects;
    NetId m_NextNetId = 1;
    uint32_t m_CurrentTick = 0;
};
