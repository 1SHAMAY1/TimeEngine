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
#include "NetworkManager.hpp"
#include "Time/Instrumentor.hpp"

// FastArray test structures
struct TestInventoryItem : public TEFastArraySerializerItem
{
    int32_t ItemID = 0;
    int32_t Quantity = 1;
};

struct TestInventoryList : public TEFastArraySerializer<TestInventoryItem, TestInventoryList>
{
    void SerializeItem(BitStreamWriter& writer, const TestInventoryItem& item) const
    {
        writer.WriteValue<int32_t>(item.ItemID);
        writer.WriteValue<int32_t>(item.Quantity);
    }

    void DeserializeItem(BitStreamReader& reader, TestInventoryItem& item)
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

    auto& item1 = serverList.AddDefaulted();
    item1.ItemID = 101;
    item1.Quantity = 5;

    auto& item2 = serverList.AddDefaulted();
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
    serverTransport->PollEvents([&received, magicPayload](const NetEvent& evt)
    {
        if (evt.Type == ENetEventType::DataReceived && evt.Payload.Size() == sizeof(uint32_t))
        {
            uint32_t val = *reinterpret_cast<const uint32_t*>(evt.Payload.Data());
            if (val == magicPayload)
            {
                received = true;
            }
        }
    });

    TE_CHECK(received);
}
