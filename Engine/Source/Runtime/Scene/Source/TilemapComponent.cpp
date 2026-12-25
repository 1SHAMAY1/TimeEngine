#include "PreRequisites.h"
#include "TilemapComponent.hpp"
#include "TileSetAsset.hpp"
#include "AssetManager.hpp"
#include "BoxColliderComponent.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "Utils/TEFileSystem.hpp"
#include "MathUtils.hpp"

TilemapComponent::TilemapComponent() { Resize(GridWidth, GridHeight); }

void TilemapComponent::OnAttach()
{
    Resize(GridWidth, GridHeight);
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
    layer.Tiles.Resize(static_cast<size_t>(GridWidth * GridHeight));
    for (size_t i = 0; i < layer.Tiles.Num(); ++i)
    {
        layer.Tiles[i] = TileData{};
    }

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

        TEString chunk;
        size_t chunkCount = 0;

        for (int y = 0; y < GridHeight; ++y)
        {
            for (int x = 0; x < GridWidth; ++x)
            {
                size_t idx = static_cast<size_t>(y * GridWidth + x);
                if (idx >= layer.Tiles.Num())
                    continue;

                const TileData &tile = layer.Tiles[idx];
                if (tile.TileID < 0)
                    continue;

                if (chunkCount > 0)
                    chunk += "|";

                chunk += TEString::FromInt(x);
                chunk += ",";
                chunk += TEString::FromInt(y);
                chunk += ",";
                chunk += TEString::FromInt(tile.TileID);

                int rot = tile.RotationSteps & 3;
                if (tile.FlipH || tile.FlipV || rot != 0)
                {
                    chunk += ",";
                    chunk += (tile.FlipH ? "1" : "0");
                    chunk += ",";
                    chunk += (tile.FlipV ? "1" : "0");
                    chunk += ",";
                    chunk += TEString::FromInt(rot);
                }

                chunkCount++;
                if (chunkCount >= kTilesPerLine)
                {
                    outLines.Add(TEString("Tiles: ") + chunk);
                    chunk = "";
                    chunkCount = 0;
                }
            }
        }

        if (chunkCount > 0)
        {
            outLines.Add(TEString("Tiles: ") + chunk);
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
    if (!m_Layers.empty())
        return m_Layers[0].Tiles;
    return s_Empty;
}

void TilemapComponent::Resize(int newWidth, int newHeight)
{
    int oldWidth = GridWidth;
    int oldHeight = GridHeight;
    GridWidth = Max(1, newWidth);
    GridHeight = Max(1, newHeight);

    if (m_Layers.empty())
    {
        AddLayer("Default", 0, true);
        return;
    }

    size_t total = static_cast<size_t>(GridWidth * GridHeight);
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        if (m_Layers[l].Tiles.Num() == total && oldWidth == GridWidth && oldHeight == GridHeight)
            continue;

        TEArray<TileData> newTiles;
        newTiles.Resize(total);
        for (size_t i = 0; i < total; ++i)
        {
            newTiles[i] = TileData{};
        }

        if (m_Layers[l].Tiles.Num() > 0 && oldWidth > 0 && oldHeight > 0)
        {
            int copyW = Min(oldWidth, GridWidth);
            int copyH = Min(oldHeight, GridHeight);
            for (int y = 0; y < copyH; ++y)
            {
                for (int x = 0; x < copyW; ++x)
                {
                    size_t oldIdx = static_cast<size_t>(y * oldWidth + x);
                    if (oldIdx < m_Layers[l].Tiles.Num())
                    {
                        newTiles[static_cast<size_t>(y * GridWidth + x)] = m_Layers[l].Tiles[oldIdx];
                    }
                }
            }
        }

        m_Layers[l].Tiles = TEMove(newTiles);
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
        for (size_t i = 0; i < m_Layers[l].Tiles.Num(); ++i)
        {
            m_Layers[l].Tiles[i] = TileData{};
        }
    }
    m_CollidersDirty = true;
}

void TilemapComponent::SetTileOnLayer(size_t layerIndex, int x, int y, int tileID, bool flipH, bool flipV,
                                      int rotationSteps)
{
    if (layerIndex >= m_Layers.Num() || x < 0 || x >= GridWidth || y < 0 || y >= GridHeight)
        return;

    size_t index = static_cast<size_t>(y * GridWidth + x);
    if (index < m_Layers[layerIndex].Tiles.Num())
    {
        auto &tile = m_Layers[layerIndex].Tiles[index];
        tile.TileID = tileID;
        tile.FlipH = flipH;
        tile.FlipV = flipV;
        tile.RotationSteps = ((rotationSteps % 4) + 4) % 4;
        if (m_Layers[layerIndex].bIsCollidable)
            m_CollidersDirty = true;
    }
}

TileData TilemapComponent::GetTileOnLayer(size_t layerIndex, int x, int y) const
{
    if (layerIndex >= m_Layers.Num() || x < 0 || x >= GridWidth || y < 0 || y >= GridHeight)
        return TileData{};

    size_t index = static_cast<size_t>(y * GridWidth + x);
    if (index < m_Layers[layerIndex].Tiles.Num())
    {
        return m_Layers[layerIndex].Tiles[index];
    }
    return TileData{};
}

void TilemapComponent::ClearTileOnLayer(size_t layerIndex, int x, int y)
{
    SetTileOnLayer(layerIndex, x, y, -1, false, false, 0);
}

void TilemapComponent::FillRect(size_t layerIndex, int x0, int y0, int x1, int y1, int tileID)
{
    int minX = Max(0, Min(x0, x1));
    int maxX = Min(GridWidth - 1, Max(x0, x1));
    int minY = Max(0, Min(y0, y1));
    int maxY = Min(GridHeight - 1, Max(y0, y1));

    for (int y = minY; y <= maxY; ++y)
    {
        for (int x = minX; x <= maxX; ++x)
        {
            SetTileOnLayer(layerIndex, x, y, tileID);
        }
    }
}

void TilemapComponent::FloodFill(size_t layerIndex, int startX, int startY, int newTileID)
{
    if (startX < 0 || startX >= GridWidth || startY < 0 || startY >= GridHeight)
        return;

    int targetTileID = GetTileOnLayer(layerIndex, startX, startY).TileID;
    if (targetTileID == newTileID)
        return;

    TEArray<TEPair<int, int>> queue;
    size_t head = 0;
    queue.Add({startX, startY});

    while (head < queue.Num())
    {
        auto pt = queue[head++];
        int cx = pt.Key;
        int cy = pt.Value;

        if (cx < 0 || cx >= GridWidth || cy < 0 || cy >= GridHeight)
            continue;

        if (GetTileOnLayer(layerIndex, cx, cy).TileID != targetTileID)
            continue;

        SetTileOnLayer(layerIndex, cx, cy, newTileID);

        queue.Add({cx + 1, cy});
        queue.Add({cx - 1, cy});
        queue.Add({cx, cy + 1});
        queue.Add({cx, cy - 1});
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
    if (!tileSet || x < 0 || x >= GridWidth || y < 0 || y >= GridHeight)
        return;

    const TerrainAutotileRule *rule = tileSet->FindTerrainRule(terrainID);
    if (!rule || rule->BitmaskToTileMap.IsEmpty())
        return;

    // Seed center cell with a valid tile belonging to this terrain rule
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
        if (cx < 0 || cx >= GridWidth || cy < 0 || cy >= GridHeight)
            return;

        auto isTerrain = [&](int nx, int ny) -> bool
        {
            if (nx < 0 || nx >= GridWidth || ny < 0 || ny >= GridHeight)
                return false;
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

    // Solve for center and 8 neighbors matching this terrain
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
    if (x < 0 || x >= GridWidth || y < 0 || y >= GridHeight)
        return;

    ClearTileOnLayer(layerIndex, x, y);
    if (!tileSet)
        return;

    const TerrainAutotileRule *rule = tileSet->FindTerrainRule(terrainID);
    if (!rule)
        return;

    auto isTerrain = [&](int nx, int ny) -> bool
    {
        if (nx < 0 || nx >= GridWidth || ny < 0 || ny >= GridHeight)
            return false;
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
    int gx = 0;
    int gy = 0;
    if (!WorldToGridUnclamped(worldPos, worldModel, gx, gy))
        return false;

    if (gx < 0 || gx >= GridWidth || gy < 0 || gy >= GridHeight)
        return false;

    outX = gx;
    outY = gy;
    return true;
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

bool TilemapComponent::ExpandToInclude(int gx, int gy, int &outShiftX, int &outShiftY)
{
    outShiftX = 0;
    outShiftY = 0;
    if (gx >= 0 && gx < GridWidth && gy >= 0 && gy < GridHeight)
        return false;

    constexpr int kMaxGridDim = 512;
    constexpr int kDefaultPad = 8;

    auto computeDelta = [&](int pad, int &addLeft, int &addRight, int &addBottom, int &addTop)
    {
        addLeft = (gx < 0) ? (-gx + pad - 1) : 0;
        addRight = (gx >= GridWidth) ? (gx - GridWidth + pad) : 0;
        addBottom = (gy < 0) ? (-gy + pad - 1) : 0;
        addTop = (gy >= GridHeight) ? (gy - GridHeight + pad) : 0;
    };

    int addLeft = 0, addRight = 0, addBottom = 0, addTop = 0;
    computeDelta(kDefaultPad, addLeft, addRight, addBottom, addTop);
    if (GridWidth + addLeft + addRight > kMaxGridDim || GridHeight + addBottom + addTop > kMaxGridDim)
    {
        computeDelta(1, addLeft, addRight, addBottom, addTop);
        if (GridWidth + addLeft + addRight > kMaxGridDim || GridHeight + addBottom + addTop > kMaxGridDim)
            return false;
    }

    const int oldW = GridWidth;
    const int oldH = GridHeight;
    const int newW = oldW + addLeft + addRight;
    const int newH = oldH + addBottom + addTop;
    const size_t total = static_cast<size_t>(newW * newH);

    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        TEArray<TileData> newTiles;
        newTiles.Resize(total);
        for (size_t i = 0; i < total; ++i)
            newTiles[i] = TileData{};

        for (int y = 0; y < oldH; ++y)
        {
            for (int x = 0; x < oldW; ++x)
            {
                const size_t oldIdx = static_cast<size_t>(y * oldW + x);
                if (oldIdx < m_Layers[l].Tiles.Num())
                {
                    newTiles[static_cast<size_t>((y + addBottom) * newW + (x + addLeft))] = m_Layers[l].Tiles[oldIdx];
                }
            }
        }

        m_Layers[l].Tiles = TEMove(newTiles);
    }

    GridWidth = newW;
    GridHeight = newH;
    outShiftX = addLeft;
    outShiftY = addBottom;

    if (addLeft != 0 || addBottom != 0)
    {
        Entity owner = GetOwnerEntity();
        if (EntityManager *em = owner.GetEntityManager())
        {
            if (auto *tc = em->GetComponent<TransformComponent>(owner.GetID()))
            {
                tc->Transform.Position.x -= static_cast<float>(addLeft) * TileSize.x;
                tc->Transform.Position.y -= static_cast<float>(addBottom) * TileSize.y;
            }
        }
    }

    m_CollidersDirty = true;
    return true;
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

    if (!AutoColliders || GridWidth <= 0 || GridHeight <= 0)
    {
        m_CollidersDirty = false;
        return;
    }

    TERef<TileSetAsset> tileSet = TileSetHandle != 0 ? AssetManager::GetAsset<TileSetAsset>(TileSetHandle) : nullptr;

    size_t total = static_cast<size_t>(GridWidth * GridHeight);
    TEArray<bool> solid;
    TEArray<bool> visited;
    solid.Resize(total);
    visited.Resize(total);
    for (size_t i = 0; i < total; ++i)
    {
        solid[i] = false;
        visited[i] = false;
    }

    // Combine solid cells across all collidable layers
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        const auto &layer = m_Layers[l];
        if (!layer.bIsCollidable)
            continue;

        for (int y = 0; y < GridHeight; ++y)
        {
            for (int x = 0; x < GridWidth; ++x)
            {
                TileData tile = GetTileOnLayer(l, x, y);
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
                    solid[static_cast<size_t>(y * GridWidth + x)] = true;
                }
            }
        }
    }

    // Greedy 2D rectangle merging
    int rectIdx = 0;
    for (int y = 0; y < GridHeight; ++y)
    {
        for (int x = 0; x < GridWidth; ++x)
        {
            size_t idx = static_cast<size_t>(y * GridWidth + x);
            if (!solid[idx] || visited[idx])
                continue;

            int w = 1;
            while (x + w < GridWidth)
            {
                size_t nextIdx = static_cast<size_t>(y * GridWidth + (x + w));
                if (!solid[nextIdx] || visited[nextIdx])
                    break;
                ++w;
            }

            int h = 1;
            bool canExpand = true;
            while (y + h < GridHeight && canExpand)
            {
                for (int dx = 0; dx < w; ++dx)
                {
                    size_t checkIdx = static_cast<size_t>((y + h) * GridWidth + (x + dx));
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
                    visited[static_cast<size_t>((y + dy) * GridWidth + (x + dx))] = true;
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
                tc->Transform.Position = TEVector((x + w * 0.5f) * TileSize.x, (y + h * 0.5f) * TileSize.y, 0.0f);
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

    m_CollidersDirty = false;
}

bool TilemapComponent::LoadFromTMX(const TEString &tmxFilePath)
{
    if (!TEFileSystem::Exists(tmxFilePath) || m_Layers.empty())
        return false;

    // Simple TMX CSV/plain parser
    return TEFileSystem::ForEachLine(tmxFilePath,
                                     [this](const TEString &line)
                                     {
                                         TEString trimmed = line.Trim();
                                         if (trimmed.StartsWith("data: "))
                                         {
                                             auto numbers = trimmed.Mid(6).Split(",");
                                             for (size_t i = 0; i < numbers.Num() && i < m_Layers[0].Tiles.Num(); ++i)
                                             {
                                                 int id = numbers[i].Trim().ToInt() - 1;
                                                 m_Layers[0].Tiles[i].TileID = id;
                                             }
                                         }
                                         return true;
                                     });
}

void TilemapComponent::OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel,
                                const TERef<Material> &material) const
{
    if (!renderer)
        return;

    // Draw grid wireframe bounds in editor
    float totalW = static_cast<float>(GridWidth) * TileSize.x;
    float totalH = static_cast<float>(GridHeight) * TileSize.y;
    TEVector2 gridCenter(totalW * 0.5f, totalH * 0.5f);
    TEVector4 centerWorld = worldModel * TEVector4(gridCenter.x, gridCenter.y, 0.0f, 1.0f);
    renderer->DrawRectOutline(TEVector2(centerWorld.x, centerWorld.y), TEVector2(totalW, totalH), 0.03f,
                              TEColor(0.3f, 0.7f, 1.0f, 0.55f));

    TERef<TileSetAsset> tileSet = TileSetHandle != 0 ? AssetManager::GetAsset<TileSetAsset>(TileSetHandle) : nullptr;
    TERef<Texture> atlasTex = (tileSet && tileSet->GetTextureAtlasHandle() != 0)
                                  ? AssetManager::GetAsset<Texture>(tileSet->GetTextureAtlasHandle())
                                  : nullptr;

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

    for (size_t idx = 0; idx < order.Num(); ++idx)
    {
        const auto &layer = m_Layers[order[idx]];
        if (!layer.bIsVisible)
            continue;

        TEColor layerTint(1.0f, 1.0f, 1.0f, layer.Opacity);

        for (int y = 0; y < GridHeight; ++y)
        {
            for (int x = 0; x < GridWidth; ++x)
            {
                TileData tile = GetTileOnLayer(order[idx], x, y);
                if (tile.TileID < 0)
                    continue;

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
    }
}

bool TilemapComponent::GetVisibleTileRange(const TEVector2 &worldMin, const TEVector2 &worldMax,
                                           const TEVector2 &tilemapOrigin, int &outMinX, int &outMinY, int &outMaxX,
                                           int &outMaxY) const
{
    if (GridWidth <= 0 || GridHeight <= 0 || TileSize.x <= 0.0f || TileSize.y <= 0.0f)
    {
        outMinX = outMinY = 0;
        outMaxX = outMaxY = -1;
        return false;
    }

    int minX = static_cast<int>(Floor((worldMin.x - tilemapOrigin.x) / TileSize.x));
    int minY = static_cast<int>(Floor((worldMin.y - tilemapOrigin.y) / TileSize.y));
    int maxX = static_cast<int>(Floor((worldMax.x - tilemapOrigin.x) / TileSize.x));
    int maxY = static_cast<int>(Floor((worldMax.y - tilemapOrigin.y) / TileSize.y));

    if (maxX < 0 || maxY < 0 || minX >= GridWidth || minY >= GridHeight)
    {
        outMinX = outMinY = 0;
        outMaxX = outMaxY = -1;
        return false;
    }

    outMinX = minX < 0 ? 0 : minX;
    outMinY = minY < 0 ? 0 : minY;
    outMaxX = maxX >= GridWidth ? GridWidth - 1 : maxX;
    outMaxY = maxY >= GridHeight ? GridHeight - 1 : maxY;
    return outMinX <= outMaxX && outMinY <= outMaxY;
}
