#pragma once

#include "PreRequisites.h"
#include "ITransport.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/SmartPointers.hpp"

class TE_API LoopbackTransport : public ITransport, public TEEnableSharedFromThis<LoopbackTransport>
{
public:
    LoopbackTransport() = default;
    virtual ~LoopbackTransport() override { Shutdown(); }

    virtual TEResult<bool, TEString> StartServer(uint16_t port, uint16_t maxClients) override;
    virtual TEResult<bool, TEString> ConnectClient(const TEString& address, uint16_t port) override;
    virtual void Disconnect(uint16_t clientId) override;
    virtual void Shutdown() override;

    virtual void PollEvents(NetEventCallback callback) override;
    virtual bool SendPacket(uint16_t clientId, ENetChannel channel, const void* dataBuffer, size_t sizeBytes) override;
    virtual bool IsServer() const override { return m_IsServer; }
    virtual bool IsConnected() const override { return m_IsConnected; }
    virtual uint16_t GetLocalClientId() const override { return m_LocalClientId; }
    virtual void SetSimulatedConditions(float latencyMs, float jitterMs, float packetLossPct) override
    {
        m_SimulatedLatencyMs = latencyMs;
        m_SimulatedJitterMs = jitterMs;
        m_PacketLossPct = packetLossPct;
    }

    void ConnectToPeer(TERef<LoopbackTransport> peerTransport);
    void DeliverInboundPacket(uint16_t senderClientId, ENetChannel channel, const void* dataBuffer, size_t sizeBytes);

private:
    bool m_IsServer = false;
    bool m_IsConnected = false;
    uint16_t m_LocalClientId = 0;
    uint16_t m_NextClientId = 1;

    TEArray<NetEvent> m_EventQueue;
    TEMap<uint16_t, TEWeakRef<LoopbackTransport>> m_Peers;

    float m_SimulatedLatencyMs = 0.0f;
    float m_SimulatedJitterMs = 0.0f;
    float m_PacketLossPct = 0.0f;
    uint32_t m_RngState = 0x12345678u;
};
