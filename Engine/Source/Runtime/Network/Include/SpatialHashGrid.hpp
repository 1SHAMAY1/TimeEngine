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

    bool operator==(const GridCell2D& other) const { return X == other.X && Y == other.Y; }
    bool operator<(const GridCell2D& other) const
    {
        if (X != other.X) return X < other.X;
        return Y < other.Y;
    }
};

class TE_API SpatialHashGrid
{
public:
    float CellSize = 1000.0f; // 1000 world units per grid cell

    GridCell2D GetCell(const TEVector2& worldPos) const
    {
        return {
            static_cast<int32_t>(::Floor(worldPos.x / CellSize)),
            static_cast<int32_t>(::Floor(worldPos.y / CellSize))
        };
    }

    void UpdateEntity(NetId netId, const TEVector2& worldPos)
    {
        GridCell2D cell = GetCell(worldPos);
        m_EntityCellMap[netId] = cell;
    }

    void RemoveEntity(NetId netId)
    {
        m_EntityCellMap.Remove(netId);
    }

    TEArray<NetId> QueryRelevantEntities(const TEVector2& observerPos, int cellRadius = 1) const
    {
        GridCell2D center = GetCell(observerPos);
        TEArray<NetId> relevant;

        for (const auto& pair : m_EntityCellMap)
        {
            int dx = static_cast<int>(::Abs(pair.second.X - center.X));
            int dy = static_cast<int>(::Abs(pair.second.Y - center.Y));
            if (dx <= cellRadius && dy <= cellRadius)
            {
                relevant.Add(pair.first);
            }
        }
        return relevant;
    }

private:
    TEMap<NetId, GridCell2D> m_EntityCellMap;
};
