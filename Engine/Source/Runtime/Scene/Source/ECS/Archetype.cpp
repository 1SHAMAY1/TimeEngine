#include "PreRequisites.h"
#include "ECS/Archetype.hpp"
#include "Time/Instrumentor.hpp"

static size_t AlignUp(size_t value, size_t alignment)
{
    if (alignment <= 1)
        return value;
    return (value + (alignment - 1)) & ~(alignment - 1);
}

Archetype::Archetype(const ComponentMask &mask, const TEArray<ComponentTypeInfo> &types)
    : m_Mask(mask), m_TypeInfos(types)
{
    // Sort m_TypeInfos canonically by ComponentID for deterministic layout
    for (size_t i = 1; i < m_TypeInfos.Num(); ++i)
    {
        ComponentTypeInfo key = m_TypeInfos[i];
        size_t j = i;
        while (j > 0 && m_TypeInfos[j - 1].ID > key.ID)
        {
            m_TypeInfos[j] = m_TypeInfos[j - 1];
            --j;
        }
        m_TypeInfos[j] = key;
    }

    m_FastColumnMap.Fill(static_cast<size_t>(-1));
    for (size_t i = 0; i < m_TypeInfos.Num(); ++i)
    {
        const ComponentID id = m_TypeInfos[i].ID;
        if (id < MaxComponentTypes)
            m_FastColumnMap[id] = i;
        else
            m_OverflowColumnMap[id] = i;
    }

    ComputeChunkLayout();
}

Archetype::~Archetype() { DestroyAllChunks(); }

Archetype::Archetype(Archetype &&other) noexcept
    : m_Mask(TEMove(other.m_Mask)), m_TypeInfos(TEMove(other.m_TypeInfos)),
      m_ColumnOffsets(TEMove(other.m_ColumnOffsets)), m_Chunks(TEMove(other.m_Chunks)),
      m_TotalEntities(other.m_TotalEntities), m_ChunkByteSize(other.m_ChunkByteSize),
      m_ChunkCapacity(other.m_ChunkCapacity), m_FastColumnMap(other.m_FastColumnMap),
      m_OverflowColumnMap(TEMove(other.m_OverflowColumnMap)), m_AddEdges(TEMove(other.m_AddEdges)),
      m_RemoveEdges(TEMove(other.m_RemoveEdges))
{
    other.m_TotalEntities = 0;
}

Archetype &Archetype::operator=(Archetype &&other) noexcept
{
    if (this != &other)
    {
        DestroyAllChunks();
        m_Mask = TEMove(other.m_Mask);
        m_TypeInfos = TEMove(other.m_TypeInfos);
        m_ColumnOffsets = TEMove(other.m_ColumnOffsets);
        m_Chunks = TEMove(other.m_Chunks);
        m_TotalEntities = other.m_TotalEntities;
        m_ChunkByteSize = other.m_ChunkByteSize;
        m_ChunkCapacity = other.m_ChunkCapacity;
        m_FastColumnMap = other.m_FastColumnMap;
        m_OverflowColumnMap = TEMove(other.m_OverflowColumnMap);
        m_AddEdges = TEMove(other.m_AddEdges);
        m_RemoveEdges = TEMove(other.m_RemoveEdges);
        other.m_TotalEntities = 0;
    }
    return *this;
}

void Archetype::ComputeChunkLayout()
{
    size_t perEntityBytes = sizeof(EntityID);
    size_t alignmentPaddingWorstCase = 0;
    for (size_t i = 0; i < m_TypeInfos.Num(); ++i)
    {
        perEntityBytes += m_TypeInfos[i].Size;
        size_t align = m_TypeInfos[i].Alignment > 0 ? m_TypeInfos[i].Alignment : 1;
        alignmentPaddingWorstCase += align;
    }

    uint32 cap = 1;
    if (perEntityBytes > 0 && ArchetypeChunkBytes > alignmentPaddingWorstCase)
    {
        size_t est = (ArchetypeChunkBytes - alignmentPaddingWorstCase) / perEntityBytes;
        cap = est > 0 ? static_cast<uint32>(est) : 1u;
    }

    // Refine exact offsets and ensure layout fits within m_ChunkByteSize
    auto calcTotalForCap = [&](uint32 candidateCap, TEArray<size_t> &outOffsets) -> size_t
    {
        outOffsets.Clear();
        outOffsets.Reserve(m_TypeInfos.Num());
        size_t offset = sizeof(EntityID) * candidateCap;
        for (size_t i = 0; i < m_TypeInfos.Num(); ++i)
        {
            size_t align = m_TypeInfos[i].Alignment > 0 ? m_TypeInfos[i].Alignment : 1;
            offset = AlignUp(offset, align);
            outOffsets.Add(offset);
            offset += m_TypeInfos[i].Size * candidateCap;
        }
        return offset;
    };

    size_t totalBytes = calcTotalForCap(cap, m_ColumnOffsets);
    while (cap > 1 && totalBytes > ArchetypeChunkBytes)
    {
        --cap;
        totalBytes = calcTotalForCap(cap, m_ColumnOffsets);
    }

    m_ChunkCapacity = cap;
    m_ChunkByteSize = totalBytes > ArchetypeChunkBytes ? totalBytes : ArchetypeChunkBytes;
}

void Archetype::DestroyAllChunks()
{
    for (size_t c = 0; c < m_Chunks.Num(); ++c)
    {
        ArchetypeChunk *chunk = m_Chunks[c].Get();
        if (!chunk || chunk->Count == 0)
            continue;

        for (size_t col = 0; col < m_TypeInfos.Num(); ++col)
        {
            const ComponentTypeInfo &info = m_TypeInfos[col];
            if (!HasComponentFlag(info.Flags, EComponentFlags::TriviallyCopyable))
            {
                uint8 *base = chunk->GetColumnBase(m_ColumnOffsets[col]);
                for (uint32 r = 0; r < chunk->Count; ++r)
                {
                    info.Destruct(base + (static_cast<size_t>(r) * info.Size));
                }
            }
        }
        chunk->Count = 0;
    }
    const size_t freedChunks = m_Chunks.Num();
    m_Chunks.Clear();
    m_TotalEntities = 0;
    if (freedChunks > 0 && m_ChunkByteSize > 0)
    {
        TE_PROFILE_MEMORY("ECS::ArchetypeChunks", -TECast<int64>(freedChunks * m_ChunkByteSize));
    }
}

ChunkLocation Archetype::AddEntityUninitialized(EntityID id)
{
    if (m_Chunks.IsEmpty() || m_Chunks[m_Chunks.Num() - 1]->IsFull())
    {
        m_Chunks.Add(CreateScope<ArchetypeChunk>(m_ChunkByteSize, m_ChunkCapacity));
        TE_PROFILE_MEMORY("ECS::ArchetypeChunks", TECast<int64>(m_ChunkByteSize));
    }

    const uint32 chunkIdx = static_cast<uint32>(m_Chunks.Num() - 1);
    ArchetypeChunk &chunk = *m_Chunks[chunkIdx];
    const uint32 row = chunk.Count;
    chunk.GetEntityArray()[row] = id;
    chunk.Count += 1;
    m_TotalEntities += 1;
    return {chunkIdx, row};
}

ChunkLocation Archetype::AddEntity(EntityID id, ComponentID skipConstructID)
{
    if (m_Chunks.IsEmpty() || m_Chunks[m_Chunks.Num() - 1]->IsFull())
    {
        m_Chunks.Add(CreateScope<ArchetypeChunk>(m_ChunkByteSize, m_ChunkCapacity));
        TE_PROFILE_MEMORY("ECS::ArchetypeChunks", TECast<int64>(m_ChunkByteSize));
    }

    const uint32 chunkIdx = static_cast<uint32>(m_Chunks.Num() - 1);
    ArchetypeChunk &chunk = *m_Chunks[chunkIdx];
    const uint32 row = chunk.Count;

    chunk.GetEntityArray()[row] = id;

    for (size_t col = 0; col < m_TypeInfos.Num(); ++col)
    {
        const ComponentTypeInfo &info = m_TypeInfos[col];
        if (info.ID == skipConstructID)
            continue;

        void *dest = chunk.GetColumnBase(m_ColumnOffsets[col]) + (static_cast<size_t>(row) * info.Size);
        info.Construct(dest);
    }

    chunk.Count += 1;
    m_TotalEntities += 1;
    return {chunkIdx, row};
}

EntityID Archetype::RemoveEntitySwapLast(uint32 chunkIdx, uint32 row)
{
    if (chunkIdx >= m_Chunks.Num())
        return NullEntity;

    ArchetypeChunk &targetChunk = *m_Chunks[chunkIdx];
    if (row >= targetChunk.Count)
        return NullEntity;

    const uint32 lastChunkIdx = static_cast<uint32>(m_Chunks.Num() - 1);
    ArchetypeChunk &lastChunk = *m_Chunks[lastChunkIdx];
    const uint32 lastRow = lastChunk.Count - 1;

    EntityID movedEntity = NullEntity;
    const bool isLast = (chunkIdx == lastChunkIdx && row == lastRow);

    if (!isLast)
    {
        movedEntity = lastChunk.GetEntityArray()[lastRow];
        targetChunk.GetEntityArray()[row] = movedEntity;

        for (size_t col = 0; col < m_TypeInfos.Num(); ++col)
        {
            const ComponentTypeInfo &info = m_TypeInfos[col];
            void *dst = targetChunk.GetColumnBase(m_ColumnOffsets[col]) + (static_cast<size_t>(row) * info.Size);
            void *src = lastChunk.GetColumnBase(m_ColumnOffsets[col]) + (static_cast<size_t>(lastRow) * info.Size);

            if (HasComponentFlag(info.Flags, EComponentFlags::TriviallyRelocatable))
            {
                if (info.Size > 0)
                    TEMemory::Copy(dst, src, info.Size);
            }
            else
            {
                info.Destruct(dst);
                info.MoveConstruct(dst, src);
                info.Destruct(src);
            }
        }
    }
    else
    {
        for (size_t col = 0; col < m_TypeInfos.Num(); ++col)
        {
            const ComponentTypeInfo &info = m_TypeInfos[col];
            if (!HasComponentFlag(info.Flags, EComponentFlags::TriviallyCopyable))
            {
                void *dst = targetChunk.GetColumnBase(m_ColumnOffsets[col]) + (static_cast<size_t>(row) * info.Size);
                info.Destruct(dst);
            }
        }
    }

    lastChunk.Count -= 1;
    if (m_TotalEntities > 0)
        m_TotalEntities -= 1;

    // Pop trailing empty chunks to keep chunk list dense
    while (!m_Chunks.IsEmpty() && m_Chunks[m_Chunks.Num() - 1]->Count == 0)
    {
        m_Chunks.PopBack();
        TE_PROFILE_MEMORY("ECS::ArchetypeChunks", -TECast<int64>(m_ChunkByteSize));
    }

    return movedEntity;
}

size_t Archetype::GetColumnIndex(ComponentID id) const
{
    if (id < MaxComponentTypes)
        return m_FastColumnMap[id];
    if (const size_t *found = m_OverflowColumnMap.Find(id))
        return *found;
    return static_cast<size_t>(-1);
}

void *Archetype::GetComponentRaw(ComponentID id, uint32 chunkIdx, uint32 row)
{
    size_t colIdx = GetColumnIndex(id);
    if (colIdx == static_cast<size_t>(-1) || chunkIdx >= m_Chunks.Num())
        return nullptr;
    return m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]) +
           (static_cast<size_t>(row) * m_TypeInfos[colIdx].Size);
}

const void *Archetype::GetComponentRaw(ComponentID id, uint32 chunkIdx, uint32 row) const
{
    size_t colIdx = GetColumnIndex(id);
    if (colIdx == static_cast<size_t>(-1) || chunkIdx >= m_Chunks.Num())
        return nullptr;
    return m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]) +
           (static_cast<size_t>(row) * m_TypeInfos[colIdx].Size);
}

void *Archetype::GetChunkColumnDataRaw(size_t chunkIdx, size_t colIdx)
{
    if (chunkIdx >= m_Chunks.Num() || colIdx >= m_ColumnOffsets.Num())
        return nullptr;
    return m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]);
}

const void *Archetype::GetChunkColumnDataRaw(size_t chunkIdx, size_t colIdx) const
{
    if (chunkIdx >= m_Chunks.Num() || colIdx >= m_ColumnOffsets.Num())
        return nullptr;
    return m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]);
}

bool Archetype::CopyColumnSnapshot(size_t chunkIdx, size_t colIdx, void *dstBytes, size_t dstCapacityBytes) const
{
    if (!dstBytes || chunkIdx >= m_Chunks.Num() || colIdx >= m_TypeInfos.Num())
        return false;
    const ComponentTypeInfo &info = m_TypeInfos[colIdx];
    if (!HasComponentFlag(info.Flags, EComponentFlags::TriviallyCopyable))
        return false;
    const ArchetypeChunk &chunk = *m_Chunks[chunkIdx];
    const size_t byteCount = static_cast<size_t>(chunk.Count) * info.Size;
    if (byteCount > dstCapacityBytes)
        return false;
    if (byteCount > 0)
        TEMemory::Copy(dstBytes, chunk.GetColumnBase(m_ColumnOffsets[colIdx]), byteCount);
    return true;
}

bool Archetype::RestoreColumnSnapshot(size_t chunkIdx, size_t colIdx, const void *srcBytes, size_t srcBytesCount)
{
    if (!srcBytes || chunkIdx >= m_Chunks.Num() || colIdx >= m_TypeInfos.Num())
        return false;
    const ComponentTypeInfo &info = m_TypeInfos[colIdx];
    if (!HasComponentFlag(info.Flags, EComponentFlags::TriviallyCopyable))
        return false;
    ArchetypeChunk &chunk = *m_Chunks[chunkIdx];
    const size_t expectedBytes = static_cast<size_t>(chunk.Count) * info.Size;
    if (srcBytesCount != expectedBytes)
        return false;
    if (expectedBytes > 0)
        TEMemory::Copy(chunk.GetColumnBase(m_ColumnOffsets[colIdx]), srcBytes, expectedBytes);
    return true;
}

size_t Archetype::FindAddEdge(ComponentID id) const
{
    if (const size_t *found = m_AddEdges.Find(id))
        return *found;
    return static_cast<size_t>(-1);
}

size_t Archetype::FindRemoveEdge(ComponentID id) const
{
    if (const size_t *found = m_RemoveEdges.Find(id))
        return *found;
    return static_cast<size_t>(-1);
}

void Archetype::SetAddEdge(ComponentID id, size_t targetArchIdx) { m_AddEdges[id] = targetArchIdx; }

void Archetype::SetRemoveEdge(ComponentID id, size_t targetArchIdx) { m_RemoveEdges[id] = targetArchIdx; }
