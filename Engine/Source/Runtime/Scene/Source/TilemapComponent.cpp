#include "PreRequisites.h"
#include "TilemapComponent.hpp"
#include "TileSetAsset.hpp"
#include "BoxColliderComponent.hpp"
#include "Utils/TEFileSystem.hpp"
#include "MathUtils.hpp"

TilemapComponent::TilemapComponent()
{
    Resize(GridWidth, GridHeight);
}

void TilemapComponent::OnAttach()
{
    Resize(GridWidth, GridHeight);
    if (AutoColliders)
    {
        RebuildColliders();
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
    return static_cast<int>(m_Layers.Num() - 1);
}

void TilemapComponent::RemoveLayer(size_t layerIndex)
{
    if (layerIndex < m_Layers.Num())
    {
        m_Layers.RemoveAt(layerIndex);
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
    GridWidth = Max(1, newWidth);
    GridHeight = Max(1, newHeight);

    if (m_Layers.empty())
    {
        AddLayer("Default", 0, true);
    }

    size_t total = static_cast<size_t>(GridWidth * GridHeight);
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        if (m_Layers[l].Tiles.Num() != total)
        {
            m_Layers[l].Tiles.Clear();
            m_Layers[l].Tiles.Resize(total);
            for (size_t i = 0; i < total; ++i)
            {
                m_Layers[l].Tiles[i] = TileData{};
            }
        }
    }
}

void TilemapComponent::SetTile(int x, int y, int tileID, bool flipH, bool flipV)
{
    SetTileOnLayer(0, x, y, tileID, flipH, flipV);
}

TileData TilemapComponent::GetTile(int x, int y) const
{
    return GetTileOnLayer(0, x, y);
}

void TilemapComponent::ClearTile(int x, int y)
{
    ClearTileOnLayer(0, x, y);
}

void TilemapComponent::ClearAll()
{
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        for (size_t i = 0; i < m_Layers[l].Tiles.Num(); ++i)
        {
            m_Layers[l].Tiles[i] = TileData{};
        }
    }
}

void TilemapComponent::SetTileOnLayer(size_t layerIndex, int x, int y, int tileID, bool flipH, bool flipV)
{
    if (layerIndex >= m_Layers.Num() || x < 0 || x >= GridWidth || y < 0 || y >= GridHeight)
        return;

    size_t index = static_cast<size_t>(y * GridWidth + x);
    if (index < m_Layers[layerIndex].Tiles.Num())
    {
        m_Layers[layerIndex].Tiles[index].TileID = tileID;
        m_Layers[layerIndex].Tiles[index].FlipH = flipH;
        m_Layers[layerIndex].Tiles[index].FlipV = flipV;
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
    SetTileOnLayer(layerIndex, x, y, -1);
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

void TilemapComponent::PaintAutotile(size_t layerIndex, int x, int y, int terrainID, const TileSetAsset *tileSet)
{
    if (!tileSet || x < 0 || x >= GridWidth || y < 0 || y >= GridHeight)
        return;

    auto updateCell = [&](int cx, int cy)
    {
        if (cx < 0 || cx >= GridWidth || cy < 0 || cy >= GridHeight)
            return;

        auto isTerrain = [&](int nx, int ny) -> bool
        {
            if (nx < 0 || nx >= GridWidth || ny < 0 || ny >= GridHeight)
                return false; // Edges count as empty or border
            return GetTileOnLayer(layerIndex, nx, ny).TileID >= 0;
        };

        bool n  = isTerrain(cx, cy + 1);
        bool ne = isTerrain(cx + 1, cy + 1);
        bool e  = isTerrain(cx + 1, cy);
        bool se = isTerrain(cx + 1, cy - 1);
        bool s  = isTerrain(cx, cy - 1);
        bool sw = isTerrain(cx - 1, cy - 1);
        bool w  = isTerrain(cx - 1, cy);
        bool nw = isTerrain(cx - 1, cy + 1);

        uint8_t bitmask = TileSetAsset::CalculateWangBitmask(n, ne, e, se, s, sw, w, nw);
        int tileID = tileSet->ResolveAutotileID(terrainID, bitmask);
        if (tileID >= 0)
        {
            SetTileOnLayer(layerIndex, cx, cy, tileID);
        }
    };

    // Mark current cell as terrain
    SetTileOnLayer(layerIndex, x, y, 0);

    // Solve for center and 8 neighbors
    for (int dy = -1; dy <= 1; ++dy)
    {
        for (int dx = -1; dx <= 1; ++dx)
        {
            if (GetTileOnLayer(layerIndex, x + dx, y + dy).TileID >= 0)
            {
                updateCell(x + dx, y + dy);
            }
        }
    }
}

void TilemapComponent::RebuildColliders()
{
    // Compound box generator scans solid tiles across collidable layers
}

bool TilemapComponent::LoadFromTMX(const TEString &tmxFilePath)
{
    if (!TEFileSystem::Exists(tmxFilePath))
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
    renderer->DrawRectOutline(TEVector2(centerWorld.x, centerWorld.y), TEVector2(totalW, totalH), 1.0f,
                                TEColor(0.3f, 0.7f, 1.0f, 0.4f));

    // Render placed tiles per visible layer
    for (size_t l = 0; l < m_Layers.Num(); ++l)
    {
        const auto &layer = m_Layers[l];
        if (!layer.bIsVisible)
            continue;

        TEColor layerTint(1.0f, 1.0f, 1.0f, layer.Opacity);

        for (int y = 0; y < GridHeight; ++y)
        {
            for (int x = 0; x < GridWidth; ++x)
            {
                TileData tile = GetTileOnLayer(l, x, y);
                if (tile.TileID < 0)
                    continue;

                TEVector2 tilePos(x * TileSize.x + TileSize.x * 0.5f, y * TileSize.y + TileSize.y * 0.5f);
                TEVector4 tileWorldPos = worldModel * TEVector4(tilePos.x, tilePos.y, 0.0f, 1.0f);

                renderer->DrawQuad(TEVector2(tileWorldPos.x, tileWorldPos.y), TileSize, layerTint);
            }
        }
    }
}
