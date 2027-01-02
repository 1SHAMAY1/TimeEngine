#include "PreRequisites.h"
#if defined(_WIN32)
#include <WinSock2.h>
#include <WS2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#endif
#include "NetworkManager.hpp"
#include "EntityManager.hpp"
#include "LaunchArgs.hpp"
#include "UdpTransport.hpp"
#include "BitStream.hpp"
#include "Reflection/TEReflection.hpp"

// ============================================================================
// Packet Wire Constants (UdpTransport)
// ============================================================================
namespace
{
constexpr uint8_t kPktConnectReq = 1;
constexpr uint8_t kPktConnectChallenge = 2;
constexpr uint8_t kPktConnectResp = 3;
constexpr uint8_t kPktConnectAccept = 4;
constexpr uint8_t kPktDisconnect = 5;
constexpr uint8_t kPktHeartbeat = 6;
constexpr uint8_t kPktData = 7;
constexpr uint8_t kPktAck = 8;

inline bool IsSequenceNewer(uint16_t s1, uint16_t s2)
{
    return (s1 != s2) && (static_cast<uint16_t>(s1 - s2) < 32768u);
}

inline void WriteU16(void *dstPtr, size_t offset, uint16_t v)
{
    uint8 b0 = static_cast<uint8>(v & 0xFFu);
    uint8 b1 = static_cast<uint8>((v >> 8) & 0xFFu);
    uint8 b[2] = {b0, b1};
    TEMemory::Copy(static_cast<uint8 *>(dstPtr) + offset, b, 2);
}

inline void WriteU32(void *dstPtr, size_t offset, uint32_t v)
{
    uint8 b[4] = {static_cast<uint8>(v & 0xFFu), static_cast<uint8>((v >> 8) & 0xFFu),
                  static_cast<uint8>((v >> 16) & 0xFFu), static_cast<uint8>((v >> 24) & 0xFFu)};
    TEMemory::Copy(static_cast<uint8 *>(dstPtr) + offset, b, 4);
}

inline uint16_t ReadU16(const void *srcPtr, size_t offset)
{
    uint8 b[2]{};
    TEMemory::Copy(b, static_cast<const uint8 *>(srcPtr) + offset, 2);
    return static_cast<uint16_t>(b[0]) | (static_cast<uint16_t>(b[1]) << 8);
}

inline uint32_t ReadU32(const void *srcPtr, size_t offset)
{
    uint8 b[4]{};
    TEMemory::Copy(b, static_cast<const uint8 *>(srcPtr) + offset, 4);
    return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) | (static_cast<uint32_t>(b[2]) << 16) |
           (static_cast<uint32_t>(b[3]) << 24);
}

#if defined(_WIN32)
using TESocketNative = SOCKET;
constexpr TESocketNative kInvalidNativeSocket = INVALID_SOCKET;
#else
using TESocketNative = int;
constexpr TESocketNative kInvalidNativeSocket = -1;
#endif
} // namespace

// ============================================================================
// UdpTransport Implementation
// ============================================================================
UdpTransport::UdpTransport() = default;

UdpTransport::~UdpTransport() { Shutdown(); }

double UdpTransport::GetMonotonicSeconds()
{
#if defined(_WIN32)
    static LARGE_INTEGER s_Freq = []()
    {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return s_Freq.QuadPart > 0 ? static_cast<double>(now.QuadPart) / static_cast<double>(s_Freq.QuadPart) : 0.0;
#else
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
#endif
}

bool UdpTransport::InitSocketSubsystem()
{
#if defined(_WIN32)
    static bool s_WsaInit = false;
    if (!s_WsaInit)
    {
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
            return false;
        s_WsaInit = true;
    }
#endif
    return true;
}

bool UdpTransport::CreateAndBindSocket(uint16_t port)
{
    CloseSocket();
    m_IsSocketV6 = false;

    // Prefer dual-stack IPv6 socket (accepts both IPv6 and IPv4-mapped peers)
    TESocketNative sock = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
    if (sock != kInvalidNativeSocket)
    {
        int v6Only = 0;
        setsockopt(sock, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char *>(&v6Only), sizeof(v6Only));

        sockaddr_in6 addr6{};
        addr6.sin6_family = AF_INET6;
        addr6.sin6_addr = in6addr_any;
        addr6.sin6_port = htons(port);
        if (bind(sock, reinterpret_cast<const sockaddr *>(&addr6), sizeof(addr6)) == 0)
        {
            m_IsSocketV6 = true;
        }
        else
        {
#if defined(_WIN32)
            closesocket(sock);
#else
            close(sock);
#endif
            sock = kInvalidNativeSocket;
        }
    }

    if (sock == kInvalidNativeSocket)
    {
        sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (sock == kInvalidNativeSocket)
            return false;

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(port);
        if (bind(sock, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr)) != 0)
        {
#if defined(_WIN32)
            closesocket(sock);
#else
            close(sock);
#endif
            return false;
        }
    }

#if defined(_WIN32)
    u_long nonBlocking = 1;
    ioctlsocket(sock, FIONBIO, &nonBlocking);
#else
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
#endif

    sockaddr_storage bound{};
    int boundLen = sizeof(bound);
    if (getsockname(sock, reinterpret_cast<sockaddr *>(&bound),
#if defined(_WIN32)
                    &boundLen
#else
                    reinterpret_cast<socklen_t *>(&boundLen)
#endif
                    ) == 0)
    {
        if (bound.ss_family == AF_INET6)
            m_BoundPort = ntohs(reinterpret_cast<const sockaddr_in6 *>(&bound)->sin6_port);
        else
            m_BoundPort = ntohs(reinterpret_cast<const sockaddr_in *>(&bound)->sin_port);
    }
    else
    {
        m_BoundPort = port;
    }

    m_SocketHandle = static_cast<uintptr_t>(sock);
    return true;
}

void UdpTransport::CloseSocket()
{
    TESocketNative sock = static_cast<TESocketNative>(m_SocketHandle);
    if (sock != kInvalidNativeSocket)
    {
#if defined(_WIN32)
        closesocket(sock);
#else
        close(sock);
#endif
        m_SocketHandle = static_cast<uintptr_t>(kInvalidNativeSocket);
    }
    m_BoundPort = 0;
}

void UdpTransport::SendRawDatagram(const RawEndpoint &ep, const void *data, size_t size)
{
    TESocketNative sock = static_cast<TESocketNative>(m_SocketHandle);
    if (sock == kInvalidNativeSocket || !data || size == 0)
        return;

    if (m_IsSocketV6)
    {
        sockaddr_in6 dst6{};
        dst6.sin6_family = AF_INET6;
        dst6.sin6_port = ep.Port;
        if (ep.IsV6)
        {
            TEMemory::Copy(&dst6.sin6_addr, ep.Addr, 16);
        }
        else
        {
            // IPv4-mapped IPv6 address (::ffff:a.b.c.d)
            uint8_t mapped[16] = {};
            mapped[10] = 0xFF;
            mapped[11] = 0xFF;
            TEMemory::Copy(mapped + 12, ep.Addr, 4);
            TEMemory::Copy(&dst6.sin6_addr, mapped, 16);
        }
        sendto(sock, static_cast<const char *>(data), static_cast<int>(size), 0,
               reinterpret_cast<const sockaddr *>(&dst6), sizeof(dst6));
    }
    else
    {
        if (ep.IsV6)
            return;
        sockaddr_in dst{};
        dst.sin_family = AF_INET;
        TEMemory::Copy(&dst.sin_addr.s_addr, ep.Addr, 4);
        dst.sin_port = ep.Port;
        sendto(sock, static_cast<const char *>(data), static_cast<int>(size), 0,
               reinterpret_cast<const sockaddr *>(&dst), sizeof(dst));
    }
}

void UdpTransport::SendControlPacket(const RawEndpoint &ep, uint8_t pktType, uint16_t seq, uint16_t ackSeq,
                                     uint32_t ackBits, uint32_t challengeOrToken)
{
    uint8_t buf[kHeaderSize];
    TEMemory::Zero(buf, sizeof(buf));
    WriteU32(buf, 0, kProtocolMagic);
    WriteU16(buf, 4, kProtocolVersion);
    buf[6] = pktType;
    buf[7] = static_cast<uint8_t>(ENetChannel::ReliableOrdered);
    WriteU16(buf, 8, seq);
    WriteU16(buf, 10, ackSeq);
    WriteU32(buf, 12, ackBits);
    WriteU32(buf, 16, challengeOrToken);
    WriteU16(buf, 20, 0);
    WriteU16(buf, 22, 0);
    SendRawDatagram(ep, buf, sizeof(buf));
}

TEResult<bool, TEString> UdpTransport::StartServer(uint16_t port, uint16_t maxClients)
{
    if (!InitSocketSubsystem())
        return TEResult<bool, TEString>::Err("Failed to initialize OS socket subsystem");
    if (!CreateAndBindSocket(port))
        return TEResult<bool, TEString>::Err("Failed to bind UDP server socket");

    m_IsServer = true;
    m_IsConnected = true;
    m_ConnectPending = false;
    m_LocalClientId = 0;
    m_NextClientId = 1;
    m_MaxClients = maxClients > 0 ? maxClients : 16;
    m_Peers.Clear();
    m_PendingEvents.Clear();
    return TEResult<bool, TEString>::Ok(true);
}

TEResult<bool, TEString> UdpTransport::ConnectClient(const TEString &address, uint16_t port)
{
    if (!InitSocketSubsystem())
        return TEResult<bool, TEString>::Err("Failed to initialize OS socket subsystem");
    if (!CreateAndBindSocket(0))
        return TEResult<bool, TEString>::Err("Failed to bind UDP client socket");

    m_ServerEndpoint = RawEndpoint{};
    in6_addr parsed6{};
    in_addr parsed4{};
    if (inet_pton(AF_INET6, address.c_str(), &parsed6) == 1)
    {
        TEMemory::Copy(m_ServerEndpoint.Addr, &parsed6, 16);
        m_ServerEndpoint.IsV6 = true;
    }
    else if (inet_pton(AF_INET, address.c_str(), &parsed4) == 1)
    {
        TEMemory::Copy(m_ServerEndpoint.Addr, &parsed4, 4);
        m_ServerEndpoint.IsV6 = false;
    }
    else
    {
        CloseSocket();
        return TEResult<bool, TEString>::Err("Invalid IPv4/IPv6 address");
    }

    m_ServerEndpoint.Port = htons(port);

    m_IsServer = false;
    m_IsConnected = false;
    m_ConnectPending = true;
    m_LocalClientId = 0;
    m_Peers.Clear();
    m_PendingEvents.Clear();
    m_LastConnectAttemptSec = GetMonotonicSeconds();

    SendControlPacket(m_ServerEndpoint, kPktConnectReq, 0, 0, 0, 0xA51F9C33u);
    return TEResult<bool, TEString>::Ok(true);
}

void UdpTransport::Disconnect(uint16_t clientId)
{
    if (auto *peer = m_Peers.Find(clientId))
    {
        SendControlPacket(peer->Endpoint, kPktDisconnect, peer->LocalSeq++, peer->RemoteSeq, peer->RemoteAckBits, 0);
        m_Peers.Remove(clientId);
        NetEvent evt;
        evt.Type = ENetEventType::Disconnected;
        evt.ClientId = clientId;
        m_PendingEvents.Add(evt);
    }
}

void UdpTransport::Shutdown()
{
    if (m_SocketHandle != static_cast<uintptr_t>(kInvalidNativeSocket))
    {
        for (auto &pair : m_Peers)
        {
            SendControlPacket(pair.second.Endpoint, kPktDisconnect, pair.second.LocalSeq++, pair.second.RemoteSeq,
                              pair.second.RemoteAckBits, 0);
        }
        CloseSocket();
    }
    m_Peers.Clear();
    m_PendingEvents.Clear();
    m_IsConnected = false;
    m_ConnectPending = false;
    m_IsServer = false;
}

UdpTransport::PeerState *UdpTransport::FindPeerByEndpoint(const RawEndpoint &ep)
{
    for (auto &pair : m_Peers)
    {
        if (pair.second.Endpoint == ep)
            return &pair.second;
    }
    return nullptr;
}

double UdpTransport::GetPeerRttSeconds(uint16_t clientId) const
{
    if (const auto *peer = m_Peers.Find(clientId))
        return peer->SmoothedRttSec;
    return 0.0;
}

bool UdpTransport::SendPacket(uint16_t clientId, ENetChannel channel, const void *dataBuffer, size_t sizeBytes)
{
    if (!dataBuffer || sizeBytes == 0)
        return false;

    uint16_t targetId = m_IsServer ? clientId : 0;
    PeerState *peer = m_Peers.Find(targetId);
    if (!peer || !peer->HandshakeComplete)
        return false;

    uint16_t fragCount = static_cast<uint16_t>((sizeBytes + kMaxFragmentPayload - 1) / kMaxFragmentPayload);
    if (fragCount == 0)
        return false;

    uint32_t msgId = peer->NextMessageId++;
    double nowSec = GetMonotonicSeconds();

    for (uint16_t f = 0; f < fragCount; ++f)
    {
        size_t offset = static_cast<size_t>(f) * kMaxFragmentPayload;
        size_t chunk = sizeBytes - offset;
        if (chunk > kMaxFragmentPayload)
            chunk = kMaxFragmentPayload;

        uint16_t seq = peer->LocalSeq++;
        TEArray<uint8_t> pkt;
        pkt.Resize(kHeaderSize + chunk);
        WriteU32(pkt.Data(), 0, kProtocolMagic);
        WriteU16(pkt.Data(), 4, kProtocolVersion);
        pkt[6] = kPktData;
        pkt[7] = static_cast<uint8_t>(channel);
        WriteU16(pkt.Data(), 8, seq);
        WriteU16(pkt.Data(), 10, peer->RemoteSeq);
        WriteU32(pkt.Data(), 12, peer->RemoteAckBits);
        WriteU32(pkt.Data(), 16, msgId);
        WriteU16(pkt.Data(), 20, f);
        WriteU16(pkt.Data(), 22, fragCount);
        TEMemory::Copy(pkt.Data() + kHeaderSize, static_cast<const uint8 *>(dataBuffer) + offset, chunk);

        SendRawDatagram(peer->Endpoint, pkt.Data(), pkt.Num());

        if (channel == ENetChannel::ReliableOrdered)
        {
            PendingReliable pending;
            pending.Sequence = seq;
            pending.MessageId = msgId;
            pending.FragIndex = f;
            pending.FragCount = fragCount;
            pending.LastSendTimeSec = nowSec;
            pending.RetransmitDelaySec = peer->SmoothedRttSec > 0.02 ? peer->SmoothedRttSec * 2.0 : 0.05;
            pending.Attempts = 1;
            pending.FullPacket = TEMove(pkt);
            peer->InFlightReliable.Add(TEMove(pending));
        }
    }
    return true;
}

void UdpTransport::ProcessAck(PeerState &peer, uint16_t ackSeq, uint32_t ackBits, double nowSec)
{
    for (size_t i = peer.InFlightReliable.Num(); i > 0; --i)
    {
        size_t idx = i - 1;
        uint16_t seq = peer.InFlightReliable[idx].Sequence;
        bool acked = (seq == ackSeq);
        if (!acked && IsSequenceNewer(ackSeq, seq))
        {
            uint16_t diff = static_cast<uint16_t>(ackSeq - seq);
            if (diff >= 1 && diff <= 32)
                acked = ((ackBits >> (diff - 1)) & 1u) != 0;
        }
        if (acked)
        {
            double sample = nowSec - peer.InFlightReliable[idx].LastSendTimeSec;
            if (sample > 0.0 && sample < 5.0)
                peer.SmoothedRttSec = peer.SmoothedRttSec * 0.8 + sample * 0.2;
            peer.InFlightReliable.RemoveAt(idx);
        }
    }
}

void UdpTransport::DeliverOrderedMessage(PeerState &peer, uint16_t orderSeq, TEArray<uint8_t> &&payload,
                                         NetEventCallback &callback)
{
    (void)orderSeq;
    NetEvent evt;
    evt.Type = ENetEventType::DataReceived;
    evt.ClientId = peer.ClientId;
    evt.Channel = ENetChannel::ReliableOrdered;
    evt.Payload = TEMove(payload);
    if (callback)
        callback(evt);
}

void UdpTransport::ProcessIncomingDatagram(const RawEndpoint &sender, const void *data, size_t len, double nowSec,
                                           NetEventCallback &callback)
{
    if (len < kHeaderSize || !data)
        return;
    if (ReadU32(data, 0) != kProtocolMagic || ReadU16(data, 4) != kProtocolVersion)
        return;

    uint8 hdrMeta[2]{};
    TEMemory::Copy(hdrMeta, static_cast<const uint8 *>(data) + 6, 2);
    uint8_t pktType = hdrMeta[0];
    ENetChannel channel = static_cast<ENetChannel>(hdrMeta[1]);
    uint16_t seq = ReadU16(data, 8);
    uint16_t ackSeq = ReadU16(data, 10);
    uint32_t ackBits = ReadU32(data, 12);
    uint32_t fieldA = ReadU32(data, 16);
    uint16_t fragIdx = ReadU16(data, 20);
    uint16_t fragCount = ReadU16(data, 22);

    if (m_IsServer)
    {
        if (pktType == kPktConnectReq)
        {
            PeerState *existing = FindPeerByEndpoint(sender);
            if (existing)
            {
                existing->LastHeardTimeSec = nowSec;
                SendControlPacket(sender, kPktConnectChallenge, 0, 0, 0, existing->ChallengeToken);
                return;
            }
            if (m_Peers.Num() >= m_MaxClients)
                return;

            uint16_t newId = m_NextClientId++;
            PeerState peer;
            peer.ClientId = newId;
            peer.Endpoint = sender;
            peer.ChallengeToken =
                static_cast<uint32_t>((nowSec * 1000000.0)) ^ (static_cast<uint32_t>(newId) * 2654435761u);
            peer.LastHeardTimeSec = nowSec;
            m_Peers[newId] = TEMove(peer);
            SendControlPacket(sender, kPktConnectChallenge, 0, 0, 0, m_Peers[newId].ChallengeToken);
            return;
        }

        PeerState *peer = FindPeerByEndpoint(sender);
        if (!peer)
            return;
        peer->LastHeardTimeSec = nowSec;

        if (pktType == kPktConnectResp)
        {
            if (fieldA != peer->ChallengeToken)
                return;
            bool newlyCompleted = !peer->HandshakeComplete;
            peer->HandshakeComplete = true;
            SendControlPacket(sender, kPktConnectAccept, peer->LocalSeq++, peer->RemoteSeq, peer->RemoteAckBits,
                              peer->ClientId);
            if (newlyCompleted && callback)
            {
                NetEvent evt;
                evt.Type = ENetEventType::Connected;
                evt.ClientId = peer->ClientId;
                callback(evt);
            }
            return;
        }
    }
    else
    {
        if (pktType == kPktConnectChallenge && m_ConnectPending)
        {
            SendControlPacket(m_ServerEndpoint, kPktConnectResp, 0, 0, 0, fieldA);
            return;
        }
        if (pktType == kPktConnectAccept)
        {
            bool newlyConnected = !m_IsConnected;
            m_IsConnected = true;
            m_ConnectPending = false;
            m_LocalClientId = static_cast<uint16_t>(fieldA & 0xFFFFu);
            PeerState *serverPeer = m_Peers.Find(0);
            if (!serverPeer)
            {
                PeerState sp;
                sp.ClientId = 0;
                sp.Endpoint = m_ServerEndpoint;
                sp.HandshakeComplete = true;
                sp.LastHeardTimeSec = nowSec;
                m_Peers[0] = TEMove(sp);
            }
            else
            {
                serverPeer->HandshakeComplete = true;
                serverPeer->LastHeardTimeSec = nowSec;
            }
            if (newlyConnected && callback)
            {
                NetEvent evt;
                evt.Type = ENetEventType::Connected;
                evt.ClientId = 0;
                callback(evt);
            }
            return;
        }
    }

    PeerState *peer = FindPeerByEndpoint(sender);
    if (!peer || !peer->HandshakeComplete)
        return;

    peer->LastHeardTimeSec = nowSec;
    ProcessAck(*peer, ackSeq, ackBits, nowSec);

    if (pktType == kPktDisconnect)
    {
        uint16_t id = peer->ClientId;
        m_Peers.Remove(id);
        if (!m_IsServer)
            m_IsConnected = false;
        if (callback)
        {
            NetEvent evt;
            evt.Type = ENetEventType::Disconnected;
            evt.ClientId = id;
            callback(evt);
        }
        return;
    }

    if (pktType == kPktAck || pktType == kPktHeartbeat)
        return;

    if (pktType != kPktData)
        return;

    // Update remote sequence / 32-bit ack bitfield
    if (IsSequenceNewer(seq, peer->RemoteSeq))
    {
        uint16_t shift = static_cast<uint16_t>(seq - peer->RemoteSeq);
        peer->RemoteAckBits = shift < 32 ? ((peer->RemoteAckBits << shift) | (1u << (shift - 1))) : 0u;
        peer->RemoteSeq = seq;
    }
    else if (seq != peer->RemoteSeq)
    {
        uint16_t diff = static_cast<uint16_t>(peer->RemoteSeq - seq);
        if (diff >= 1 && diff <= 32)
        {
            if ((peer->RemoteAckBits & (1u << (diff - 1))) != 0)
            {
                SendControlPacket(peer->Endpoint, kPktAck, peer->LocalSeq, peer->RemoteSeq, peer->RemoteAckBits, 0);
                return; // Duplicate reliable/sequenced packet
            }
            peer->RemoteAckBits |= (1u << (diff - 1));
        }
    }

    if (channel == ENetChannel::ReliableOrdered)
        SendControlPacket(peer->Endpoint, kPktAck, peer->LocalSeq, peer->RemoteSeq, peer->RemoteAckBits, 0);

    if (channel == ENetChannel::UnreliableSequenced)
    {
        if (peer->NextUnreliableSeq != 0 && !IsSequenceNewer(seq, peer->NextUnreliableSeq))
            return;
        peer->NextUnreliableSeq = seq;
    }

    const void *payloadPtr = static_cast<const uint8 *>(data) + kHeaderSize;
    size_t payloadLen = len - kHeaderSize;

    if (fragCount <= 1)
    {
        TEArray<uint8_t> msg;
        msg.Resize(payloadLen);
        if (payloadLen > 0)
            TEMemory::Copy(msg.Data(), payloadPtr, payloadLen);

        if (channel == ENetChannel::ReliableOrdered)
        {
            DeliverOrderedMessage(*peer, fieldA & 0xFFFFu, TEMove(msg), callback);
        }
        else if (callback)
        {
            NetEvent evt;
            evt.Type = ENetEventType::DataReceived;
            evt.ClientId = peer->ClientId;
            evt.Channel = channel;
            evt.Payload = TEMove(msg);
            callback(evt);
        }
        return;
    }

    // Multi-fragment reassembly
    if (fragIdx >= fragCount)
        return;
    auto &entry = peer->Reassembly[fieldA];
    if (entry.FragCount == 0)
    {
        entry.Channel = channel;
        entry.FragCount = fragCount;
        entry.CreatedTimeSec = nowSec;
        entry.ReceivedFlags.Resize(fragCount, 0u);
        entry.Fragments.Resize(fragCount);
    }
    if (entry.ReceivedFlags[fragIdx] != 0)
        return;

    entry.ReceivedFlags[fragIdx] = 1u;
    entry.Fragments[fragIdx].Resize(payloadLen);
    if (payloadLen > 0)
        TEMemory::Copy(entry.Fragments[fragIdx].Data(), payloadPtr, payloadLen);
    entry.ReceivedCount++;

    if (entry.ReceivedCount == entry.FragCount)
    {
        size_t totalSize = 0;
        for (uint16_t i = 0; i < entry.FragCount; ++i)
            totalSize += entry.Fragments[i].Num();

        TEArray<uint8_t> combined;
        combined.Resize(totalSize);
        size_t writePos = 0;
        for (uint16_t i = 0; i < entry.FragCount; ++i)
        {
            size_t partSize = entry.Fragments[i].Num();
            if (partSize > 0)
            {
                TEMemory::Copy(combined.Data() + writePos, entry.Fragments[i].Data(), partSize);
                writePos += partSize;
            }
        }
        ENetChannel msgChannel = entry.Channel;
        peer->Reassembly.Remove(fieldA);

        if (msgChannel == ENetChannel::ReliableOrdered)
        {
            DeliverOrderedMessage(*peer, fieldA & 0xFFFFu, TEMove(combined), callback);
        }
        else if (callback)
        {
            NetEvent evt;
            evt.Type = ENetEventType::DataReceived;
            evt.ClientId = peer->ClientId;
            evt.Channel = msgChannel;
            evt.Payload = TEMove(combined);
            callback(evt);
        }
    }
}

void UdpTransport::TickRetransmitsAndTimeouts(double nowSec, NetEventCallback &callback)
{
    if (!m_IsServer && m_ConnectPending && (nowSec - m_LastConnectAttemptSec) > 0.25)
    {
        m_LastConnectAttemptSec = nowSec;
        SendControlPacket(m_ServerEndpoint, kPktConnectReq, 0, 0, 0, 0xA51F9C33u);
    }

    TEArray<uint16_t> timedOut;
    for (auto &pair : m_Peers)
    {
        PeerState &peer = pair.second;
        if ((nowSec - peer.LastHeardTimeSec) > kDisconnectTimeoutSec)
        {
            timedOut.Add(pair.first);
            continue;
        }
        for (size_t i = 0; i < peer.InFlightReliable.Num(); ++i)
        {
            PendingReliable &p = peer.InFlightReliable[i];
            if ((nowSec - p.LastSendTimeSec) >= p.RetransmitDelaySec)
            {
                SendRawDatagram(peer.Endpoint, p.FullPacket.Data(), p.FullPacket.Num());
                p.LastSendTimeSec = nowSec;
                p.RetransmitDelaySec = p.RetransmitDelaySec < 2.0 ? p.RetransmitDelaySec * 1.5 : 2.0;
                p.Attempts++;
            }
        }
    }

    for (size_t i = 0; i < timedOut.Num(); ++i)
    {
        m_Peers.Remove(timedOut[i]);
        if (!m_IsServer)
            m_IsConnected = false;
        if (callback)
        {
            NetEvent evt;
            evt.Type = ENetEventType::Disconnected;
            evt.ClientId = timedOut[i];
            callback(evt);
        }
    }
}

void UdpTransport::PollEvents(NetEventCallback callback)
{
    double nowSec = GetMonotonicSeconds();
    TESocketNative sock = static_cast<TESocketNative>(m_SocketHandle);
    if (sock != kInvalidNativeSocket)
    {
        uint8_t recvBuf[2048];
        for (int iter = 0; iter < 128; ++iter)
        {
            sockaddr_storage from{};
            int fromLen = sizeof(from);
            int bytes = recvfrom(sock, reinterpret_cast<char *>(recvBuf), sizeof(recvBuf), 0,
                                 reinterpret_cast<sockaddr *>(&from),
#if defined(_WIN32)
                                 &fromLen
#else
                                 reinterpret_cast<socklen_t *>(&fromLen)
#endif
            );
            if (bytes <= 0)
                break;

            RawEndpoint sender{};
            if (from.ss_family == AF_INET6)
            {
                const auto *from6 = reinterpret_cast<const sockaddr_in6 *>(&from);
                uint8_t addrBytes[16] = {};
                TEMemory::Copy(addrBytes, &from6->sin6_addr, 16);
                bool isMappedV4 = (addrBytes[10] == 0xFF && addrBytes[11] == 0xFF);
                for (int b = 0; b < 10 && isMappedV4; ++b)
                {
                    if (addrBytes[b] != 0)
                        isMappedV4 = false;
                }
                if (isMappedV4)
                {
                    TEMemory::Copy(sender.Addr, addrBytes + 12, 4);
                    sender.IsV6 = false;
                }
                else
                {
                    TEMemory::Copy(sender.Addr, addrBytes, 16);
                    sender.IsV6 = true;
                }
                sender.Port = from6->sin6_port;
            }
            else
            {
                const auto *from4 = reinterpret_cast<const sockaddr_in *>(&from);
                TEMemory::Copy(sender.Addr, &from4->sin_addr.s_addr, 4);
                sender.IsV6 = false;
                sender.Port = from4->sin_port;
            }
            ProcessIncomingDatagram(sender, recvBuf, static_cast<size_t>(bytes), nowSec, callback);
        }
    }

    TickRetransmitsAndTimeouts(nowSec, callback);

    if (!m_PendingEvents.IsEmpty())
    {
        TEArray<NetEvent> drained = TEMove(m_PendingEvents);
        m_PendingEvents.Clear();
        for (size_t i = 0; i < drained.Num(); ++i)
        {
            if (callback)
                callback(drained[i]);
        }
    }
}

// ============================================================================
// NetworkManager Implementation
// ============================================================================
NetworkManager::NetworkManager(TERef<ITransport> transport) : m_Transport(transport) {}

NetworkManager::~NetworkManager() { Shutdown(); }

bool NetworkManager::StartHost(uint16_t port, uint16_t maxClients)
{
    if (!m_Transport)
        return false;
    const LaunchArgs &args = LaunchArgs::Get();
    if (args.SimulatedLatencyMs > 0.0f || args.SimulatedJitterMs > 0.0f || args.PacketLossPercentage > 0.0f)
        SetSimulatedConditions(args.SimulatedLatencyMs, args.SimulatedJitterMs, args.PacketLossPercentage);
    bool ok = m_Transport->StartServer(port, maxClients).IsOk();
    if (ok)
    {
        TEReflectionRegistry::Get().SetNetAuthorityHook(
            [](TEFunctionAuthorityGuard guard, void *, const TEString &) -> bool
            {
                // Host is both server and local player machine
                (void)guard;
                return true;
            });
    }
    return ok;
}

bool NetworkManager::StartServer(uint16_t port, uint16_t maxClients)
{
    if (!m_Transport)
        return false;
    const LaunchArgs &args = LaunchArgs::Get();
    if (args.SimulatedLatencyMs > 0.0f || args.SimulatedJitterMs > 0.0f || args.PacketLossPercentage > 0.0f)
        SetSimulatedConditions(args.SimulatedLatencyMs, args.SimulatedJitterMs, args.PacketLossPercentage);
    bool ok = m_Transport->StartServer(port, maxClients).IsOk();
    if (ok)
    {
        TEReflectionRegistry::Get().SetNetAuthorityHook(
            [](TEFunctionAuthorityGuard guard, void *, const TEString &funcName) -> bool
            {
                if (guard == TEFunctionAuthorityGuard::LocalOnly)
                {
                    TE_CORE_WARN("[Network] Blocked LocalOnly function '{}' on dedicated server", funcName.c_str());
                    return false;
                }
                return true;
            });
    }
    return ok;
}

bool NetworkManager::StartClient(const TEString &serverIp, uint16_t port)
{
    if (!m_Transport)
        return false;
    const LaunchArgs &args = LaunchArgs::Get();
    if (args.SimulatedLatencyMs > 0.0f || args.SimulatedJitterMs > 0.0f || args.PacketLossPercentage > 0.0f)
        SetSimulatedConditions(args.SimulatedLatencyMs, args.SimulatedJitterMs, args.PacketLossPercentage);
    bool ok = m_Transport->ConnectClient(serverIp, port).IsOk();
    if (ok)
    {
        TEReflectionRegistry::Get().SetNetAuthorityHook(
            [](TEFunctionAuthorityGuard guard, void *, const TEString &funcName) -> bool
            {
                if (guard == TEFunctionAuthorityGuard::ServerOnly)
                {
                    TE_CORE_WARN("[Network] Blocked ServerOnly function '{}' on client", funcName.c_str());
                    return false;
                }
                return true;
            });
    }
    return ok;
}

bool NetworkManager::StartFromLaunchArgs()
{
    const LaunchArgs &args = LaunchArgs::Get();
    if (args.SimulatedLatencyMs > 0.0f || args.SimulatedJitterMs > 0.0f || args.PacketLossPercentage > 0.0f)
    {
        SetSimulatedConditions(args.SimulatedLatencyMs, args.SimulatedJitterMs, args.PacketLossPercentage);
    }

    if (args.IsDedicatedServer)
    {
        return StartServer(args.ServerPort);
    }
    if (args.IsListenServer)
    {
        return StartHost(args.ServerPort);
    }
    if (!args.ConnectAddress.IsEmpty())
    {
        TEString ip = args.ConnectAddress;
        uint16_t port = args.ServerPort;
        size_t colonPos = args.ConnectAddress.find(':');
        if (colonPos != TEString::npos)
        {
            ip = args.ConnectAddress.Substr(0, colonPos);
            int parsedPort = args.ConnectAddress.Substr(colonPos + 1).ToInt();
            if (parsedPort > 0 && parsedPort < 65536)
                port = static_cast<uint16_t>(parsedPort);
        }
        return StartClient(ip, port);
    }
    return false;
}

void NetworkManager::Shutdown()
{
    TEReflectionRegistry::Get().SetNetAuthorityHook(nullptr);
    if (m_Transport)
        m_Transport->Shutdown();
    m_NetworkEntities.Clear();
    m_DirtyObjects.Clear();
    m_Clients.Clear();
}

void NetworkManager::RegisterClient(ClientId clientId, const TEVector2 &initialPos)
{
    NetClientState &state = m_Clients[clientId];
    state.Id = clientId;
    state.Position = initialPos;
    state.BytesSentThisTick = 0;
}

void NetworkManager::UnregisterClient(ClientId clientId) { m_Clients.Remove(clientId); }

void NetworkManager::UpdateClientPosition(ClientId clientId, const TEVector2 &worldPos)
{
    if (auto *client = m_Clients.Find(clientId))
        client->Position = worldPos;
}

void NetworkManager::SetClientBandwidthBudget(ClientId clientId, size_t bytesPerTick)
{
    if (auto *client = m_Clients.Find(clientId))
        client->BandwidthBudgetBytes = bytesPerTick;
}

void NetworkManager::UpdateObjectPosition(NetId netId, const TEVector2 &worldPos)
{
    if (NetworkObjectComponent *obj = GetNetworkObject(netId))
    {
        obj->WorldPosition = worldPos;
        m_SpatialGrid.UpdateEntity(netId, worldPos);
    }
}

void NetworkManager::MarkObjectDirty(NetId netId)
{
    NetworkObjectComponent *netObj = GetNetworkObject(netId);
    if (!netObj || netObj->IsInDirtyList)
        return;
    netObj->IsInDirtyList = true;
    m_DirtyObjects.Add(netId);
}

NetId NetworkManager::RegisterNetworkEntity(EntityID entityId, ClientId owner)
{
    if (!m_EntityManager || entityId == NullEntity)
        return 0;

    NetworkObjectComponent *netObj = m_EntityManager->GetComponent<NetworkObjectComponent>(entityId);
    if (!netObj)
        return 0;

    NetId assignedId = netObj->NetworkId != 0 ? netObj->NetworkId : m_NextNetId++;
    netObj->NetworkId = assignedId;
    netObj->OwnerClientId = owner;
    if (m_Transport && m_Transport->IsServer())
    {
        netObj->Role = ENetworkRole::Authority;
    }
    else
    {
        netObj->Role = (m_Transport && owner == m_Transport->GetLocalClientId()) ? ENetworkRole::AutonomousProxy
                                                                                 : ENetworkRole::SimulatedProxy;
    }

    m_NetworkEntities[assignedId] = entityId;
    m_SpatialGrid.UpdateEntity(assignedId, netObj->WorldPosition);
    if (netObj->HasDirtyProperties())
        MarkObjectDirty(assignedId);
    return assignedId;
}

void NetworkManager::UnregisterNetworkObject(NetId netId)
{
    if (m_Transport && m_Transport->IsServer())
    {
        for (auto &pair : m_Clients)
        {
            if (pair.second.RelevantObjects.Contains(netId))
            {
                SendDespawn(pair.first, netId);
                pair.second.RelevantObjects.Remove(netId);
            }
        }
    }

    if (NetworkObjectComponent *obj = GetNetworkObject(netId))
    {
        obj->IsInDirtyList = false;
    }
    for (size_t i = m_DirtyObjects.Num(); i > 0; --i)
    {
        if (m_DirtyObjects[i - 1] == netId)
            m_DirtyObjects.RemoveAt(i - 1);
    }
    m_NetworkEntities.Remove(netId);
    m_SpatialGrid.RemoveEntity(netId);
}

EntityID NetworkManager::GetNetworkEntity(NetId netId) const
{
    if (const EntityID *found = m_NetworkEntities.Find(netId))
        return *found;
    return NullEntity;
}

NetworkObjectComponent *NetworkManager::GetNetworkObject(NetId netId)
{
    if (!m_EntityManager)
        return nullptr;
    if (const EntityID *found = m_NetworkEntities.Find(netId))
    {
        if (m_EntityManager->IsValid(*found))
            return m_EntityManager->GetComponent<NetworkObjectComponent>(*found);
    }
    return nullptr;
}

void *NetworkManager::ResolveTargetInstance(EntityID entityId, const NetworkObjectComponent *obj) const
{
    if (!m_EntityManager || !obj || entityId == NullEntity || obj->GetTargetComponentID() == NullComponentID)
        return nullptr;
    return m_EntityManager->GetComponentRaw(entityId, obj->GetTargetComponentID());
}

void NetworkManager::SendSpawnBaseline(ClientId clientId, NetId netId, EntityID entityId, NetworkObjectComponent *obj)
{
    if (!m_Transport || !obj)
        return;
    BitStreamWriter writer;
    writer.WriteValue<uint8_t>(static_cast<uint8_t>(ENetPacketKind::SpawnBaseline));
    writer.WriteValue<uint32_t>(m_CurrentTick);
    writer.WriteValue<NetId>(netId);
    writer.WriteValue<ClientId>(obj->OwnerClientId);
    obj->SerializeFiltered(writer, clientId, true, ResolveTargetInstance(entityId, obj));
    m_Transport->SendPacket(clientId, ENetChannel::ReliableOrdered, writer.GetData(), writer.GetByteLength());
}

void NetworkManager::SendDespawn(ClientId clientId, NetId netId)
{
    if (!m_Transport)
        return;
    BitStreamWriter writer;
    writer.WriteValue<uint8_t>(static_cast<uint8_t>(ENetPacketKind::Despawn));
    writer.WriteValue<uint32_t>(m_CurrentTick);
    writer.WriteValue<NetId>(netId);
    m_Transport->SendPacket(clientId, ENetChannel::ReliableOrdered, writer.GetData(), writer.GetByteLength());
}

void NetworkManager::SyncClientRelevancyAndBaselines(NetClientState &client)
{
    TESet<NetId> nowRelevant;
    TEArray<NetId> spatialIds = m_SpatialGrid.QueryRelevantEntities(client.Position, 1);
    for (size_t i = 0; i < spatialIds.Num(); ++i)
        nowRelevant.Add(spatialIds[i]);

    for (auto &objPair : m_NetworkEntities)
    {
        NetworkObjectComponent *obj = GetNetworkObject(objPair.first);
        if (obj && (obj->AlwaysRelevant || obj->OwnerClientId == client.Id))
            nowRelevant.Add(objPair.first);
    }

    // Spawn newly relevant entities with reliable baseline snapshot (handles late-joiners!)
    for (const NetId id : nowRelevant)
    {
        if (!client.RelevantObjects.Contains(id))
        {
            EntityID ent = GetNetworkEntity(id);
            if (auto *obj = GetNetworkObject(id))
            {
                SendSpawnBaseline(client.Id, id, ent, obj);
                client.RelevantObjects.Add(id);
            }
        }
    }

    // Despawn entities that left relevancy
    TEArray<NetId> removed;
    for (const NetId id : client.RelevantObjects)
    {
        if (!nowRelevant.Contains(id))
            removed.Add(id);
    }
    for (size_t i = 0; i < removed.Num(); ++i)
    {
        SendDespawn(client.Id, removed[i]);
        client.RelevantObjects.Remove(removed[i]);
    }
}

void NetworkManager::FlushDirtyBatches()
{
    if (m_DirtyObjects.IsEmpty() || m_Clients.IsEmpty())
        return;

    // Pack multiple dirty entity deltas into MTU-safe datagrams per client
    for (auto &clientPair : m_Clients)
    {
        NetClientState &client = clientPair.second;
        client.BytesSentThisTick = 0;

        BitStreamWriter batch;
        batch.WriteValue<uint8_t>(static_cast<uint8_t>(ENetPacketKind::DeltaBatch));
        batch.WriteValue<uint32_t>(m_CurrentTick);
        uint16_t packedCount = 0;
        BitStreamWriter entriesBuf;

        auto flushBatch = [&]()
        {
            if (packedCount == 0)
                return;
            batch.WriteValue<uint16_t>(packedCount);
            const auto &rawBuf = entriesBuf.GetBuffer();
            size_t rawLen = entriesBuf.GetByteLength();
            for (size_t b = 0; b < rawLen; ++b)
                batch.WriteValue<uint8_t>(rawBuf[b]);

            size_t pktSize = batch.GetByteLength();
            m_Transport->SendPacket(client.Id, ENetChannel::UnreliableSequenced, batch.GetData(), pktSize);
            client.BytesSentThisTick += pktSize;

            batch = BitStreamWriter();
            batch.WriteValue<uint8_t>(static_cast<uint8_t>(ENetPacketKind::DeltaBatch));
            batch.WriteValue<uint32_t>(m_CurrentTick);
            entriesBuf = BitStreamWriter();
            packedCount = 0;
        };

        for (size_t i = 0; i < m_DirtyObjects.Num(); ++i)
        {
            NetId netId = m_DirtyObjects[i];
            EntityID ent = GetNetworkEntity(netId);
            NetworkObjectComponent *obj = GetNetworkObject(netId);
            if (!obj || !obj->HasAuthority() || !obj->HasDirtyProperties())
                continue;
            if (!client.RelevantObjects.Contains(netId))
                continue;

            BitStreamWriter singleObj;
            if (obj->SerializeFiltered(singleObj, client.Id, false, ResolveTargetInstance(ent, obj)) == 0)
                continue;

            size_t entryBytes = sizeof(NetId) + singleObj.GetByteLength();
            if (client.BytesSentThisTick + entryBytes > client.BandwidthBudgetBytes)
                continue;

            if (packedCount > 0 && (entriesBuf.GetByteLength() + entryBytes + 16) > kMaxBatchBytes)
                flushBatch();

            entriesBuf.WriteValue<NetId>(netId);
            const auto &objBuf = singleObj.GetBuffer();
            size_t objLen = singleObj.GetByteLength();
            for (size_t b = 0; b < objLen; ++b)
                entriesBuf.WriteValue<uint8_t>(objBuf[b]);
            ++packedCount;
        }
        flushBatch();
    }

    for (size_t i = 0; i < m_DirtyObjects.Num(); ++i)
    {
        if (NetworkObjectComponent *obj = GetNetworkObject(m_DirtyObjects[i]))
        {
            obj->ClearDirty();
            obj->IsInDirtyList = false;
        }
    }
    m_DirtyObjects.Clear();
}

void NetworkManager::OnFixedTick(float deltaFixedTime)
{
    (void)deltaFixedTime;
    m_CurrentTick++;

    if (!m_Transport)
        return;

    m_Transport->PollEvents([this](const NetEvent &evt) { HandleInboundPacket(evt); });

    if (m_Transport->IsServer())
    {
        for (auto &pair : m_Clients)
            SyncClientRelevancyAndBaselines(pair.second);
        FlushDirtyBatches();
    }
}

void NetworkManager::WriteScriptArg(BitStreamWriter &writer, const TScriptValue &val)
{
    writer.WriteValue<uint8_t>(static_cast<uint8_t>(val.type));
    switch (val.type)
    {
    case EScriptValueType::Bool:
        writer.WriteBit(val.AsBool());
        break;
    case EScriptValueType::Number:
        writer.WriteValue<double>(val.AsNumber());
        break;
    case EScriptValueType::String:
        writer.WriteString(val.AsString());
        break;
    case EScriptValueType::Vec2:
        writer.WriteValue<TEVector2>(val.AsVec2());
        break;
    case EScriptValueType::Vec3:
        writer.WriteValue<TEVector>(val.AsVec3());
        break;
    case EScriptValueType::Vec4:
    case EScriptValueType::Color:
        writer.WriteValue<TEVector4>(val.AsVec4());
        break;
    case EScriptValueType::Entity:
        writer.WriteValue<uint64_t>(val.AsEntity().entityID);
        break;
    case EScriptValueType::AssetRef:
    case EScriptValueType::ObjectRef:
        writer.WriteValue<uint64_t>(val.AsHandle().id);
        writer.WriteValue<TETypeId>(val.AsHandle().typeId);
        break;
    default:
        break;
    }
}

TScriptValue NetworkManager::ReadScriptArg(BitStreamReader &reader)
{
    EScriptValueType t = static_cast<EScriptValueType>(reader.ReadValue<uint8_t>());
    switch (t)
    {
    case EScriptValueType::Bool:
        return TScriptValue::Bool(reader.ReadBit());
    case EScriptValueType::Number:
        return TScriptValue::Number(reader.ReadValue<double>());
    case EScriptValueType::String:
        return TScriptValue::String(reader.ReadString());
    case EScriptValueType::Vec2:
        return TScriptValue::Vec2(reader.ReadValue<TEVector2>());
    case EScriptValueType::Vec3:
        return TScriptValue::Vec3(reader.ReadValue<TEVector>());
    case EScriptValueType::Vec4:
        return TScriptValue::Vec4(reader.ReadValue<TEVector4>());
    case EScriptValueType::Color:
        return TScriptValue::Color(reader.ReadValue<TEVector4>());
    case EScriptValueType::Entity:
        return TScriptValue::Entity(reader.ReadValue<uint64_t>());
    case EScriptValueType::AssetRef:
    {
        uint64_t id = reader.ReadValue<uint64_t>();
        TETypeId tid = reader.ReadValue<TETypeId>();
        return TScriptValue::AssetRef(id, tid);
    }
    case EScriptValueType::ObjectRef:
    {
        uint64_t id = reader.ReadValue<uint64_t>();
        TETypeId tid = reader.ReadValue<TETypeId>();
        return TScriptValue::ObjectRef(id, tid);
    }
    default:
        return TScriptValue::Nil();
    }
}

bool NetworkManager::SendServerRPC(NetId targetNetId, TEFuncId funcId, TESpan<const TScriptValue> args,
                                   ENetChannel channel)
{
    if (!m_Transport || m_Transport->IsServer() || funcId == TE_INVALID_FUNC_ID)
        return false;
    BitStreamWriter writer;
    writer.WriteValue<uint8_t>(static_cast<uint8_t>(ENetPacketKind::RPC));
    writer.WriteValue<uint32_t>(m_CurrentTick);
    writer.WriteValue<NetId>(targetNetId);
    writer.WriteValue<TEFuncId>(funcId);
    writer.WriteValue<uint16_t>(static_cast<uint16_t>(args.size()));
    for (size_t i = 0; i < args.size(); ++i)
        WriteScriptArg(writer, args[i]);
    return m_Transport->SendPacket(0, channel, writer.GetData(), writer.GetByteLength());
}

bool NetworkManager::SendClientRPC(ClientId clientId, NetId targetNetId, TEFuncId funcId,
                                   TESpan<const TScriptValue> args, ENetChannel channel)
{
    if (!m_Transport || !m_Transport->IsServer() || funcId == TE_INVALID_FUNC_ID)
        return false;
    BitStreamWriter writer;
    writer.WriteValue<uint8_t>(static_cast<uint8_t>(ENetPacketKind::RPC));
    writer.WriteValue<uint32_t>(m_CurrentTick);
    writer.WriteValue<NetId>(targetNetId);
    writer.WriteValue<TEFuncId>(funcId);
    writer.WriteValue<uint16_t>(static_cast<uint16_t>(args.size()));
    for (size_t i = 0; i < args.size(); ++i)
        WriteScriptArg(writer, args[i]);
    return m_Transport->SendPacket(clientId, channel, writer.GetData(), writer.GetByteLength());
}

void NetworkManager::SendMulticastRPC(NetId targetNetId, TEFuncId funcId, TESpan<const TScriptValue> args,
                                      ENetChannel channel)
{
    if (!m_Transport || !m_Transport->IsServer() || funcId == TE_INVALID_FUNC_ID)
        return;
    for (auto &pair : m_Clients)
    {
        if (pair.second.RelevantObjects.Contains(targetNetId))
            SendClientRPC(pair.first, targetNetId, funcId, args, channel);
    }
}

void NetworkManager::HandleInboundPacket(const NetEvent &evt)
{
    if (evt.Type == ENetEventType::Connected)
    {
        if (m_Transport && m_Transport->IsServer())
            RegisterClient(evt.ClientId);
        return;
    }
    if (evt.Type == ENetEventType::Disconnected)
    {
        if (m_Transport && m_Transport->IsServer())
            UnregisterClient(evt.ClientId);
        return;
    }

    if (evt.Type != ENetEventType::DataReceived || evt.Payload.Size() == 0)
        return;

    BitStreamReader reader(evt.Payload.Data(), evt.Payload.Size());
    ENetPacketKind kind = static_cast<ENetPacketKind>(reader.ReadValue<uint8_t>());
    uint32_t packetTick = reader.ReadValue<uint32_t>();
    (void)packetTick;

    switch (kind)
    {
    case ENetPacketKind::SpawnBaseline:
    {
        NetId targetNetId = reader.ReadValue<NetId>();
        ClientId ownerId = reader.ReadValue<ClientId>();
        EntityID ent = GetNetworkEntity(targetNetId);
        if (NetworkObjectComponent *targetObj = GetNetworkObject(targetNetId))
        {
            targetObj->OwnerClientId = ownerId;
            targetObj->Deserialize(reader, ResolveTargetInstance(ent, targetObj));
        }
        break;
    }
    case ENetPacketKind::DeltaBatch:
    {
        uint16_t count = reader.ReadValue<uint16_t>();
        for (uint16_t i = 0; i < count; ++i)
        {
            NetId targetNetId = reader.ReadValue<NetId>();
            EntityID ent = GetNetworkEntity(targetNetId);
            if (NetworkObjectComponent *targetObj = GetNetworkObject(targetNetId))
                targetObj->Deserialize(reader, ResolveTargetInstance(ent, targetObj));
            else
                break;
        }
        break;
    }
    case ENetPacketKind::Despawn:
    {
        NetId targetNetId = reader.ReadValue<NetId>();
        m_NetworkEntities.Remove(targetNetId);
        m_SpatialGrid.RemoveEntity(targetNetId);
        break;
    }
    case ENetPacketKind::RPC:
    {
        NetId targetNetId = reader.ReadValue<NetId>();
        TEFuncId funcId = reader.ReadValue<TEFuncId>();
        uint16_t argCount = reader.ReadValue<uint16_t>();
        TEArray<TScriptValue> args;
        args.Reserve(argCount);
        for (uint16_t i = 0; i < argCount; ++i)
            args.Add(ReadScriptArg(reader));

        const TEFunctionDesc *fn = TEReflectionRegistry::Get().FindFunctionById(funcId);
        NetworkObjectComponent *targetObj = GetNetworkObject(targetNetId);
        if (!fn || !fn->IsValid())
            return;

        if (m_Transport && m_Transport->IsServer())
        {
            if (!fn->Net.IsServer() && (fn->Flags & TEFunc_NetServer) == 0)
                return;
            if (targetObj && targetObj->OwnerClientId != evt.ClientId)
                return; // Ownership validation
            fn->CallOn(targetObj, TESpan<const TScriptValue>(args.Data(), args.Num()));
        }
        else
        {
            if (!fn->Net.IsClient() && !fn->Net.IsMulticast() &&
                (fn->Flags & (TEFunc_NetClient | TEFunc_NetMulticast)) == 0)
                return;
            fn->CallOn(targetObj, TESpan<const TScriptValue>(args.Data(), args.Num()));
        }
        break;
    }
    default:
        break;
    }
}
