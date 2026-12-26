#pragma once

#include "PreRequisites.h"
#include "ECS/ComponentTypeID.hpp"
#include "ECS/ComponentMask.hpp"
#include "ECS/EntityHandle.hpp"

inline constexpr size_t ArchetypeChunkBytes = 16384;
inline constexpr size_t ArchetypeChunkAlignment = 64;

struct ChunkLocation
{
    uint32 ChunkIndex = 0xFFFFFFFFu;
    uint32 Row = 0xFFFFFFFFu;
};

struct ComponentTypeInfo
{
    ComponentID ID = NullComponentID;
    size_t Size = 0;
    size_t Alignment = alignof(max_align_t);
    EComponentFlags Flags = EComponentFlags::None;
    const void *UserData = nullptr;
    void (*ConstructFn)(void *dest) = nullptr;
    void (*CopyConstructFn)(void *dest, const void *src) = nullptr;
    void (*MoveConstructFn)(void *dest, void *src) = nullptr;
    void (*DestructFn)(void *dest) = nullptr;
    void (*ConstructExFn)(void *dest, const void *userData) = nullptr;
    void (*CopyConstructExFn)(void *dest, const void *src, const void *userData) = nullptr;
    void (*MoveConstructExFn)(void *dest, void *src, const void *userData) = nullptr;
    void (*DestructExFn)(void *dest, const void *userData) = nullptr;

    void Construct(void *dest) const
    {
        if (ConstructExFn)
            ConstructExFn(dest, UserData);
        else if (ConstructFn)
            ConstructFn(dest);
        else if (Size > 0)
            TEMemory::Set(dest, 0, Size);
    }

    void CopyConstruct(void *dest, const void *src) const
    {
        if (HasComponentFlag(Flags, EComponentFlags::TriviallyCopyable))
        {
            if (Size > 0)
                TEMemory::Copy(dest, src, Size);
        }
        else if (CopyConstructExFn)
            CopyConstructExFn(dest, src, UserData);
        else if (CopyConstructFn)
            CopyConstructFn(dest, src);
        else if (Size > 0)
            TEMemory::Copy(dest, src, Size);
    }

    void MoveConstruct(void *dest, void *src) const
    {
        if (HasComponentFlag(Flags, EComponentFlags::TriviallyRelocatable))
        {
            if (Size > 0)
                TEMemory::Copy(dest, src, Size);
        }
        else if (MoveConstructExFn)
            MoveConstructExFn(dest, src, UserData);
        else if (MoveConstructFn)
            MoveConstructFn(dest, src);
        else if (Size > 0)
            TEMemory::Copy(dest, src, Size);
    }

    void Destruct(void *dest) const
    {
        if (HasComponentFlag(Flags, EComponentFlags::TriviallyCopyable))
            return;
        if (DestructExFn)
            DestructExFn(dest, UserData);
        else if (DestructFn)
            DestructFn(dest);
    }

    template <typename T> static ComponentTypeInfo Create(EComponentFlags extraFlags = EComponentFlags::None)
    {
        using CleanT = TERemoveRef_t<TERemoveConst_t<T>>;
        ComponentTypeInfo info;
        info.ID = ComponentTypeID::Get<CleanT>();
        info.Size = sizeof(CleanT);
        info.Alignment = alignof(CleanT);
        info.Flags = extraFlags;

        if constexpr (TEIsTriviallyCopyable_v<CleanT>)
        {
            info.Flags |= EComponentFlags::TriviallyCopyable | EComponentFlags::TriviallyRelocatable;
        }

        info.ConstructFn = [](void *dest) { new (dest) CleanT(); };

        info.CopyConstructFn = [](void *dest, const void *src)
        { new (dest) CleanT(*reinterpret_cast<const CleanT *>(src)); };

        info.MoveConstructFn = [](void *dest, void *src)
        { new (dest) CleanT(TEMove(*reinterpret_cast<CleanT *>(src))); };

        info.DestructFn = [](void *dest) { reinterpret_cast<CleanT *>(dest)->~CleanT(); };

        return info;
    }
};

struct ArchetypeChunk
{
    TEArray<uint8> RawStorage;
    uint8 *AlignedBase = nullptr;
    uint32 Count = 0;
    uint32 Capacity = 0;

    ArchetypeChunk() = default;
    explicit ArchetypeChunk(size_t byteSize, uint32 capacity) : Capacity(capacity)
    {
        RawStorage.SetNumUninitialized(byteSize + ArchetypeChunkAlignment);
        uintptr_t addr = reinterpret_cast<uintptr_t>(RawStorage.GetData());
        uintptr_t aligned = (addr + (ArchetypeChunkAlignment - 1)) & ~(ArchetypeChunkAlignment - 1);
        AlignedBase = reinterpret_cast<uint8 *>(aligned);
    }

    ArchetypeChunk(const ArchetypeChunk &) = delete;
    ArchetypeChunk &operator=(const ArchetypeChunk &) = delete;
    ArchetypeChunk(ArchetypeChunk &&) noexcept = default;
    ArchetypeChunk &operator=(ArchetypeChunk &&) noexcept = default;

    [[nodiscard]] EntityID *GetEntityArray() { return reinterpret_cast<EntityID *>(AlignedBase); }
    [[nodiscard]] const EntityID *GetEntityArray() const { return reinterpret_cast<const EntityID *>(AlignedBase); }
    [[nodiscard]] uint8 *GetColumnBase(size_t offset) { return AlignedBase + offset; }
    [[nodiscard]] const uint8 *GetColumnBase(size_t offset) const { return AlignedBase + offset; }
    [[nodiscard]] bool IsFull() const { return Count >= Capacity; }
};

class TE_API Archetype
{
public:
    Archetype() = default;
    explicit Archetype(const ComponentMask &mask, const TEArray<ComponentTypeInfo> &types);
    ~Archetype();

    Archetype(const Archetype &) = delete;
    Archetype &operator=(const Archetype &) = delete;
    Archetype(Archetype &&other) noexcept;
    Archetype &operator=(Archetype &&other) noexcept;

    [[nodiscard]] const ComponentMask &GetMask() const { return m_Mask; }
    [[nodiscard]] bool HasComponent(ComponentID id) const { return m_Mask.Test(id); }
    [[nodiscard]] size_t EntityCount() const { return m_TotalEntities; }
    [[nodiscard]] size_t GetChunkCount() const { return m_Chunks.Num(); }
    [[nodiscard]] uint32 GetChunkCapacity() const { return m_ChunkCapacity; }

    [[nodiscard]] ArchetypeChunk &GetChunk(size_t chunkIdx) { return *m_Chunks[chunkIdx]; }
    [[nodiscard]] const ArchetypeChunk &GetChunk(size_t chunkIdx) const { return *m_Chunks[chunkIdx]; }

    // Adds entity and default-constructs all columns except skipConstructID.
    ChunkLocation AddEntity(EntityID id, ComponentID skipConstructID = NullComponentID);

    // Reserves a slot in the archetype without constructing any component columns (caller initializes every column).
    ChunkLocation AddEntityUninitialized(EntityID id);

    // Removes (chunkIdx, row) by swapping with the very last entity in the archetype's last chunk.
    // Returns the EntityID that was moved into (chunkIdx, row), or NullEntity if it was already the last slot.
    EntityID RemoveEntitySwapLast(uint32 chunkIdx, uint32 row);

    [[nodiscard]] size_t GetColumnIndex(ComponentID id) const;

    template <typename T> [[nodiscard]] T *GetComponent(uint32 chunkIdx, uint32 row)
    {
        size_t colIdx = GetColumnIndex(ComponentTypeID::Get<T>());
        if (colIdx == static_cast<size_t>(-1) || chunkIdx >= m_Chunks.Num())
            return nullptr;
        uint8 *base = m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]);
        return reinterpret_cast<T *>(base + (static_cast<size_t>(row) * m_TypeInfos[colIdx].Size));
    }

    template <typename T> [[nodiscard]] const T *GetComponent(uint32 chunkIdx, uint32 row) const
    {
        size_t colIdx = GetColumnIndex(ComponentTypeID::Get<T>());
        if (colIdx == static_cast<size_t>(-1) || chunkIdx >= m_Chunks.Num())
            return nullptr;
        const uint8 *base = m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]);
        return reinterpret_cast<const T *>(base + (static_cast<size_t>(row) * m_TypeInfos[colIdx].Size));
    }

    [[nodiscard]] void *GetComponentRaw(ComponentID id, uint32 chunkIdx, uint32 row);
    [[nodiscard]] const void *GetComponentRaw(ComponentID id, uint32 chunkIdx, uint32 row) const;

    template <typename T> [[nodiscard]] T *GetChunkColumnData(size_t chunkIdx)
    {
        size_t colIdx = GetColumnIndex(ComponentTypeID::Get<T>());
        if (colIdx == static_cast<size_t>(-1) || chunkIdx >= m_Chunks.Num())
            return nullptr;
        return reinterpret_cast<T *>(m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]));
    }

    template <typename T> [[nodiscard]] const T *GetChunkColumnData(size_t chunkIdx) const
    {
        size_t colIdx = GetColumnIndex(ComponentTypeID::Get<T>());
        if (colIdx == static_cast<size_t>(-1) || chunkIdx >= m_Chunks.Num())
            return nullptr;
        return reinterpret_cast<const T *>(m_Chunks[chunkIdx]->GetColumnBase(m_ColumnOffsets[colIdx]));
    }

    [[nodiscard]] void *GetChunkColumnDataRaw(size_t chunkIdx, size_t colIdx);
    [[nodiscard]] const void *GetChunkColumnDataRaw(size_t chunkIdx, size_t colIdx) const;

    // Fast snapshot copy/restore for TriviallyCopyable columns (continuous rewind snapshot rings)
    bool CopyColumnSnapshot(size_t chunkIdx, size_t colIdx, void *dstBytes, size_t dstCapacityBytes) const;
    bool RestoreColumnSnapshot(size_t chunkIdx, size_t colIdx, const void *srcBytes, size_t srcBytesCount);

    [[nodiscard]] const TEArray<ComponentTypeInfo> &GetTypeInfos() const { return m_TypeInfos; }

    // Transition edge graph (O(1) Add/Remove archetype lookup)
    [[nodiscard]] size_t FindAddEdge(ComponentID id) const;
    [[nodiscard]] size_t FindRemoveEdge(ComponentID id) const;
    void SetAddEdge(ComponentID id, size_t targetArchIdx);
    void SetRemoveEdge(ComponentID id, size_t targetArchIdx);

private:
    void ComputeChunkLayout();
    void DestroyAllChunks();

    ComponentMask m_Mask;
    TEArray<ComponentTypeInfo> m_TypeInfos;
    TEArray<size_t> m_ColumnOffsets;
    TEArray<TEScope<ArchetypeChunk>> m_Chunks;
    size_t m_TotalEntities = 0;
    size_t m_ChunkByteSize = ArchetypeChunkBytes;
    uint32 m_ChunkCapacity = 1;

    TEFixedArray<size_t, MaxComponentTypes> m_FastColumnMap;
    TEMap<ComponentID, size_t> m_OverflowColumnMap;

    TEMap<ComponentID, size_t> m_AddEdges;
    TEMap<ComponentID, size_t> m_RemoveEdges;
};
