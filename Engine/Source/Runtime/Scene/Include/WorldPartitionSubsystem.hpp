#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

struct WorldChunkCoord2D
{
    int32_t X = 0;
    int32_t Y = 0;

    bool operator==(const WorldChunkCoord2D &other) const { return X == other.X && Y == other.Y; }
    bool operator<(const WorldChunkCoord2D &other) const
    {
        if (X != other.X)
            return X < other.X;
        return Y < other.Y;
    }
};

class TE_API WorldPartitionSubsystem
{
public:
    float ChunkSize = 64.0f;
    int32_t LoadRadiusChunks = 2;
    int32_t UnloadRadiusChunks = 3; // Hysteresis prevents boundary thrashing
    float OriginRebaseThreshold = 4096.0f;

    WorldChunkCoord2D WorldToChunk(const TEVector2 &worldPos) const
    {
        return {
            static_cast<int32_t>(Floor(worldPos.x / ChunkSize)),
            static_cast<int32_t>(Floor(worldPos.y / ChunkSize))
        };
    }

    TEVector2 GetAccumulatedOriginOffset() const { return m_OriginOffset; }

    void UpdateStreaming(const TEVector2 &observerPos,
                         TEArray<WorldChunkCoord2D> &outToLoad,
                         TEArray<WorldChunkCoord2D> &outToUnload)
    {
        outToLoad.Clear();
        outToUnload.Clear();

        WorldChunkCoord2D center = WorldToChunk(observerPos);

        // Queue chunks inside LoadRadiusChunks that are not yet loaded
        for (int32_t dy = -LoadRadiusChunks; dy <= LoadRadiusChunks; ++dy)
        {
            for (int32_t dx = -LoadRadiusChunks; dx <= LoadRadiusChunks; ++dx)
            {
                WorldChunkCoord2D coord{center.X + dx, center.Y + dy};
                if (!IsChunkLoaded(coord))
                {
                    m_LoadedChunks.Add(coord);
                    outToLoad.Add(coord);
                }
            }
        }

        // Unload chunks strictly beyond UnloadRadiusChunks
        for (size_t i = m_LoadedChunks.Num(); i > 0; --i)
        {
            const WorldChunkCoord2D &c = m_LoadedChunks[i - 1];
            int32_t dx = Abs(c.X - center.X);
            int32_t dy = Abs(c.Y - center.Y);
            if (dx > UnloadRadiusChunks || dy > UnloadRadiusChunks)
            {
                outToUnload.Add(c);
                m_LoadedChunks.RemoveAt(i - 1);
            }
        }
    }

    bool TryRebaseOrigin(TEVector2 &inOutObserverPos, TEVector2 &outShift)
    {
        outShift = TEVector2(0.0f, 0.0f);
        if (Abs(inOutObserverPos.x) < OriginRebaseThreshold &&
            Abs(inOutObserverPos.y) < OriginRebaseThreshold)
        {
            return false;
        }

        outShift = inOutObserverPos;
        m_OriginOffset = m_OriginOffset + outShift;
        inOutObserverPos = TEVector2(0.0f, 0.0f);
        return true;
    }

    bool IsChunkLoaded(const WorldChunkCoord2D &coord) const
    {
        for (const auto &c : m_LoadedChunks)
        {
            if (c == coord)
                return true;
        }
        return false;
    }

    size_t GetLoadedChunkCount() const { return m_LoadedChunks.Num(); }

    void Reset()
    {
        m_LoadedChunks.Clear();
        m_OriginOffset = TEVector2(0.0f, 0.0f);
    }

private:
    TEArray<WorldChunkCoord2D> m_LoadedChunks;
    TEVector2 m_OriginOffset = TEVector2(0.0f, 0.0f);
};

class TE_API WorldMapSubsystem
{
public:
    void MarkRoomDiscovered(const TEString &roomID)
    {
        if (!roomID.IsEmpty() && !IsRoomDiscovered(roomID))
        {
            m_DiscoveredRooms.Add(roomID);
        }
    }

    bool IsRoomDiscovered(const TEString &roomID) const
    {
        for (const auto &r : m_DiscoveredRooms)
        {
            if (r == roomID)
                return true;
        }
        return false;
    }

    size_t GetDiscoveredRoomCount() const { return m_DiscoveredRooms.Num(); }
    const TEArray<TEString> &GetDiscoveredRooms() const { return m_DiscoveredRooms; }

    void Clear() { m_DiscoveredRooms.Clear(); }

private:
    TEArray<TEString> m_DiscoveredRooms;
};
