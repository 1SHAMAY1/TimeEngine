#pragma once

#include "PreRequisites.h"
#include "ITransport.hpp"
#include "NetworkObjectComponent.hpp"
#include "PredictionSubsystem.hpp"
#include "SpatialHashGrid.hpp"
#include "Reflection/TETypeIds.hpp"
#include "TScriptValue.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TESpan.hpp"

enum class ENetPacketKind : uint8_t
{
    DeltaBatch = 1,
    SpawnBaseline = 2,
    Despawn = 3,
    RPC = 4
};

class EntityManager;

class TE_API NetworkManager
{
public:
    static constexpr size_t kMaxBatchBytes = 1120u;

    NetworkManager(TERef<ITransport> transport = nullptr);
    ~NetworkManager();

    void SetTransport(TERef<ITransport> transport) { m_Transport = transport; }
    TERef<ITransport> GetTransport() const { return m_Transport; }
    void SetSimulatedConditions(float latencyMs, float jitterMs, float packetLossPct)
    {
        if (m_Transport)
            m_Transport->SetSimulatedConditions(latencyMs, jitterMs, packetLossPct);
    }

    bool StartHost(uint16_t port = 7777, uint16_t maxClients = 16);
    bool StartServer(uint16_t port = 7777, uint16_t maxClients = 16);
    bool StartClient(const TEString &serverIp = "127.0.0.1", uint16_t port = 7777);
    bool StartFromLaunchArgs();
    void Shutdown();

    void OnFixedTick(float deltaFixedTime);

    void SetEntityManager(EntityManager *entityManager) { m_EntityManager = entityManager; }
    EntityManager *GetEntityManager() const { return m_EntityManager; }

    NetId RegisterNetworkEntity(EntityID entityId, ClientId owner = 0);
    void UnregisterNetworkObject(NetId netId);
    bool HasNetworkEntity(NetId netId) const { return m_NetworkEntities.Contains(netId); }
    EntityID GetNetworkEntity(NetId netId) const;
    NetworkObjectComponent *GetNetworkObject(NetId netId);

    void MarkObjectDirty(NetId netId);
    void UpdateObjectPosition(NetId netId, const TEVector2 &worldPos);
    void UpdateClientPosition(ClientId clientId, const TEVector2 &worldPos);
    void SetClientBandwidthBudget(ClientId clientId, size_t bytesPerTick);

    // Compact uint32_t TEFuncId RPC Dispatch (zero function-name strings on the wire)
    bool SendServerRPC(NetId targetNetId, TEFuncId funcId, TESpan<const TScriptValue> args,
                       ENetChannel channel = ENetChannel::ReliableOrdered);
    bool SendClientRPC(ClientId clientId, NetId targetNetId, TEFuncId funcId, TESpan<const TScriptValue> args,
                       ENetChannel channel = ENetChannel::ReliableOrdered);
    void SendMulticastRPC(NetId targetNetId, TEFuncId funcId, TESpan<const TScriptValue> args,
                          ENetChannel channel = ENetChannel::ReliableOrdered);

    void RegisterClient(ClientId clientId, const TEVector2 &initialPos = {0.0f, 0.0f});
    void UnregisterClient(ClientId clientId);

    bool IsServer() const { return m_Transport && m_Transport->IsServer(); }
    bool IsClient() const { return m_Transport && !m_Transport->IsServer() && m_Transport->IsConnected(); }
    uint32_t GetCurrentTick() const { return m_CurrentTick; }
    size_t GetClientCount() const { return m_Clients.Num(); }
    size_t GetDirtyObjectCount() const { return m_DirtyObjects.Num(); }

private:
    struct NetClientState
    {
        ClientId Id = 0;
        TEVector2 Position = {0.0f, 0.0f};
        size_t BandwidthBudgetBytes = 16384u;
        size_t BytesSentThisTick = 0;
        TESet<NetId> RelevantObjects;
    };

    void HandleInboundPacket(const NetEvent &evt);
    void SyncClientRelevancyAndBaselines(NetClientState &client);
    void FlushDirtyBatches();
    void SendSpawnBaseline(ClientId clientId, NetId netId, EntityID entityId, NetworkObjectComponent *obj);
    void SendDespawn(ClientId clientId, NetId netId);
    void *ResolveTargetInstance(EntityID entityId, const NetworkObjectComponent *obj) const;
    static void WriteScriptArg(BitStreamWriter &writer, const TScriptValue &val);
    static TScriptValue ReadScriptArg(BitStreamReader &reader);

    TERef<ITransport> m_Transport;
    EntityManager *m_EntityManager = nullptr;
    PredictionSubsystem m_Prediction;
    SpatialHashGrid m_SpatialGrid;

    TEMap<NetId, EntityID> m_NetworkEntities;
    TEArray<NetId> m_DirtyObjects;
    TEMap<ClientId, NetClientState> m_Clients;

    NetId m_NextNetId = 1;
    uint32_t m_CurrentTick = 0;
};
