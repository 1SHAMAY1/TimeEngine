#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "BitStream.hpp"
#include "TEFastArraySerializer.hpp"
#include "NetworkRegistry.hpp"
#include "NetworkObjectComponent.hpp"
#include "PredictionSubsystem.hpp"
#include "SpatialHashGrid.hpp"
#include "LoopbackTransport.hpp"
#include "UdpTransport.hpp"
#include "NetworkManager.hpp"
#include "EntityManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "Time/Instrumentor.hpp"

// FastArray test structures
struct TestInventoryItem : public TEFastArraySerializerItem
{
    int32_t ItemID = 0;
    int32_t Quantity = 1;
};

struct TestInventoryList : public TEFastArraySerializer<TestInventoryItem, TestInventoryList>
{
    void SerializeItem(BitStreamWriter &writer, const TestInventoryItem &item) const
    {
        writer.WriteValue<int32_t>(item.ItemID);
        writer.WriteValue<int32_t>(item.Quantity);
    }

    void DeserializeItem(BitStreamReader &reader, TestInventoryItem &item)
    {
        item.ItemID = reader.ReadValue<int32_t>();
        item.Quantity = reader.ReadValue<int32_t>();
    }
};

TE_TEST_CASE(NetworkSystem, BitStream_ReadWriteBits)
{
    BitStreamWriter writer(64);
    writer.WriteBits(0b1011, 4);
    writer.WriteBit(true);
    writer.WriteBits(42, 8);
    writer.WriteString("TimeEngine");

    BitStreamReader reader(writer.GetData(), writer.GetByteLength());
    uint64_t bits4 = reader.ReadBits(4);
    bool bVal = reader.ReadBit();
    uint64_t bits8 = reader.ReadBits(8);
    TEString str = reader.ReadString();

    TE_CHECK_EQ(bits4, 0b1011ULL);
    TE_CHECK(bVal);
    TE_CHECK_EQ(bits8, 42ULL);
    TE_CHECK_EQ(str, "TimeEngine");
}

TE_TEST_CASE(NetworkSystem, QuantizedVector2_Accuracy)
{
    BitStreamWriter writer;
    TEVector2 original(123.45f, -678.90f);
    TEVector2 minBound(-2000.0f, -2000.0f);
    TEVector2 maxBound(2000.0f, 2000.0f);

    writer.WriteQuantizedVector2(original, minBound, maxBound, 16);

    BitStreamReader reader(writer.GetData(), writer.GetByteLength());
    TEVector2 reconstructed = reader.ReadQuantizedVector2(minBound, maxBound, 16);

    float errorX = ::Abs(original.x - reconstructed.x);
    float errorY = ::Abs(original.y - reconstructed.y);

    TE_CHECK(errorX < 0.1f);
    TE_CHECK(errorY < 0.1f);
}

TE_TEST_CASE(NetworkSystem, FastArray_DeltaReplication)
{
    TestInventoryList serverList;
    TestInventoryList clientList;

    auto &item1 = serverList.AddDefaulted();
    item1.ItemID = 101;
    item1.Quantity = 5;

    auto &item2 = serverList.AddDefaulted();
    item2.ItemID = 202;
    item2.Quantity = 1;

    BitStreamWriter writer1;
    serverList.NetDeltaSerialize(writer1, 0);

    BitStreamReader reader1(writer1.GetData(), writer1.GetByteLength());
    clientList.NetDeltaDeserialize(reader1);

    TE_CHECK_EQ(clientList.Items.Size(), 2ULL);
    TE_CHECK_EQ(clientList.Items[0].ItemID, 101);
    TE_CHECK_EQ(clientList.Items[0].Quantity, 5);
    TE_CHECK_EQ(clientList.Items[1].ItemID, 202);
    TE_CHECK_EQ(clientList.Items[1].Quantity, 1);

    int32_t lastClientAckKey = serverList.ArrayReplicationKey;

    serverList.Items[0].Quantity = 10;
    serverList.MarkItemDirty(serverList.Items[0]);
    serverList.RemoveAt(1);

    BitStreamWriter writer2;
    serverList.NetDeltaSerialize(writer2, lastClientAckKey);

    BitStreamReader reader2(writer2.GetData(), writer2.GetByteLength());
    clientList.NetDeltaDeserialize(reader2);

    TE_CHECK_EQ(clientList.Items.Size(), 1ULL);
    TE_CHECK_EQ(clientList.Items[0].ItemID, 101);
    TE_CHECK_EQ(clientList.Items[0].Quantity, 10);
}

TE_TEST_CASE(NetworkSystem, Prediction_ReconcileMisprediction)
{
    PredictionSubsystem prediction;
    uint32_t startTick = 10;

    for (uint32_t t = startTick; t < startTick + 10; ++t)
    {
        ClientInputFrame input;
        input.Tick = t;
        input.MoveInput = TEVector2(1.0f, 0.0f);
        prediction.RecordInputAndPredict(t, input, TEVector2(static_cast<float>(t * 10), 0.0f), TEVector2(10.0f, 0.0f));
    }

    TEVector2 serverPos(115.0f, 0.0f);
    TEVector2 serverVel(5.0f, 0.0f);
    TEVector2 correctedPos;
    TEVector2 correctedVel;
    uint32_t rewindCount = 0;

    bool reconciled = prediction.Reconcile(12, serverPos, serverVel, correctedPos, correctedVel, 19, rewindCount);

    TE_CHECK(reconciled);
    TE_CHECK_EQ(rewindCount, 7U);
    TE_CHECK(correctedPos.x < 190.0f);
}

TE_TEST_CASE(NetworkSystem, SpatialGrid_RelevanceCulling)
{
    SpatialHashGrid grid;
    grid.CellSize = 1000.0f;

    grid.UpdateEntity(1, TEVector2(500.0f, 500.0f));
    grid.UpdateEntity(2, TEVector2(1200.0f, 500.0f));
    grid.UpdateEntity(3, TEVector2(5000.0f, 5000.0f));

    TEArray<NetId> relevant = grid.QueryRelevantEntities(TEVector2(100.0f, 100.0f), 1);

    TE_CHECK(relevant.Contains(1));
    TE_CHECK(relevant.Contains(2));
    TE_CHECK(!relevant.Contains(3));
}

TE_TEST_CASE(NetworkSystem, Loopback_TransportSendReceive)
{
    auto serverTransport = CreateRef<LoopbackTransport>();
    auto clientTransport = CreateRef<LoopbackTransport>();

    serverTransport->StartServer(7777, 4);
    serverTransport->ConnectToPeer(clientTransport);

    uint32_t magicPayload = 0xDEADBEEF;
    clientTransport->SendPacket(0, ENetChannel::ReliableOrdered, &magicPayload, sizeof(magicPayload));

    bool received = false;
    serverTransport->PollEvents(
        [&received, magicPayload](const NetEvent &evt)
        {
            if (evt.Type == ENetEventType::DataReceived && evt.Payload.Size() == sizeof(uint32_t))
            {
                uint32_t val = *reinterpret_cast<const uint32_t *>(evt.Payload.Data());
                if (val == magicPayload)
                {
                    received = true;
                }
            }
        });

    TE_CHECK(received);
}

struct TestNetEntityState
{
    int32_t Health = 100;
    int32_t SecretOwnerMana = 50;
    int32_t InitialSeed = 777;
    int32_t LastOldHealth = -1;
    bool OnRepFired = false;
    int32_t ExtraSlots[66]{};
};

TE_TEST_CASE(NetworkSystem, PushDirty_Over64SlotsAndConditions)
{
    const TEString clsName = "TestNetEntityState_P4";
    auto &netReg = NetworkRegistry::Get();
    netReg.ClearClass(clsName);

    uint32_t sHealth = netReg.RegisterReplicatedProperty<TestNetEntityState, int32_t>(
        clsName, "Health", "Int", offsetof(TestNetEntityState, Health), sizeof(int32_t), TEProp_Replicated,
        [](void *inst, const void *oldVal)
        {
            auto *s = static_cast<TestNetEntityState *>(inst);
            s->OnRepFired = true;
            s->LastOldHealth = *static_cast<const int32_t *>(oldVal);
        });
    uint32_t sOwnerMana = netReg.RegisterReplicatedProperty<TestNetEntityState, int32_t>(
        clsName, "SecretOwnerMana", "Int", offsetof(TestNetEntityState, SecretOwnerMana), sizeof(int32_t),
        TEProp_Replicated | TEProp_OwnerOnly);
    uint32_t sInitSeed = netReg.RegisterReplicatedProperty<TestNetEntityState, int32_t>(
        clsName, "InitialSeed", "Int", offsetof(TestNetEntityState, InitialSeed), sizeof(int32_t),
        TEProp_Replicated | TEProp_InitialOnly);

    uint32_t lastSlot = 0;
    for (int i = 0; i < 66; ++i)
    {
        lastSlot = netReg.RegisterReplicatedProperty<TestNetEntityState, int32_t>(
            clsName, "Extra" + TEString::FromInt(i), "Int",
            offsetof(TestNetEntityState, ExtraSlots) + static_cast<size_t>(i) * sizeof(int32_t), sizeof(int32_t),
            TEProp_Replicated);
    }
    TE_CHECK(lastSlot >= 68u);

    TestNetEntityState serverState;
    serverState.Health = 80;
    serverState.SecretOwnerMana = 99;
    serverState.InitialSeed = 12345;
    serverState.ExtraSlots[65] = 4242;

    NetworkObjectComponent serverObj;
    serverObj.OwnerClientId = 1;
    serverObj.Role = ENetworkRole::Authority;
    serverObj.InitializeTarget(clsName, ComponentTypeID::Get<TestNetEntityState>(), sizeof(serverState));
    serverObj.MarkPropertyDirty(sHealth);
    serverObj.MarkPropertyDirty(sOwnerMana);
    serverObj.MarkPropertyDirty(sInitSeed);
    serverObj.MarkPropertyDirty(lastSlot);

    // Non-owner delta omits OwnerOnly & InitialOnly, keeps Health & slot >= 68
    BitStreamWriter nonOwnerW;
    uint32_t nonOwnerCount = serverObj.SerializeFiltered(nonOwnerW, 2, false, &serverState);
    TE_CHECK_EQ(nonOwnerCount, 2u);

    TestNetEntityState client2State;
    NetworkObjectComponent client2Obj;
    client2Obj.InitializeTarget(clsName, ComponentTypeID::Get<TestNetEntityState>(), sizeof(client2State));
    BitStreamReader nonOwnerR(nonOwnerW.GetData(), nonOwnerW.GetByteLength());
    client2Obj.Deserialize(nonOwnerR, &client2State);
    TE_CHECK_EQ(client2State.Health, 80);
    TE_CHECK(client2State.OnRepFired);
    TE_CHECK_EQ(client2State.LastOldHealth, 100);
    TE_CHECK_EQ(client2State.SecretOwnerMana, 50); // Filtered out (OwnerOnly)
    TE_CHECK_EQ(client2State.InitialSeed, 777);    // Filtered out (InitialOnly on delta)
    TE_CHECK_EQ(client2State.ExtraSlots[65], 4242);

    // Owner initial baseline gets ALL 69 properties including OwnerOnly & InitialOnly
    BitStreamWriter ownerBaseW;
    uint32_t ownerBaseCount = serverObj.SerializeFiltered(ownerBaseW, 1, true, &serverState);
    TE_CHECK_EQ(ownerBaseCount, 69u);

    TestNetEntityState client1State;
    NetworkObjectComponent client1Obj;
    client1Obj.InitializeTarget(clsName, ComponentTypeID::Get<TestNetEntityState>(), sizeof(client1State));
    BitStreamReader ownerBaseR(ownerBaseW.GetData(), ownerBaseW.GetByteLength());
    client1Obj.Deserialize(ownerBaseR, &client1State);
    TE_CHECK_EQ(client1State.SecretOwnerMana, 99);
    TE_CHECK_EQ(client1State.InitialSeed, 12345);
    netReg.ClearClass(clsName);
}

TE_TEST_CASE(NetworkSystem, MultiClient_RelevancyLateJoinAndRPC)
{
    auto srvT = CreateRef<LoopbackTransport>();
    auto c1T = CreateRef<LoopbackTransport>();
    auto c2T = CreateRef<LoopbackTransport>();

    EntityManager srvEM;
    EntityManager c1EM;
    EntityManager c2EM;

    NetworkManager serverMgr(srvT);
    NetworkManager c1Mgr(c1T);
    NetworkManager c2Mgr(c2T);
    serverMgr.SetEntityManager(&srvEM);
    c1Mgr.SetEntityManager(&c1EM);
    c2Mgr.SetEntityManager(&c2EM);

    TE_CHECK(serverMgr.StartServer(7777, 8));
    srvT->ConnectToPeer(c1T);
    srvT->ConnectToPeer(c2T);

    const TEString clsName = "TestNetMulti_P4";
    NetworkRegistry::Get().ClearClass(clsName);
    uint32_t sHp = NetworkRegistry::Get().RegisterReplicatedProperty<TestNetEntityState, int32_t>(
        clsName, "Health", "Int", offsetof(TestNetEntityState, Health), sizeof(int32_t), TEProp_Replicated);

    EntityID srvEnt = srvEM.CreateEntity();
    auto *srvState = srvEM.AddComponent<TestNetEntityState>(srvEnt);
    srvState->Health = 75;
    auto *srvObj = srvEM.AddComponent<NetworkObjectComponent>(srvEnt);
    srvObj->WorldPosition = TEVector2(100.0f, 100.0f);
    srvObj->InitializeTarget(clsName, ComponentTypeID::Get<TestNetEntityState>(), sizeof(TestNetEntityState));
    NetId id = serverMgr.RegisterNetworkEntity(srvEnt, 1);

    EntityID c1Ent = c1EM.CreateEntity();
    auto *c1State = c1EM.AddComponent<TestNetEntityState>(c1Ent);
    c1State->Health = 10;
    auto *c1Obj = c1EM.AddComponent<NetworkObjectComponent>(c1Ent);
    c1Obj->NetworkId = id;
    c1Obj->InitializeTarget(clsName, ComponentTypeID::Get<TestNetEntityState>(), sizeof(TestNetEntityState));
    c1Mgr.RegisterNetworkEntity(c1Ent, 1);

    EntityID c2Ent = c2EM.CreateEntity();
    auto *c2State = c2EM.AddComponent<TestNetEntityState>(c2Ent);
    c2State->Health = 10;
    auto *c2Obj = c2EM.AddComponent<NetworkObjectComponent>(c2Ent);
    c2Obj->NetworkId = id;
    c2Obj->InitializeTarget(clsName, ComponentTypeID::Get<TestNetEntityState>(), sizeof(TestNetEntityState));
    c2Mgr.RegisterNetworkEntity(c2Ent, 1);

    // Server tick connects both clients, sends SpawnBaseline to relevant client 1; client 2 is far away
    serverMgr.OnFixedTick(0.016f);
    serverMgr.UpdateClientPosition(1, TEVector2(100.0f, 100.0f));
    serverMgr.UpdateClientPosition(2, TEVector2(9000.0f, 9000.0f));
    c1Mgr.OnFixedTick(0.016f);
    c2Mgr.OnFixedTick(0.016f);
    TE_CHECK_EQ(c1EM.GetComponent<TestNetEntityState>(c1Ent)->Health, 75);

    // Push-dirty mutation reaches client 1 via batched delta
    srvEM.GetComponent<TestNetEntityState>(srvEnt)->Health = 42;
    srvEM.GetComponent<NetworkObjectComponent>(srvEnt)->MarkPropertyDirty(sHp);
    serverMgr.MarkObjectDirty(id);
    serverMgr.OnFixedTick(0.016f);
    c1Mgr.OnFixedTick(0.016f);
    TE_CHECK_EQ(c1EM.GetComponent<TestNetEntityState>(c1Ent)->Health, 42);

    // Compact TEFuncId Server RPC ownership check
    static int s_ServerRpcCalls = 0;
    static double s_LastRpcArg = 0.0;
    s_ServerRpcCalls = 0;
    s_LastRpcArg = 0.0;
    TEFunctionDesc rpcDesc;
    rpcDesc.Name = "TestNet.ServerHeal";
    rpcDesc.Net.SetCallWire(TEFunctionCallWire::Server);
    rpcDesc.Net.SetReliability(TENetReliability::Reliable);
    rpcDesc.SyncFlagsFromSpec();
    TE_CHECK((rpcDesc.Flags & (TEFunc_NetServer | TEFunc_NetReliable)) == (TEFunc_NetServer | TEFunc_NetReliable));
    rpcDesc.Thunk = [](void *, TESpan<const TScriptValue> args) -> TScriptValue
    {
        s_ServerRpcCalls++;
        if (args.size() > 0)
            s_LastRpcArg = args[0].AsNumber();
        return TScriptValue::Nil();
    };
    TEFuncId rpcId = TEReflectionRegistry::Get().RegisterFunctionDesc(rpcDesc);

    TScriptValue healArg = TScriptValue::Number(33.0);
    TE_CHECK(c2Mgr.SendServerRPC(id, rpcId, TESpan<const TScriptValue>(&healArg, 1)));
    serverMgr.OnFixedTick(0.016f);
    TE_CHECK_EQ(s_ServerRpcCalls, 0); // Rejected: client 2 is NOT owner

    TE_CHECK(c1Mgr.SendServerRPC(id, rpcId, TESpan<const TScriptValue>(&healArg, 1)));
    serverMgr.OnFixedTick(0.016f);
    TE_CHECK_EQ(s_ServerRpcCalls, 1); // Accepted: client 1 IS owner
    TE_CHECK_EQ(s_LastRpcArg, 33.0);

    TEReflectionRegistry::Get().UnregisterFunction("TestNet.ServerHeal");
    NetworkRegistry::Get().ClearClass(clsName);
}

TE_TEST_CASE(NetworkSystem, UdpTransport_LocalhostHandshakeAndFragmentation)
{
    UdpTransport server;
    UdpTransport client;

    auto sRes = server.StartServer(0, 4);
    TE_CHECK(sRes.IsOk());
    uint16_t port = server.GetBoundPort();
    TE_CHECK(port > 0);

    auto cRes = client.ConnectClient("127.0.0.1", port);
    TE_CHECK(cRes.IsOk());

    bool serverConnected = false;
    bool clientConnected = false;
    for (int i = 0; i < 40 && (!serverConnected || !clientConnected); ++i)
    {
        server.PollEvents(
            [&](const NetEvent &evt)
            {
                if (evt.Type == ENetEventType::Connected)
                    serverConnected = true;
            });
        client.PollEvents(
            [&](const NetEvent &evt)
            {
                if (evt.Type == ENetEventType::Connected)
                    clientConnected = true;
            });
        if (!serverConnected || !clientConnected)
            TESleepForMilliseconds(5);
    }
    TE_CHECK(serverConnected);
    TE_CHECK(clientConnected);

    // Send >3000 bytes (forces 3-fragment MTU split & reliable reassembly)
    TEArray<uint8_t> bigPayload;
    bigPayload.Resize(3000);
    for (size_t i = 0; i < bigPayload.Num(); ++i)
        bigPayload[i] = static_cast<uint8_t>((i * 37 + 13) & 0xFFu);

    TE_CHECK(client.SendPacket(0, ENetChannel::ReliableOrdered, bigPayload.Data(), bigPayload.Num()));

    bool gotBigPayload = false;
    for (int i = 0; i < 40 && !gotBigPayload; ++i)
    {
        server.PollEvents(
            [&](const NetEvent &evt)
            {
                if (evt.Type == ENetEventType::DataReceived && evt.Payload.Num() == bigPayload.Num())
                {
                    gotBigPayload = (TEMemory::Compare(evt.Payload.Data(), bigPayload.Data(), bigPayload.Num()) == 0);
                }
            });
        client.PollEvents([](const NetEvent &) {});
        if (!gotBigPayload)
            TESleepForMilliseconds(5);
    }
    TE_CHECK(gotBigPayload);

    client.Shutdown();
    server.Shutdown();
}

TE_TEST_CASE(NetworkSystem, Network_PropertyRepTypeMethodAndReliability)
{
    TEReplicatedProperty pEveryone("HP", "Int", 0, sizeof(int), 0, nullptr, nullptr, nullptr, TEProp_Replicated);
    TE_CHECK(pEveryone.ShouldReplicateToClient(true, true));
    TE_CHECK(pEveryone.ShouldReplicateToClient(false, false));
    TE_CHECK(pEveryone.IsReliable() && !pEveryone.IsUnreliable());

    TEReplicatedProperty pServerOnly("Secret", "Int", 0, sizeof(int), 1, nullptr, nullptr, nullptr,
                                     TEProp_Replicated | TEProp_ServerOnly);
    TE_CHECK(pServerOnly.IsServerOnly());
    TE_CHECK(!pServerOnly.ShouldReplicateToClient(true, true));
    TE_CHECK(!pServerOnly.ShouldReplicateToClient(false, false));

    TEReplicatedProperty pOwner("Inventory", "Int", 0, sizeof(int), 2, nullptr, nullptr, nullptr,
                                TEProp_Replicated | TEProp_OwnerOnly);
    TE_CHECK(pOwner.ShouldReplicateToClient(true, false));
    TE_CHECK(!pOwner.ShouldReplicateToClient(false, false));

    TEReplicatedProperty pSim("AimYaw", "Float", 0, sizeof(float), 3, nullptr, nullptr, nullptr,
                              TEProp_Replicated | TEProp_SkipOwner | TEProp_Unreliable);
    TE_CHECK(!pSim.ShouldReplicateToClient(true, false));
    TE_CHECK(pSim.ShouldReplicateToClient(false, false));
    TE_CHECK(pSim.IsUnreliable() && !pSim.IsReliable());
}

TE_TEST_CASE(NetworkSystem, Network_FunctionAuthorityGuards)
{
    int serverCalls = 0;
    int localCalls = 0;

    TEFunctionDesc serverOnlyFn;
    serverOnlyFn.Name = "GuardTest.ServerOnlyFn";
    serverOnlyFn.Net.SetAuthorityGuard(TEFunctionAuthorityGuard::ServerOnly);
    serverOnlyFn.SyncFlagsFromSpec();
    serverOnlyFn.Thunk = [&](void *, TESpan<const TScriptValue>) -> TScriptValue
    {
        ++serverCalls;
        return TScriptValue::Number(1.0);
    };

    TEFunctionDesc localOnlyFn;
    localOnlyFn.Name = "GuardTest.LocalOnlyFn";
    localOnlyFn.Net.SetAuthorityGuard(TEFunctionAuthorityGuard::LocalOnly);
    localOnlyFn.SyncFlagsFromSpec();
    localOnlyFn.Thunk = [&](void *, TESpan<const TScriptValue>) -> TScriptValue
    {
        ++localCalls;
        return TScriptValue::Number(2.0);
    };

    auto &reg = TEReflectionRegistry::Get();

    // Simulate client machine: ServerOnly blocked, LocalOnly allowed
    reg.SetNetAuthorityHook([](TEFunctionAuthorityGuard g, void *, const TEString &) -> bool
                            { return g != TEFunctionAuthorityGuard::ServerOnly; });
    TE_CHECK(serverOnlyFn.Call({}).IsNil());
    TE_CHECK_EQ(serverCalls, 0);
    TE_CHECK_EQ(localOnlyFn.Call({}).AsNumber(), 2.0);
    TE_CHECK_EQ(localCalls, 1);

    // Simulate dedicated server: ServerOnly allowed, LocalOnly blocked
    reg.SetNetAuthorityHook([](TEFunctionAuthorityGuard g, void *, const TEString &) -> bool
                            { return g != TEFunctionAuthorityGuard::LocalOnly; });
    TE_CHECK_EQ(serverOnlyFn.Call({}).AsNumber(), 1.0);
    TE_CHECK_EQ(serverCalls, 1);
    TE_CHECK(localOnlyFn.Call({}).IsNil());
    TE_CHECK_EQ(localCalls, 1);

    reg.SetNetAuthorityHook(nullptr);
}
