#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "BitStream.hpp"

struct TE_API TEFastArraySerializerItem
{
    int32_t ReplicationID = -1;
    int32_t ReplicationKey = -1;
    int32_t MostRecentArrayReplicationKey = -1;

    virtual ~TEFastArraySerializerItem() = default;

    virtual void PreReplicatedRemove(const void* inArraySerializer) {}
    virtual void PostReplicatedAdd(const void* inArraySerializer) {}
    virtual void PostReplicatedChange(const void* inArraySerializer) {}
};

template <typename TItem, typename TSerializer>
class TEFastArraySerializer
{
public:
    TEArray<TItem> Items;
    int32_t ArrayReplicationKey = 0;
    int32_t IDCounter = 0;

    void MarkItemDirty(TItem& item)
    {
        item.ReplicationKey++;
        ArrayReplicationKey++;
        item.MostRecentArrayReplicationKey = ArrayReplicationKey;
    }

    void MarkArrayDirty()
    {
        ArrayReplicationKey++;
    }

    TItem& AddDefaulted()
    {
        TItem newItem{};
        newItem.ReplicationID = ++IDCounter;
        newItem.ReplicationKey = 1;
        ArrayReplicationKey++;
        newItem.MostRecentArrayReplicationKey = ArrayReplicationKey;
        Items.Add(newItem);
        return Items[Items.Size() - 1];
    }

    void RemoveAt(size_t index)
    {
        if (index < Items.Size())
        {
            m_PendingRemovals.Add(Items[index].ReplicationID);
            Items.RemoveAt(index);
            ArrayReplicationKey++;
        }
    }

    void NetDeltaSerialize(BitStreamWriter& writer, int32_t lastAckedKey)
    {
        writer.WriteValue<int32_t>(ArrayReplicationKey);

        writer.WriteValue<uint16_t>(static_cast<uint16_t>(m_PendingRemovals.Size()));
        for (size_t i = 0; i < m_PendingRemovals.Size(); ++i)
        {
            writer.WriteValue<int32_t>(m_PendingRemovals[i]);
        }

        TEArray<size_t> changedIndices;
        for (size_t i = 0; i < Items.Size(); ++i)
        {
            if (Items[i].MostRecentArrayReplicationKey > lastAckedKey)
            {
                changedIndices.Add(i);
            }
        }

        writer.WriteValue<uint16_t>(static_cast<uint16_t>(changedIndices.Size()));
        for (size_t i = 0; i < changedIndices.Size(); ++i)
        {
            size_t idx = changedIndices[i];
            const auto& item = Items[idx];
            writer.WriteBit(item.ReplicationKey == 1);
            writer.WriteValue<int32_t>(item.ReplicationID);
            writer.WriteValue<int32_t>(item.ReplicationKey);
            static_cast<const TSerializer*>(this)->SerializeItem(writer, item);
        }
    }

    void NetDeltaDeserialize(BitStreamReader& reader)
    {
        ArrayReplicationKey = reader.ReadValue<int32_t>();

        uint16_t numRemovals = reader.ReadValue<uint16_t>();
        for (uint16_t i = 0; i < numRemovals; ++i)
        {
            int32_t removeId = reader.ReadValue<int32_t>();
            for (size_t j = 0; j < Items.Size(); ++j)
            {
                if (Items[j].ReplicationID == removeId)
                {
                    Items[j].PreReplicatedRemove(this);
                    Items.RemoveAt(j);
                    break;
                }
            }
        }

        uint16_t numChanges = reader.ReadValue<uint16_t>();
        for (uint16_t i = 0; i < numChanges; ++i)
        {
            bool isNew = reader.ReadBit();
            int32_t repId = reader.ReadValue<int32_t>();
            int32_t repKey = reader.ReadValue<int32_t>();

            TItem* targetItem = nullptr;
            for (size_t j = 0; j < Items.Size(); ++j)
            {
                if (Items[j].ReplicationID == repId)
                {
                    targetItem = &Items[j];
                    break;
                }
            }

            if (!targetItem)
            {
                TItem newItem{};
                newItem.ReplicationID = repId;
                newItem.ReplicationKey = repKey;
                Items.Add(newItem);
                targetItem = &Items[Items.Size() - 1];
                static_cast<TSerializer*>(this)->DeserializeItem(reader, *targetItem);
                targetItem->PostReplicatedAdd(this);
            }
            else
            {
                targetItem->ReplicationKey = repKey;
                static_cast<TSerializer*>(this)->DeserializeItem(reader, *targetItem);
                targetItem->PostReplicatedChange(this);
            }
        }
    }

    void PostReplicationCleanup()
    {
        m_PendingRemovals.Clear();
    }

private:
    TEArray<int32_t> m_PendingRemovals;
};
