#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEResult.hpp"
#include "EngineTypes/TEFunction.hpp"

// ============================================================================
// Network Delivery Channels
// ============================================================================
enum class ENetChannel : uint8_t
{
    UnreliableUnordered = 0, // High-frequency inputs, loss acceptable
    UnreliableSequenced = 1, // State snapshots, drop older out-of-order packets
    ReliableOrdered = 2      // Entity spawns, critical RPCs, chat
};

// ============================================================================
// Network Event Types
// ============================================================================
enum class ENetEventType : uint8_t
{
    Connected,
    Disconnected,
    DataReceived
};

// ============================================================================
// Network Event Data
// ============================================================================
struct NetEvent
{
    ENetEventType Type;
    uint16_t ClientId = 0;
    ENetChannel Channel = ENetChannel::ReliableOrdered;
    TEArray<uint8_t> Payload;
};

using NetEventCallback = TEFunction<void(const NetEvent &)>;

// ============================================================================
// Low-Level Transport Interface
// ============================================================================
class TE_API ITransport
{
public:
    virtual ~ITransport() = default;

    // Server and Client Connection Management
    virtual TEResult<bool, TEString> StartServer(uint16_t port, uint16_t maxClients) = 0;
    virtual TEResult<bool, TEString> ConnectClient(const TEString &address, uint16_t port) = 0;
    virtual void Disconnect(uint16_t clientId) = 0;
    virtual void Shutdown() = 0;

    // Event Polling & Packet Dispatch
    virtual void PollEvents(NetEventCallback callback) = 0;
    virtual bool SendPacket(uint16_t clientId, ENetChannel channel, const void *dataBuffer, size_t sizeBytes) = 0;
    virtual bool IsServer() const = 0;
    virtual bool IsConnected() const = 0;
    virtual uint16_t GetLocalClientId() const = 0;

    // Optional Network Emulation (latency/jitter in ms, packetLoss in 0-100%)
    virtual void SetSimulatedConditions(float latencyMs, float jitterMs, float packetLossPct)
    {
        (void)latencyMs;
        (void)jitterMs;
        (void)packetLossPct;
    }
};
