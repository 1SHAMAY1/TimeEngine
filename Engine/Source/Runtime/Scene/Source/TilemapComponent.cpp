#include "PreRequisites.h"
#include "TilemapComponent.hpp"
#include "TileSetAsset.hpp"
#include "AssetManager.hpp"
#include "BoxColliderComponent.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "Renderer2D.hpp"
#include "EngineTypes/TESet.hpp"
#include "Utils/TEFileSystem.hpp"
#include "MathUtils.hpp"

TilemapComponent::TilemapComponent()
{
    if (m_Layers.empty())
    {
        AddLayer("Default", 0, true);
    }
}

void TilemapComponent::OnAttach()
{
    if (m_Layers.empty())
    {
        AddLayer("Default", 0, true);
    }
    if (AutoColliders)
    {
        RebuildColliders();
    }
}

void TilemapComponent::Tick(float deltaTime)
{
    if (deltaTime > 0.0f)
    {
        m_AnimTime += deltaTime;
    }
}

int TilemapComponent::AddLayer(const TEString &name, int zIndex, bool collidable)
{
    TilemapLayer layer;
    layer.Name = name;
    layer.ZIndex = zIndex;
    layer.bIsCollidable = collidable;
    m_Layers.Add(layer);
    m_CollidersDirty = true;
    return static_cast<int>(m_Layers.Num() - 1);
}

void TilemapComponent::RemoveLayer(size_t layerIndex)
{
    if (layerIndex < m_Layers.Num())
    {
        m_Layers.RemoveAt(layerIndex);
        m_CollidersDirty = true;
    }
}

void TilemapComponent::ClearLayers()
{
    m_Layers.Clear();
    m_CollidersDirty = true;
}

void TilemapComponent::SerializeLayersToLines(TEArray<TEString> &outLines) const
{
    constexpr size_t kTilesPerLine = 32;

    for (size_t layerIdx = 0; layerIdx < m_Layers.Num(); ++layerIdx)
    {
        const TilemapLayer &layer = m_Layers[layerIdx];

        TEString safeName;
        for (size_t i = 0; i < layer.Name.Length(); ++i)
        {
            char c = layer.Name[i];
            if (c == '|' || c == '\n' || c == '\r')
                safeName += '_';
            else
                safeName += c;
        }
        if (safeName.IsEmpty())
            safeName = "Layer";

        TEString header = "Layer: ";
        header += safeName;
        header += "|";
        header += TEString::FromInt(layer.ZIndex);
        header += "|";
        header += TEString::FromFloat(layer.Opacity);
        header += "|";
        header += (layer.bIsVisible ? "1" : "0");
        header += "|";
        header += (layer.bIsCollidable ? "1" : "0");
        outLines.Add(header);

        // Sort chunk keys deterministically (cy then cx) for clean diffs & deterministic state
        TEArray<int64_t> chunkKeys;
        for (const auto &[key, chunk] : layer.Chunks)
        {
            if (chunk.NonEmptyCount > 0)
            {
                chunkKeys.Add(key);
            }
        }
        chunkKeys.Sort(
            [](int64_t a, int64_t b)
            {
                int32_t ax = 0, ay = 0, bx = 0, by = 0;
                UnpackChunkKey(a, ax, ay);
                UnpackChunkKey(b, bx, by);
                if (ay != by)
                    return ay < by;
                return ax < bx;
            });

        TEString lineBuf;
        size_t entryCount = 0;

        for (size_t k = 0; k < chunkKeys.Num(); ++k)
        {
            const TileChunk *chunkPtr = layer.Chunks.Find(chunkKeys[k]);
            if (!chunkPtr || chunkPtr->NonEmptyCount == 0)
                continue;

            int32_t cx = 0, cy = 0;
            UnpackChunkKey(chunkKeys[k], cx, cy);
            const int baseX = cx * kTilemapChunkSize;
            const int baseY = cy * kTilemapChunkSize;

            for (int ly = 0; ly < kTilemapChunkSize; ++ly)
            {
                for (int lx = 0; lx < kTilemapChunkSize; ++lx)
                {
                    const TileData &tile = chunkPtr->Tiles[static_cast<size_t>(ly * kTilemapChunkSize + lx)];
                    if (tile.TileID < 0)
                        continue;

                    if (entryCount > 0)
                        lineBuf += "|";

                    lineBuf += TEString::FromInt(baseX + lx);
                    lineBuf += ",";
                    lineBuf += TEString::FromInt(baseY + ly);
                    lineBuf += ",";
                    lineBuf += TEString::FromInt(tile.TileID);

                    int rot = tile.RotationSteps & 3;
                    if (tile.FlipH || tile.FlipV || rot != 0)
                    {
                        lineBuf += ",";
                        lineBuf += (tile.FlipH ? "1" : "0");
                        lineBuf += ",";
                        lineBuf += (tile.FlipV ? "1" : "0");
                        lineBuf += ",";
                        lineBuf += TEString::FromInt(rot);
                    }

                    entryCount++;
                    if (entryCount >= kTilesPerLine)
                    {
                        outLines.Add(TEString("Tiles: ") + lineBuf);
                        lineBuf = "";
                        entryCount = 0;
                    }
                }
            }
        }

        if (entryCount > 0)
        {
            outLines.Add(TEString("Tiles: ") + lineBuf);
        }
    }
}

bool TilemapComponent::DeserializeLayerLine(const TEString &line)
{
    TEString trimmed = line.Trim();
    if (trimmed.StartsWith("Layer:"))
    {
        TEString payload = trimmed.Mid(6).Trim();
        TEArray<TEString> parts = payload.Split("|");
        if (parts.IsEmpty())
            return false;

        TEString name = parts[0].Trim();
        if (name.IsEmpty())
            name = "Layer";
        int zIndex = (parts.Num() > 1) ? parts[1].Trim().ToInt() : 0;
        float opacity = (parts.Num() > 2) ? parts[2].Trim().ToFloat() : 1.0f;
        bool visible = (parts.Num() > 3) ? (parts[3].Trim().ToInt() != 0) : true;
        bool collidable = (parts.Num() > 4) ? (parts[4].Trim().ToInt() != 0) : true;

        int layerIdx = AddLayer(name, zIndex, collidable);
        if (layerIdx >= 0 && static_cast<size_t>(layerIdx) < m_Layers.Num())
        {
            m_Layers[static_cast<size_t>(layerIdx)].Opacity = opacity;
            m_Layers[static_cast<size_t>(layerIdx)].bIsVisible = visible;
            return true;
        }
        return false;
    }

    if (trimmed.StartsWith("Tiles:"))
    {
        if (m_Layers.IsEmpty())
            return false;

        size_t layerIdx = m_Layers.Num() - 1;
        TEString payload = trimmed.Mid(6).Trim();
        if (payload.IsEmpty())
            return true;

        TEArray<TEString> entries = payload.Split("|");
        for (size_t i = 0; i < entries.Num(); ++i)
        {
            TEString entry = entries[i].Trim();
            if (entry.IsEmpty())
                continue;

            TEArray<TEString> fields = entry.Split(",");
            if (fields.Num() >= 3)
            {
                int x = fields[0].Trim().ToInt();
                int y = fields[1].Trim().ToInt();
                int tileID = fields[2].Trim().ToInt();
                bool flipH = (fields.Num() > 3) ? (fields[3].Trim().ToInt() != 0) : false;
                bool flipV = (fields.Num() > 4) ? (fields[4].Trim().ToInt() != 0) : false;
                int rot = (fields.Num() > 5) ? (fields[5].Trim().ToInt() & 3) : 0;
                SetTileOnLayer(layerIdx, x, y, tileID, flipH, flipV, rot);
            }
        }
        return true;
    }

    return false;
}

void TilemapComponent::MoveLayer(size_t fromIndex, size_t toIndex)
{
    if (fromIndex >= m_Layers.Num() || toIndex >= m_Layers.Num() || fromIndex == toIndex)
        return;

    TilemapLayer moving = m_Layers[fromIndex];
    m_Layers.RemoveAt(fromIndex);
    m_Layers.Insert(toIndex, moving);
}

void TilemapComponent::SetLayerVisibility(size_t layerIndex, bool visible)
{
    if (layerIndex < m_Layers.Num())
    {
        m_Layers[layerIndex].bIsVisible = visible;
    }
}

void TilemapComponent::SetLayerCollidable(size_t layerIndex, bool collidable)
{
    if (layerIndex < m_Layers.Num() && m_Layers[layerIndex].bIsCollidable != collidable)
    {
        m_Layers[layerIndex].bIsCollidable = collidable;
        m_CollidersDirty = true;
    }
}

TilemapLayer *TilemapComponent::GetLayer(size_t layerIndex)
{
    if (layerIndex < m_Layers.Num())
        return &m_Layers[layerIndex];
    return nullptr;
}

const TilemapLayer *TilemapComponent::GetLayer(size_t layerIndex) const
{
    if (layerIndex < m_Layers.Num())
        return &m_Layers[layerIndex];
    return nullptr;
}

const TEArray<TileData> &TilemapComponent::GetTiles() const
{
    static const TEArray<TileData> s_Empty;
    return s_Empty;
}

void TilemapComponent::Resize(int newWidth, int newHeight)
{
    GridWidth = Max(1, newWidth);
    GridHeight = Max(1, newHeight);
    if (m_Layers.empty())
    {
        AddLayer("Default", 0, true);
        return;
    }

    // Explicit Resize() trims tiles outside [0, GridWidth) x [0, GridHeight) for legacy fixed-size callers
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        TEArray<int64_t> emptyChunkKeys;
        for (auto &[key, chunk] : m_Layers[l].Chunks)
        {
            int32_t cx = 0, cy = 0;
            UnpackChunkKey(key, cx, cy);
            const int baseX = cx * kTilemapChunkSize;
            const int baseY = cy * kTilemapChunkSize;

            for (int ly = 0; ly < kTilemapChunkSize; ++ly)
            {
                const int ty = baseY + ly;
                for (int lx = 0; lx < kTilemapChunkSize; ++lx)
                {
                    const int tx = baseX + lx;
                    if (tx < 0 || tx >= GridWidth || ty < 0 || ty >= GridHeight)
                    {
                        TileData &tile = chunk.Tiles[static_cast<size_t>(ly * kTilemapChunkSize + lx)];
                        if (tile.TileID >= 0)
                        {
                            tile = TileData{};
                            if (chunk.NonEmptyCount > 0)
                                chunk.NonEmptyCount--;
                        }
                    }
                }
            }

            if (chunk.NonEmptyCount == 0)
            {
                emptyChunkKeys.Add(key);
            }
        }

        for (size_t k = 0; k < emptyChunkKeys.Num(); ++k)
        {
            m_Layers[l].Chunks.Remove(emptyChunkKeys[k]);
        }
    }

    m_CollidersDirty = true;
}

void TilemapComponent::SetTile(int x, int y, int tileID, bool flipH, bool flipV, int rotationSteps)
{
    SetTileOnLayer(0, x, y, tileID, flipH, flipV, rotationSteps);
}

TileData TilemapComponent::GetTile(int x, int y) const { return GetTileOnLayer(0, x, y); }

void TilemapComponent::ClearTile(int x, int y) { ClearTileOnLayer(0, x, y); }

void TilemapComponent::ClearAll()
{
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        m_Layers[l].Chunks.Clear();
    }
    m_CollidersDirty = true;
}

void TilemapComponent::SetTileOnLayer(size_t layerIndex, int x, int y, int tileID, bool flipH, bool flipV,
                                      int rotationSteps)
{
    if (layerIndex >= m_Layers.Num())
        return;

    TilemapLayer &layer = m_Layers[layerIndex];
    const int32_t cx = FloorDivChunk(x);
    const int32_t cy = FloorDivChunk(y);
    const int lx = FloorModChunk(x);
    const int ly = FloorModChunk(y);
    const size_t localIdx = static_cast<size_t>(ly * kTilemapChunkSize + lx);
    const int64_t key = PackChunkKey(cx, cy);

    if (tileID < 0)
    {
        TileChunk *chunk = layer.Chunks.Find(key);
        if (!chunk)
            return;

        TileData &existing = chunk->Tiles[localIdx];
        if (existing.TileID >= 0)
        {
            existing = TileData{};
            if (chunk->NonEmptyCount > 0)
                chunk->NonEmptyCount--;
            if (chunk->NonEmptyCount == 0)
            {
                layer.Chunks.Remove(key);
            }
            if (layer.bIsCollidable)
                m_CollidersDirty = true;
        }
        return;
    }

    TileChunk *chunk = layer.Chunks.Find(key);
    if (!chunk)
    {
        layer.Chunks[key] = TileChunk{};
        chunk = layer.Chunks.Find(key);
    }
    if (!chunk)
        return;

    TileData &tile = chunk->Tiles[localIdx];
    const bool wasEmpty = (tile.TileID < 0);
    tile.TileID = tileID;
    tile.FlipH = flipH;
    tile.FlipV = flipV;
    tile.RotationSteps = ((rotationSteps % 4) + 4) % 4;
    if (wasEmpty)
    {
        chunk->NonEmptyCount++;
    }

    if (layer.bIsCollidable)
        m_CollidersDirty = true;
}

TileData TilemapComponent::GetTileOnLayer(size_t layerIndex, int x, int y) const
{
    if (layerIndex >= m_Layers.Num())
        return TileData{};

    const int32_t cx = FloorDivChunk(x);
    const int32_t cy = FloorDivChunk(y);
    const int lx = FloorModChunk(x);
    const int ly = FloorModChunk(y);
    const int64_t key = PackChunkKey(cx, cy);

    const TileChunk *chunk = m_Layers[layerIndex].Chunks.Find(key);
    if (!chunk)
        return TileData{};

    return chunk->Tiles[static_cast<size_t>(ly * kTilemapChunkSize + lx)];
}

void TilemapComponent::ClearTileOnLayer(size_t layerIndex, int x, int y)
{
    SetTileOnLayer(layerIndex, x, y, -1, false, false, 0);
}

void TilemapComponent::FillRect(size_t layerIndex, int x0, int y0, int x1, int y1, int tileID)
{
    if (layerIndex >= m_Layers.Num())
        return;

    int minX = Min(x0, x1);
    int maxX = Max(x0, x1);
    int minY = Min(y0, y1);
    int maxY = Max(y0, y1);

    constexpr int64_t kMaxRectCells = 65536;
    int64_t w = static_cast<int64_t>(maxX) - static_cast<int64_t>(minX) + 1;
    int64_t h = static_cast<int64_t>(maxY) - static_cast<int64_t>(minY) + 1;
    if (w <= 0 || h <= 0 || w * h > kMaxRectCells)
        return;

    for (int y = minY; y <= maxY; ++y)
    {
        for (int x = minX; x <= maxX; ++x)
        {
            SetTileOnLayer(layerIndex, x, y, tileID);
        }
    }
}

bool TilemapComponent::GetPopulatedTileBounds(size_t layerIndex, int &outMinX, int &outMinY, int &outMaxX,
                                              int &outMaxY) const
{
    if (layerIndex >= m_Layers.Num())
        return false;

    bool found = false;
    int minX = 0, minY = 0, maxX = 0, maxY = 0;

    for (const auto &[key, chunk] : m_Layers[layerIndex].Chunks)
    {
        if (chunk.NonEmptyCount == 0)
            continue;

        int32_t cx = 0, cy = 0;
        UnpackChunkKey(key, cx, cy);
        const int baseX = cx * kTilemapChunkSize;
        const int baseY = cy * kTilemapChunkSize;

        for (int ly = 0; ly < kTilemapChunkSize; ++ly)
        {
            for (int lx = 0; lx < kTilemapChunkSize; ++lx)
            {
                if (chunk.Tiles[static_cast<size_t>(ly * kTilemapChunkSize + lx)].TileID < 0)
                    continue;
                int tx = baseX + lx;
                int ty = baseY + ly;
                if (!found)
                {
                    minX = maxX = tx;
                    minY = maxY = ty;
                    found = true;
                }
                else
                {
                    if (tx < minX)
                        minX = tx;
                    if (ty < minY)
                        minY = ty;
                    if (tx > maxX)
                        maxX = tx;
                    if (ty > maxY)
                        maxY = ty;
                }
            }
        }
    }

    if (found)
    {
        outMinX = minX;
        outMinY = minY;
        outMaxX = maxX;
        outMaxY = maxY;
    }
    return found;
}

void TilemapComponent::FloodFill(size_t layerIndex, int startX, int startY, int newTileID)
{
    if (layerIndex >= m_Layers.Num())
        return;

    int targetTileID = GetTileOnLayer(layerIndex, startX, startY).TileID;
    if (targetTileID == newTileID)
        return;

    // Bound flood fill in infinite space so filling empty void cannot loop forever
    constexpr int kDefaultRadius = 32;
    constexpr int kMaxFilledTiles = 16384;
    int boundMinX = startX - kDefaultRadius;
    int boundMaxX = startX + kDefaultRadius;
    int boundMinY = startY - kDefaultRadius;
    int boundMaxY = startY + kDefaultRadius;

    int popMinX = 0, popMinY = 0, popMaxX = 0, popMaxY = 0;
    if (GetPopulatedTileBounds(layerIndex, popMinX, popMinY, popMaxX, popMaxY))
    {
        boundMinX = Min(boundMinX, popMinX - 2);
        boundMinY = Min(boundMinY, popMinY - 2);
        boundMaxX = Max(boundMaxX, popMaxX + 2);
        boundMaxY = Max(boundMaxY, popMaxY + 2);
    }

    TEArray<TEPair<int, int>> queue;
    TESet<int64_t> visited;
    size_t head = 0;
    int filledCount = 0;

    queue.Add({startX, startY});
    visited.Add(PackChunkKey(startX, startY));

    while (head < queue.Num() && filledCount < kMaxFilledTiles)
    {
        auto pt = queue[head++];
        int cx = pt.Key;
        int cy = pt.Value;

        if (cx < boundMinX || cx > boundMaxX || cy < boundMinY || cy > boundMaxY)
            continue;

        if (GetTileOnLayer(layerIndex, cx, cy).TileID != targetTileID)
            continue;

        SetTileOnLayer(layerIndex, cx, cy, newTileID);
        filledCount++;

        const int dx[4] = {1, -1, 0, 0};
        const int dy[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4; ++d)
        {
            int nx = cx + dx[d];
            int ny = cy + dy[d];
            int64_t nkey = PackChunkKey(nx, ny);
            if (!visited.Contains(nkey))
            {
                visited.Add(nkey);
                queue.Add({nx, ny});
            }
        }
    }
}

bool TilemapComponent::TileBelongsToTerrain(int tileID, int terrainID, const TileSetAsset *tileSet) const
{
    if (!tileSet || tileID < 0)
        return false;

    const TerrainAutotileRule *rule = tileSet->FindTerrainRule(terrainID);
    if (!rule)
        return false;

    for (const auto &[mask, mappedTileID] : rule->BitmaskToTileMap)
    {
        if (mappedTileID == tileID)
            return true;
    }
    return false;
}

void TilemapComponent::PaintAutotile(size_t layerIndex, int x, int y, int terrainID, const TileSetAsset *tileSet)
{
    if (!tileSet || layerIndex >= m_Layers.Num())
        return;

    const TerrainAutotileRule *rule = tileSet->FindTerrainRule(terrainID);
    if (!rule || rule->BitmaskToTileMap.IsEmpty())
        return;

    int seedTileID = tileSet->ResolveAutotileID(terrainID, 0);
    if (seedTileID < 0)
    {
        for (const auto &[mask, mappedTileID] : rule->BitmaskToTileMap)
        {
            seedTileID = mappedTileID;
            break;
        }
    }
    SetTileOnLayer(layerIndex, x, y, seedTileID);

    auto updateCell = [&](int cx, int cy)
    {
        auto isTerrain = [&](int nx, int ny) -> bool
        {
            return TileBelongsToTerrain(GetTileOnLayer(layerIndex, nx, ny).TileID, terrainID, tileSet);
        };

        bool n = isTerrain(cx, cy + 1);
        bool ne = isTerrain(cx + 1, cy + 1);
        bool e = isTerrain(cx + 1, cy);
        bool se = isTerrain(cx + 1, cy - 1);
        bool s = isTerrain(cx, cy - 1);
        bool sw = isTerrain(cx - 1, cy - 1);
        bool w = isTerrain(cx - 1, cy);
        bool nw = isTerrain(cx - 1, cy + 1);

        uint8_t bitmask = TileSetAsset::CalculateWangBitmask(n, ne, e, se, s, sw, w, nw);
        int tileID = tileSet->ResolveAutotileID(terrainID, bitmask);
        if (tileID >= 0)
        {
            SetTileOnLayer(layerIndex, cx, cy, tileID);
        }
    };

    for (int dy = -1; dy <= 1; ++dy)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            int nx = x + dx;
            int ny = y + dy;
            if (TileBelongsToTerrain(GetTileOnLayer(layerIndex, nx, ny).TileID, terrainID, tileSet))
            {
                updateCell(nx, ny);
            }
        }
    }
}

void TilemapComponent::EraseAutotile(size_t layerIndex, int x, int y, int terrainID, const TileSetAsset *tileSet)
{
    if (layerIndex >= m_Layers.Num())
        return;

    ClearTileOnLayer(layerIndex, x, y);
    if (!tileSet)
        return;

    const TerrainAutotileRule *rule = tileSet->FindTerrainRule(terrainID);
    if (!rule)
        return;

    auto isTerrain = [&](int nx, int ny) -> bool
    {
        return TileBelongsToTerrain(GetTileOnLayer(layerIndex, nx, ny).TileID, terrainID, tileSet);
    };

    for (int dy = -1; dy <= 1; ++dy)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            if (dx == 0 && dy == 0)
                continue;
            int cx = x + dx;
            int cy = y + dy;
            if (!isTerrain(cx, cy))
                continue;

            bool n = isTerrain(cx, cy + 1);
            bool ne = isTerrain(cx + 1, cy + 1);
            bool e = isTerrain(cx + 1, cy);
            bool se = isTerrain(cx + 1, cy - 1);
            bool s = isTerrain(cx, cy - 1);
            bool sw = isTerrain(cx - 1, cy - 1);
            bool w = isTerrain(cx - 1, cy);
            bool nw = isTerrain(cx - 1, cy + 1);

            uint8_t bitmask = TileSetAsset::CalculateWangBitmask(n, ne, e, se, s, sw, w, nw);
            int tileID = tileSet->ResolveAutotileID(terrainID, bitmask);
            if (tileID >= 0)
            {
                SetTileOnLayer(layerIndex, cx, cy, tileID);
            }
        }
    }
}

void TilemapComponent::StampProp(size_t layerIndex, int anchorX, int anchorY, int propID, const TileSetAsset *tileSet)
{
    if (!tileSet || layerIndex >= m_Layers.Num())
        return;

    const TilePropEntry *prop = tileSet->FindProp(propID);
    if (!prop)
        return;

    for (const auto &cell : prop->Cells)
    {
        SetTileOnLayer(layerIndex, anchorX + cell.OffsetX, anchorY + cell.OffsetY, cell.TileID);
    }
}

bool TilemapComponent::WorldToGrid(const TEVector2 &worldPos, const TEMatrix4 &worldModel, int &outX, int &outY) const
{
    return WorldToGridUnclamped(worldPos, worldModel, outX, outY);
}

bool TilemapComponent::WorldToGridUnclamped(const TEVector2 &worldPos, const TEMatrix4 &worldModel, int &outX,
                                            int &outY) const
{
    if (TileSize.x <= 0.0001f || TileSize.y <= 0.0001f)
        return false;

    TEVector4 origin = worldModel * TEVector4(0.0f, 0.0f, 0.0f, 1.0f);
    float localX = worldPos.x - origin.x;
    float localY = worldPos.y - origin.y;

    outX = static_cast<int>(Floor(localX / TileSize.x));
    outY = static_cast<int>(Floor(localY / TileSize.y));
    return true;
}

bool TilemapComponent::ExpandToInclude(int /*gx*/, int /*gy*/, int &outShiftX, int &outShiftY)
{
    // Infinite sparse chunk storage needs no grid expansion or origin shift
    outShiftX = 0;
    outShiftY = 0;
    return false;
}

TEVector2 TilemapComponent::GridToWorldCenter(int gx, int gy, const TEMatrix4 &worldModel) const
{
    TEVector2 localCenter(gx * TileSize.x + TileSize.x * 0.5f, gy * TileSize.y + TileSize.y * 0.5f);
    TEVector4 worldCenter = worldModel * TEVector4(localCenter.x, localCenter.y, 0.0f, 1.0f);
    return TEVector2(worldCenter.x, worldCenter.y);
}

void TilemapComponent::RebuildColliders()
{
    Entity owner = GetOwnerEntity();
    EntityManager *em = owner.GetEntityManager();
    if (!em)
    {
        m_CollidersDirty = false;
        return;
    }

    // Clear previously generated collider child entities
    for (EntityID colID : m_GeneratedColliderEntities)
    {
        if (em->IsValid(colID))
        {
            em->DestroyEntity(Entity(colID, em));
        }
    }
    m_GeneratedColliderEntities.Clear();

    if (!AutoColliders)
    {
        m_CollidersDirty = false;
        return;
    }

    TERef<TileSetAsset> tileSet = TileSetHandle != 0 ? AssetManager::GetAsset<TileSetAsset>(TileSetHandle) : nullptr;

    // Collect all unique chunk keys that have collidable tiles
    TESet<int64_t> activeChunkKeys;
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        if (!m_Layers[l].bIsCollidable)
            continue;
        for (const auto &[key, chunk] : m_Layers[l].Chunks)
        {
            if (chunk.NonEmptyCount > 0)
            {
                activeChunkKeys.Add(key);
            }
        }
    }

    // Per-chunk greedy 2D rectangle merging
    int rectIdx = 0;
    TEFixedArray<bool, kTilemapChunkArea> solid;
    TEFixedArray<bool, kTilemapChunkArea> visited;

    for (int64_t chunkKey : activeChunkKeys)
    {
        int32_t cx = 0, cy = 0;
        UnpackChunkKey(chunkKey, cx, cy);
        const int baseX = cx * kTilemapChunkSize;
        const int baseY = cy * kTilemapChunkSize;

        for (size_t i = 0; i < static_cast<size_t>(kTilemapChunkArea); ++i)
        {
            solid[i] = false;
            visited[i] = false;
        }

        for (size_t l = 0; l < m_Layers.Num(); ++l)
        {
            const auto &layer = m_Layers[l];
            if (!layer.bIsCollidable)
                continue;

            const TileChunk *chunk = layer.Chunks.Find(chunkKey);
            if (!chunk || chunk->NonEmptyCount == 0)
                continue;

            for (size_t i = 0; i < static_cast<size_t>(kTilemapChunkArea); ++i)
            {
                const TileData &tile = chunk->Tiles[i];
                if (tile.TileID < 0)
                    continue;

                bool isTileSolid = true;
                if (tileSet)
                {
                    if (const auto *entry = tileSet->FindTile(tile.TileID))
                    {
                        isTileSolid = entry->IsCollidable;
                    }
                }
                if (isTileSolid)
                {
                    solid[i] = true;
                }
            }
        }

        for (int ly = 0; ly < kTilemapChunkSize; ++ly)
        {
            for (int lx = 0; lx < kTilemapChunkSize; ++lx)
            {
                size_t idx = static_cast<size_t>(ly * kTilemapChunkSize + lx);
                if (!solid[idx] || visited[idx])
                    continue;

                int w = 1;
                while (lx + w < kTilemapChunkSize)
                {
                    size_t nextIdx = static_cast<size_t>(ly * kTilemapChunkSize + (lx + w));
                    if (!solid[nextIdx] || visited[nextIdx])
                        break;
                    ++w;
                }

                int h = 1;
                bool canExpand = true;
                while (ly + h < kTilemapChunkSize && canExpand)
                {
                    for (int dx = 0; dx < w; ++dx)
                    {
                        size_t checkIdx = static_cast<size_t>((ly + h) * kTilemapChunkSize + (lx + dx));
                        if (!solid[checkIdx] || visited[checkIdx])
                        {
                            canExpand = false;
                            break;
                        }
                    }
                    if (canExpand)
                        ++h;
                }

                for (int dy = 0; dy < h; ++dy)
                {
                    for (int dx = 0; dx < w; ++dx)
                    {
                        visited[static_cast<size_t>((ly + dy) * kTilemapChunkSize + (lx + dx))] = true;
                    }
                }

                EntityID childID = em->CreateEntity();
                auto *tag = em->AddComponent<TagComponent>(childID);
                if (tag)
                    tag->Tag = "__TileCollider_" + TEString::FromInt(rectIdx++);

                auto *tc = em->GetComponent<TransformComponent>(childID);
                if (tc)
                {
                    tc->Parent = owner.GetID();
                    tc->Transform.Position = TEVector((baseX + lx + w * 0.5f) * TileSize.x,
                                                      (baseY + ly + h * 0.5f) * TileSize.y, 0.0f);
                }

                auto *box = em->AddComponent<BoxColliderComponent>(childID);
                if (box)
                {
                    box->Size = TEVector2(w * TileSize.x, h * TileSize.y);
                }

                if (auto *ownerTC = em->GetComponent<TransformComponent>(owner.GetID()))
                {
                    ownerTC->Children.Add(childID);
                }

                m_GeneratedColliderEntities.Add(childID);
            }
        }
    }

    m_CollidersDirty = false;
}

bool TilemapComponent::LoadFromTMX(const TEString &tmxFilePath)
{
    if (!TEFileSystem::Exists(tmxFilePath) || m_Layers.empty())
        return false;

    const int width = Max(1, GridWidth);
    return TEFileSystem::ForEachLine(tmxFilePath,
                                     [this, width](const TEString &line)
                                     {
                                         TEString trimmed = line.Trim();
                                         if (trimmed.StartsWith("data: "))
                                         {
                                             auto numbers = trimmed.Mid(6).Split(",");
                                             for (size_t i = 0; i < numbers.Num(); ++i)
                                             {
                                                 int id = numbers[i].Trim().ToInt() - 1;
                                                 if (id >= 0)
                                                 {
                                                     int gx = static_cast<int>(i) % width;
                                                     int gy = static_cast<int>(i) / width;
                                                     SetTileOnLayer(0, gx, gy, id);
                                                 }
                                             }
                                         }
                                         return true;
                                     });
}

void TilemapComponent::OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel,
                                const TERef<Material> & /*material*/) const
{
    if (!renderer || TileSize.x <= 0.0001f || TileSize.y <= 0.0001f)
        return;

    TERef<TileSetAsset> tileSet = TileSetHandle != 0 ? AssetManager::GetAsset<TileSetAsset>(TileSetHandle) : nullptr;
    TERef<Texture> atlasTex = (tileSet && tileSet->GetTextureAtlasHandle() != 0)
                                  ? AssetManager::GetAsset<Texture>(tileSet->GetTextureAtlasHandle())
                                  : nullptr;

    // Compute camera frustum culling range in tile & chunk coordinates
    TEVector2 worldMin(0.0f, 0.0f);
    TEVector2 worldMax(0.0f, 0.0f);
    bool hasCullBounds = renderer->GetVisibleWorldBounds(worldMin, worldMax);
    int visMinTX = 0, visMinTY = 0, visMaxTX = 0, visMaxTY = 0;
    int visMinCX = 0, visMinCY = 0, visMaxCX = 0, visMaxCY = 0;
    if (hasCullBounds)
    {
        TEVector4 origin4 = worldModel * TEVector4(0.0f, 0.0f, 0.0f, 1.0f);
        TEVector2 tilemapOrigin(origin4.x, origin4.y);
        GetVisibleTileRange(worldMin, worldMax, tilemapOrigin, visMinTX, visMinTY, visMaxTX, visMaxTY);
        // 1-tile safety margin for rotated/scaled transforms
        visMinTX -= 1;
        visMinTY -= 1;
        visMaxTX += 1;
        visMaxTY += 1;
        visMinCX = FloorDivChunk(visMinTX);
        visMinCY = FloorDivChunk(visMinTY);
        visMaxCX = FloorDivChunk(visMaxTX);
        visMaxCY = FloorDivChunk(visMaxTY);
    }

    // Sort layer indices ascending by ZIndex
    TEArray<size_t> order;
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        order.Add(l);
    }
    order.Sort(
        [this](size_t a, size_t b)
        {
            if (m_Layers[a].ZIndex != m_Layers[b].ZIndex)
                return m_Layers[a].ZIndex < m_Layers[b].ZIndex;
            return a < b;
        });

    auto renderChunk = [&](const TileChunk &chunk, int32_t cx, int32_t cy, const TEColor &layerTint)
    {
        if (chunk.NonEmptyCount == 0)
            return;

        const int baseX = cx * kTilemapChunkSize;
        const int baseY = cy * kTilemapChunkSize;
        int lyStart = 0;
        int lyEnd = kTilemapChunkSize - 1;
        int lxStart = 0;
        int lxEnd = kTilemapChunkSize - 1;

        if (hasCullBounds)
        {
            if (baseX + lxStart < visMinTX)
                lxStart = visMinTX - baseX;
            if (baseX + lxEnd > visMaxTX)
                lxEnd = visMaxTX - baseX;
            if (baseY + lyStart < visMinTY)
                lyStart = visMinTY - baseY;
            if (baseY + lyEnd > visMaxTY)
                lyEnd = visMaxTY - baseY;
            if (lxStart > lxEnd || lyStart > lyEnd)
                return;
        }

        for (int ly = lyStart; ly <= lyEnd; ++ly)
        {
            for (int lx = lxStart; lx <= lxEnd; ++lx)
            {
                const TileData &tile = chunk.Tiles[static_cast<size_t>(ly * kTilemapChunkSize + lx)];
                if (tile.TileID < 0)
                    continue;

                const int x = baseX + lx;
                const int y = baseY + ly;
                TEVector2 tilePos(x * TileSize.x + TileSize.x * 0.5f, y * TileSize.y + TileSize.y * 0.5f);
                TEVector4 tileWorldPos = worldModel * TEVector4(tilePos.x, tilePos.y, 0.0f, 1.0f);
                float rotRad = static_cast<float>(tile.RotationSteps & 3) * (3.14159265f * 0.5f);

                if (tileSet && atlasTex)
                {
                    int resolvedID = tile.TileID;
                    if (const AnimatedTileEntry *anim = tileSet->FindAnimatedTile(tile.TileID))
                    {
                        if (!anim->FrameTileIDs.IsEmpty() && anim->FrameRate > 0.0f)
                        {
                            size_t frameIdx =
                                static_cast<size_t>(m_AnimTime * anim->FrameRate) % anim->FrameTileIDs.Num();
                            resolvedID = anim->FrameTileIDs[frameIdx];
                        }
                    }

                    TEVector4 uvRect(0.0f, 0.0f, 1.0f, 1.0f);
                    if (const TileSetEntry *entry = tileSet->FindTile(resolvedID))
                    {
                        uvRect = entry->UVRect;
                    }

                    if (tile.FlipH)
                    {
                        float tmp = uvRect.x;
                        uvRect.x = uvRect.z;
                        uvRect.z = tmp;
                    }
                    // Images load top-down (v=0 is image top), while RenderBatcher maps uvRect.y
                    // to the quad bottom (-0.5) and uvRect.w to top (+0.5); invert V by default so tiles sit upright.
                    if (!tile.FlipV)
                    {
                        float tmp = uvRect.y;
                        uvRect.y = uvRect.w;
                        uvRect.w = tmp;
                    }

                    if (rotRad != 0.0f)
                        renderer->DrawRotatedQuadSubRect(TEVector2(tileWorldPos.x, tileWorldPos.y), TileSize, rotRad,
                                                         atlasTex, uvRect, layerTint);
                    else
                        renderer->DrawQuadSubRect(TEVector2(tileWorldPos.x, tileWorldPos.y), TileSize, atlasTex, uvRect,
                                                  layerTint);
                }
                else
                {
                    if (rotRad != 0.0f)
                        renderer->DrawRotatedQuad(TEVector2(tileWorldPos.x, tileWorldPos.y), TileSize, rotRad,
                                                  layerTint);
                    else
                        renderer->DrawQuad(TEVector2(tileWorldPos.x, tileWorldPos.y), TileSize, layerTint);
                }
            }
        }
    };

    for (size_t idx = 0; idx < order.Num(); ++idx)
    {
        const auto &layer = m_Layers[order[idx]];
        if (!layer.bIsVisible || layer.Chunks.IsEmpty())
            continue;

        TEColor layerTint(1.0f, 1.0f, 1.0f, layer.Opacity);

        if (hasCullBounds)
        {
            const int64_t visChunkW = static_cast<int64_t>(visMaxCX) - static_cast<int64_t>(visMinCX) + 1;
            const int64_t visChunkH = static_cast<int64_t>(visMaxCY) - static_cast<int64_t>(visMinCY) + 1;
            const bool iterateVisibleGrid =
                (visChunkW > 0 && visChunkH > 0 && visChunkW * visChunkH <= static_cast<int64_t>(layer.Chunks.Num()));

            if (iterateVisibleGrid)
            {
                for (int cy = visMinCY; cy <= visMaxCY; ++cy)
                {
                    for (int cx = visMinCX; cx <= visMaxCX; ++cx)
                    {
                        if (const TileChunk *chunk = layer.Chunks.Find(PackChunkKey(cx, cy)))
                        {
                            renderChunk(*chunk, cx, cy, layerTint);
                        }
                    }
                }
            }
            else
            {
                for (const auto &[key, chunk] : layer.Chunks)
                {
                    int32_t cx = 0, cy = 0;
                    UnpackChunkKey(key, cx, cy);
                    if (cx < visMinCX || cx > visMaxCX || cy < visMinCY || cy > visMaxCY)
                        continue;
                    renderChunk(chunk, cx, cy, layerTint);
                }
            }
        }
        else
        {
            for (const auto &[key, chunk] : layer.Chunks)
            {
                int32_t cx = 0, cy = 0;
                UnpackChunkKey(key, cx, cy);
                renderChunk(chunk, cx, cy, layerTint);
            }
        }
    }
}

bool TilemapComponent::GetVisibleTileRange(const TEVector2 &worldMin, const TEVector2 &worldMax,
                                           const TEVector2 &tilemapOrigin, int &outMinX, int &outMinY, int &outMaxX,
                                           int &outMaxY) const
{
    if (TileSize.x <= 0.0001f || TileSize.y <= 0.0001f)
    {
        outMinX = outMinY = 0;
        outMaxX = outMaxY = -1;
        return false;
    }

    outMinX = static_cast<int>(Floor((worldMin.x - tilemapOrigin.x) / TileSize.x));
    outMinY = static_cast<int>(Floor((worldMin.y - tilemapOrigin.y) / TileSize.y));
    outMaxX = static_cast<int>(Floor((worldMax.x - tilemapOrigin.x) / TileSize.x));
    outMaxY = static_cast<int>(Floor((worldMax.y - tilemapOrigin.y) / TileSize.y));
    return outMinX <= outMaxX && outMinY <= outMaxY;
}
