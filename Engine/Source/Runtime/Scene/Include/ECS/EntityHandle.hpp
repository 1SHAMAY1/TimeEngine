#pragma once

#include "PreRequisites.h"

// Generational EntityID: low 32 bits = 1-based slot index, high 32 bits = generation counter.
// Generation starts at 0 for initial allocation so freshly created entities yield IDs 1, 2, 3...
// and serialized scene IDs load directly without remapping; destroyed slots increment generation
// before reuse so stale handles are deterministically rejected.
using EntityID = uint64;
inline constexpr EntityID NullEntity = 0;

inline constexpr uint32 GetEntitySlotIndex(EntityID id) { return static_cast<uint32>(id & 0xFFFFFFFFULL); }
inline constexpr uint32 GetEntityGeneration(EntityID id) { return static_cast<uint32>((id >> 32) & 0xFFFFFFFFULL); }
inline constexpr EntityID MakeEntityID(uint32 slotIndex, uint32 generation)
{
    return (static_cast<uint64>(generation) << 32) | static_cast<uint64>(slotIndex);
}

struct EntitySlot
{
    uint32 Generation = 0;
    uint32 ArchetypeIndex = 0xFFFFFFFFu;
    uint32 ChunkIndex = 0xFFFFFFFFu;
    uint32 Row = 0xFFFFFFFFu;
    uint8 Alive = 0;
};

class EntitySlotTable
{
public:
    static constexpr uint32 PageSize = 4096;

    EntitySlotTable() = default;

    EntityID Allocate(uint32 archetypeIndex, uint32 chunkIndex, uint32 row)
    {
        uint32 slotIdx = 0;
        if (!m_FreeSlots.IsEmpty())
        {
            slotIdx = m_FreeSlots[m_FreeSlots.Num() - 1];
            m_FreeSlots.PopBack();
        }
        else
        {
            slotIdx = m_NextSlot++;
        }

        EntitySlot &slot = EnsureSlot(slotIdx);
        slot.ArchetypeIndex = archetypeIndex;
        slot.ChunkIndex = chunkIndex;
        slot.Row = row;
        slot.Alive = 1;
        ++m_AliveCount;

        return MakeEntityID(slotIdx, slot.Generation);
    }

    EntityID AllocateWithID(EntityID requestedID, uint32 archetypeIndex, uint32 chunkIndex, uint32 row)
    {
        const uint32 slotIdx = GetEntitySlotIndex(requestedID);
        if (slotIdx == 0 || IsValid(requestedID))
        {
            return Allocate(archetypeIndex, chunkIndex, row);
        }

        // Remove from free list if present
        for (size_t i = 0; i < m_FreeSlots.Num(); ++i)
        {
            if (m_FreeSlots[i] == slotIdx)
            {
                m_FreeSlots[i] = m_FreeSlots[m_FreeSlots.Num() - 1];
                m_FreeSlots.PopBack();
                break;
            }
        }

        if (slotIdx >= m_NextSlot)
        {
            // Push skipped slots onto free list? Keep deterministic: only advance m_NextSlot
            m_NextSlot = slotIdx + 1;
        }

        EntitySlot &slot = EnsureSlot(slotIdx);
        if (slot.Alive)
        {
            return Allocate(archetypeIndex, chunkIndex, row);
        }

        slot.Generation = GetEntityGeneration(requestedID);
        slot.ArchetypeIndex = archetypeIndex;
        slot.ChunkIndex = chunkIndex;
        slot.Row = row;
        slot.Alive = 1;
        ++m_AliveCount;

        return MakeEntityID(slotIdx, slot.Generation);
    }

    bool Free(EntityID id)
    {
        EntitySlot *slot = GetSlot(id);
        if (!slot)
            return false;

        slot->Alive = 0;
        slot->ArchetypeIndex = 0xFFFFFFFFu;
        slot->ChunkIndex = 0xFFFFFFFFu;
        slot->Row = 0xFFFFFFFFu;
        slot->Generation += 1;

        m_FreeSlots.Add(GetEntitySlotIndex(id));
        if (m_AliveCount > 0)
            --m_AliveCount;
        return true;
    }

    [[nodiscard]] bool IsValid(EntityID id) const { return GetSlot(id) != nullptr; }

    [[nodiscard]] EntitySlot *GetSlot(EntityID id)
    {
        if (id == NullEntity)
            return nullptr;
        const uint32 slotIdx = GetEntitySlotIndex(id);
        const uint32 pageIdx = slotIdx / PageSize;
        if (pageIdx >= m_Pages.Num() || !m_Pages[pageIdx])
            return nullptr;
        EntitySlot &slot = (*m_Pages[pageIdx])[slotIdx % PageSize];
        if (!slot.Alive || slot.Generation != GetEntityGeneration(id))
            return nullptr;
        return &slot;
    }

    [[nodiscard]] const EntitySlot *GetSlot(EntityID id) const
    {
        if (id == NullEntity)
            return nullptr;
        const uint32 slotIdx = GetEntitySlotIndex(id);
        const uint32 pageIdx = slotIdx / PageSize;
        if (pageIdx >= m_Pages.Num() || !m_Pages[pageIdx])
            return nullptr;
        const EntitySlot &slot = (*m_Pages[pageIdx])[slotIdx % PageSize];
        if (!slot.Alive || slot.Generation != GetEntityGeneration(id))
            return nullptr;
        return &slot;
    }

    void UpdateLocation(EntityID id, uint32 archetypeIndex, uint32 chunkIndex, uint32 row)
    {
        if (EntitySlot *slot = GetSlot(id))
        {
            slot->ArchetypeIndex = archetypeIndex;
            slot->ChunkIndex = chunkIndex;
            slot->Row = row;
        }
    }

    [[nodiscard]] size_t GetAliveCount() const { return m_AliveCount; }

    template <typename Func> void ForEachAlive(Func &&func) const
    {
        for (uint32 pageIdx = 0; pageIdx < static_cast<uint32>(m_Pages.Num()); ++pageIdx)
        {
            const auto &page = m_Pages[pageIdx];
            if (!page)
                continue;
            const uint32 baseSlot = pageIdx * PageSize;
            const uint32 startLocal = (pageIdx == 0) ? 1u : 0u;
            for (uint32 local = startLocal; local < PageSize; ++local)
            {
                const EntitySlot &slot = (*page)[local];
                if (slot.Alive)
                {
                    func(MakeEntityID(baseSlot + local, slot.Generation));
                }
            }
        }
    }

    void Clear()
    {
        m_Pages.Clear();
        m_FreeSlots.Clear();
        m_NextSlot = 1;
        m_AliveCount = 0;
    }

private:
    EntitySlot &EnsureSlot(uint32 slotIdx)
    {
        const uint32 pageIdx = slotIdx / PageSize;
        while (m_Pages.Num() <= pageIdx)
        {
            m_Pages.Add(nullptr);
        }
        if (!m_Pages[pageIdx])
        {
            m_Pages[pageIdx] = CreateScope<TEFixedArray<EntitySlot, PageSize>>();
        }
        return (*m_Pages[pageIdx])[slotIdx % PageSize];
    }

    TEArray<TEScope<TEFixedArray<EntitySlot, PageSize>>> m_Pages;
    TEArray<uint32> m_FreeSlots;
    uint32 m_NextSlot = 1;
    size_t m_AliveCount = 0;
};
