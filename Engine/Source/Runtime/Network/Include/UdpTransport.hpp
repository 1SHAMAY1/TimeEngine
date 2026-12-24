#pragma once

#include "PreRequisites.h"
#include "ITransport.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEArray.hpp"

// Standalone non-blocking UDP transport (WinSock2 on Windows, POSIX sockets on Linux/macOS).
// Zero external dependencies; pluggable behind ITransport.
// Features:
// - Protocol magic/version validation & challenge/response handshake
// - Configurable max clients & inactivity timeout detection
// - Reliable-ordered channel with 32-bit ack bitfield, EWMA RTT, and exponential backoff retransmit
// - UnreliableSequenced stale packet dropping
// - Automatic MTU fragmentation & reassembly (kMaxFragmentPayload = 1152 bytes)
class TE_API UdpTransport : public ITransport
{
public:
    static constexpr uint32_t kProtocolMagic = 0x54454E54u; // "TENT"
    static constexpr uint16_t kProtocolVersion = 1u;
    static constexpr size_t kMaxFragmentPayload = 1152u;
    static constexpr size_t kHeaderSize = 24u;
    static constexpr double kDisconnectTimeoutSec = 10.0;

    UdpTransport();
    virtual ~UdpTransport() override;

    virtual TEResult<bool, TEString> StartServer(uint16_t port, uint16_t maxClients) override;
    virtual TEResult<bool, TEString> ConnectClient(const TEString &address, uint16_t port) override;
    virtual void Disconnect(uint16_t clientId) override;
    virtual void Shutdown() override;

    virtual void PollEvents(NetEventCallback callback) override;
    virtual bool SendPacket(uint16_t clientId, ENetChannel channel, const void *dataBuffer, size_t sizeBytes) override;
    virtual bool IsServer() const override { return m_IsServer; }
    virtual bool IsConnected() const override { return m_IsConnected; }
    virtual uint16_t GetLocalClientId() const override { return m_LocalClientId; }

    uint16_t GetBoundPort() const { return m_BoundPort; }
    double GetPeerRttSeconds(uint16_t clientId) const;
    size_t GetConnectedPeerCount() const { return m_Peers.Num(); }

private:
    struct RawEndpoint
    {
        uint8_t Addr[16] = {}; // network byte order (IPv4 uses first 4 bytes, IPv6 uses all 16)
        uint16_t Port = 0;     // network byte order
        bool IsV6 = false;

        bool operator==(const RawEndpoint &o) const
        {
            if (IsV6 != o.IsV6 || Port != o.Port)
                return false;
            size_t len = IsV6 ? 16u : 4u;
            for (size_t i = 0; i < len; ++i)
            {
                if (Addr[i] != o.Addr[i])
                    return false;
            }
            return true;
        }
        bool operator<(const RawEndpoint &o) const
        {
            if (IsV6 != o.IsV6)
                return !IsV6 && o.IsV6;
            size_t len = IsV6 ? 16u : 4u;
            for (size_t i = 0; i < len; ++i)
            {
                if (Addr[i] != o.Addr[i])
                    return Addr[i] < o.Addr[i];
            }
            return Port < o.Port;
        }
    };

    struct PendingReliable
    {
        uint16_t Sequence = 0;
        uint32_t MessageId = 0;
        uint16_t FragIndex = 0;
        uint16_t FragCount = 1;
        double LastSendTimeSec = 0.0;
        double RetransmitDelaySec = 0.1;
        uint32_t Attempts = 0;
        TEArray<uint8_t> FullPacket;
    };

    struct ReassemblyEntry
    {
        ENetChannel Channel = ENetChannel::ReliableOrdered;
        uint16_t FragCount = 0;
        uint16_t ReceivedCount = 0;
        double CreatedTimeSec = 0.0;
        TEArray<uint8_t> ReceivedFlags;
        TEArray<TEArray<uint8_t>> Fragments;
    };

    struct PeerState
    {
        uint16_t ClientId = 0;
        RawEndpoint Endpoint;
        bool HandshakeComplete = false;
        uint32_t ChallengeToken = 0;
        uint16_t LocalSeq = 1;
        uint16_t RemoteSeq = 0;
        uint32_t RemoteAckBits = 0;
        uint16_t NextReliableOrderSeq = 1;
        uint16_t NextUnreliableSeq = 0;
        double LastHeardTimeSec = 0.0;
        double SmoothedRttSec = 0.05;
        uint32_t NextMessageId = 1;
        TEArray<PendingReliable> InFlightReliable;
        TEMap<uint32_t, ReassemblyEntry> Reassembly;
        TEMap<uint16_t, TEArray<uint8_t>> OrderedHoldBuffer;
    };

    bool InitSocketSubsystem();
    bool CreateAndBindSocket(uint16_t port);
    void CloseSocket();
    void SendRawDatagram(const RawEndpoint &ep, const void *data, size_t size);
    void SendControlPacket(const RawEndpoint &ep, uint8_t pktType, uint16_t seq, uint16_t ackSeq, uint32_t ackBits,
                           uint32_t challengeOrToken);
    void ProcessIncomingDatagram(const RawEndpoint &sender, const void *data, size_t len, double nowSec,
                                 NetEventCallback &callback);
    void ProcessAck(PeerState &peer, uint16_t ackSeq, uint32_t ackBits, double nowSec);
    void TickRetransmitsAndTimeouts(double nowSec, NetEventCallback &callback);
    void DeliverOrderedMessage(PeerState &peer, uint16_t orderSeq, TEArray<uint8_t> &&payload,
                               NetEventCallback &callback);
    PeerState *FindPeerByEndpoint(const RawEndpoint &ep);
    static double GetMonotonicSeconds();

    uintptr_t m_SocketHandle = static_cast<uintptr_t>(~0ULL);
    bool m_IsSocketV6 = false;
    bool m_IsServer = false;
    bool m_IsConnected = false;
    bool m_ConnectPending = false;
    uint16_t m_LocalClientId = 0;
    uint16_t m_NextClientId = 1;
    uint16_t m_MaxClients = 16;
    uint16_t m_BoundPort = 0;
    double m_LastConnectAttemptSec = 0.0;
    RawEndpoint m_ServerEndpoint;

    TEMap<uint16_t, PeerState> m_Peers;
    TEArray<NetEvent> m_PendingEvents;
};
