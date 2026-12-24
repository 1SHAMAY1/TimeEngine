#include "PreRequisites.h"
#include "LoopbackTransport.hpp"
#include "EngineTypes/TEPlumbing.hpp"

TEResult<bool, TEString> LoopbackTransport::StartServer(uint16_t port, uint16_t maxClients)
{
    m_IsServer = true;
    m_IsConnected = true;
    m_LocalClientId = 0;
    m_NextClientId = 1;
    m_Peers.Clear();
    m_EventQueue.Clear();
    return TEResult<bool, TEString>::Ok(true);
}

TEResult<bool, TEString> LoopbackTransport::ConnectClient(const TEString &address, uint16_t port)
{
    m_IsServer = false;
    m_IsConnected = true;
    m_LocalClientId = 1;
    m_EventQueue.Clear();
    return TEResult<bool, TEString>::Ok(true);
}

void LoopbackTransport::Disconnect(uint16_t clientId)
{
    if (m_Peers.Contains(clientId))
    {
        auto peerWeak = m_Peers[clientId];
        if (auto peer = peerWeak.Lock())
        {
            NetEvent disconnectEvt;
            disconnectEvt.Type = ENetEventType::Disconnected;
            disconnectEvt.ClientId = m_LocalClientId;
            peer->m_EventQueue.Add(disconnectEvt);
        }
        m_Peers.Remove(clientId);
    }
}

void LoopbackTransport::Shutdown()
{
    for (auto &pair : m_Peers)
    {
        if (auto peer = pair.second.Lock())
        {
            NetEvent evt;
            evt.Type = ENetEventType::Disconnected;
            evt.ClientId = m_LocalClientId;
            peer->m_EventQueue.Add(evt);
        }
    }
    m_Peers.Clear();
    m_EventQueue.Clear();
    m_IsConnected = false;
    m_IsServer = false;
}

void LoopbackTransport::PollEvents(NetEventCallback callback)
{
    if (!callback)
        return;

    TEArray<NetEvent> eventsToProcess = m_EventQueue;
    m_EventQueue.Clear();

    for (size_t i = 0; i < eventsToProcess.Size(); ++i)
    {
        callback(eventsToProcess[i]);
    }
}

bool LoopbackTransport::SendPacket(uint16_t clientId, ENetChannel channel, const void *dataBuffer, size_t sizeBytes)
{
    if (!m_IsConnected || !dataBuffer || sizeBytes == 0)
        return false;

    if (m_PacketLossPct > 0.0f)
    {
        m_RngState = m_RngState * 1664525u + 1013904223u;
        float roll = (float)(m_RngState % 10000u) / 100.0f;
        if (roll < m_PacketLossPct)
        {
            return true; // Simulate dropped packet
        }
    }

    if (m_IsServer)
    {
        if (m_Peers.Contains(clientId))
        {
            if (auto peer = m_Peers[clientId].Lock())
            {
                peer->DeliverInboundPacket(0, channel, dataBuffer, sizeBytes);
                return true;
            }
        }
        return false;
    }

    if (m_Peers.Contains(0))
    {
        if (auto peer = m_Peers[0].Lock())
        {
            peer->DeliverInboundPacket(m_LocalClientId, channel, dataBuffer, sizeBytes);
            return true;
        }
    }
    return false;
}

void LoopbackTransport::ConnectToPeer(TERef<LoopbackTransport> peerTransport)
{
    if (!peerTransport)
        return;

    if (m_IsServer)
    {
        uint16_t assignedClientId = m_NextClientId++;
        m_Peers[assignedClientId] = peerTransport;
        peerTransport->m_LocalClientId = assignedClientId;
        peerTransport->m_IsServer = false;
        peerTransport->m_IsConnected = true;
        peerTransport->m_Peers[0] = shared_from_this();

        NetEvent serverConnectEvt;
        serverConnectEvt.Type = ENetEventType::Connected;
        serverConnectEvt.ClientId = assignedClientId;
        m_EventQueue.Add(serverConnectEvt);

        NetEvent clientConnectEvt;
        clientConnectEvt.Type = ENetEventType::Connected;
        clientConnectEvt.ClientId = 0;
        peerTransport->m_EventQueue.Add(clientConnectEvt);
    }
    else
    {
        peerTransport->ConnectToPeer(shared_from_this());
    }
}

void LoopbackTransport::DeliverInboundPacket(uint16_t senderClientId, ENetChannel channel, const void *dataBuffer,
                                             size_t sizeBytes)
{
    NetEvent evt;
    evt.Type = ENetEventType::DataReceived;
    evt.ClientId = senderClientId;
    evt.Channel = channel;
    evt.Payload.Resize(sizeBytes);
    if (sizeBytes > 0 && dataBuffer)
    {
        TEMemory::Copy(evt.Payload.Data(), dataBuffer, sizeBytes);
    }
    m_EventQueue.Add(evt);
}
