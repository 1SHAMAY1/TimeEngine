#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MathUtils.hpp"
#include "NetworkObjectComponent.hpp"

struct GridCell2D
{
    int32_t X = 0;
    int32_t Y = 0;

    bool operator==(const GridCell2D &other) const { return X == other.X && Y == other.Y; }
    bool operator<(const GridCell2D &other) const
    {
        if (X != other.X)
            return X < other.X;
        return Y < other.Y;
    }
};

template <>
struct TEHash<GridCell2D>
{
    size_t operator()(const GridCell2D &c) const noexcept
    {
        return (static_cast<size_t>(static_cast<uint32_t>(c.X)) * 73856093u) ^
               (static_cast<size_t>(static_cast<uint32_t>(c.Y)) * 19349663u);
    }
};

class TE_API SpatialHashGrid
{
public:
    float CellSize = 1000.0f; // 1000 world units per grid cell

    GridCell2D GetCell(const TEVector2 &worldPos) const
    {
        return {
            static_cast<int32_t>(::Floor(worldPos.x / CellSize)),
            static_cast<int32_t>(::Floor(worldPos.y / CellSize))
        };
    }

    void UpdateEntity(NetId netId, const TEVector2 &worldPos)
    {
        GridCell2D newCell = GetCell(worldPos);
        if (m_EntityCellMap.Contains(netId))
        {
            GridCell2D oldCell = m_EntityCellMap[netId];
            if (oldCell == newCell)
                return;
            RemoveFromBucket(oldCell, netId);
        }

        m_EntityCellMap[netId] = newCell;
        m_CellBuckets[newCell].Add(netId);
    }

    void RemoveEntity(NetId netId)
    {
        if (m_EntityCellMap.Contains(netId))
        {
            GridCell2D oldCell = m_EntityCellMap[netId];
            RemoveFromBucket(oldCell, netId);
            m_EntityCellMap.Remove(netId);
        }
    }

    TEArray<NetId> QueryRelevantEntities(const TEVector2 &observerPos, int cellRadius = 1) const
    {
        GridCell2D center = GetCell(observerPos);
        TEArray<NetId> relevant;

        for (int32_t dy = -cellRadius; dy <= cellRadius; ++dy)
        {
            for (int32_t dx = -cellRadius; dx <= cellRadius; ++dx)
            {
                GridCell2D cell{center.X + dx, center.Y + dy};
                auto it = m_CellBuckets.find(cell);
                if (it != m_CellBuckets.end())
                {
                    const auto &bucket = it->second;
                    for (size_t i = 0; i < bucket.Num(); ++i)
                    {
                        relevant.Add(bucket[i]);
                    }
                }
            }
        }
        return relevant;
    }

    size_t GetEntityCount() const { return m_EntityCellMap.Num(); }
    size_t GetActiveBucketCount() const { return m_CellBuckets.Num(); }

private:
    void RemoveFromBucket(const GridCell2D &cell, NetId netId)
    {
        if (!m_CellBuckets.Contains(cell))
            return;

        auto &bucket = m_CellBuckets[cell];
        for (size_t i = 0; i < bucket.Num(); ++i)
        {
            if (bucket[i] == netId)
            {
                bucket.RemoveAt(i);
                break;
            }
        }
        if (bucket.IsEmpty())
        {
            m_CellBuckets.Remove(cell);
        }
    }

    TEMap<NetId, GridCell2D> m_EntityCellMap;
    TEMap<GridCell2D, TEArray<NetId>> m_CellBuckets;
};
