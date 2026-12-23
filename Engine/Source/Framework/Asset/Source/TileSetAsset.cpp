#include "PreRequisites.h"
#include "TileSetAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(TileSetAsset);

TileSetAsset::TileSetAsset() {}

TileSetAsset::TileSetAsset(const TEString &name) : m_Name(name) {}

TERef<Asset> TileSetAsset::Clone() const
{
    auto clone = CreateRef<TileSetAsset>(m_Name);
    clone->m_Handle = m_Handle;
    clone->m_TextureAtlasHandle = m_TextureAtlasHandle;
    clone->m_AtlasWidth = m_AtlasWidth;
    clone->m_AtlasHeight = m_AtlasHeight;
    clone->m_TileWidth = m_TileWidth;
    clone->m_TileHeight = m_TileHeight;
    clone->m_Margin = m_Margin;
    clone->m_Spacing = m_Spacing;
    clone->m_Tiles = m_Tiles;
    clone->m_Props = m_Props;
    clone->m_AnimatedTiles = m_AnimatedTiles;
    clone->m_TerrainRules = m_TerrainRules;
    return clone;
}

bool TileSetAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    m_Handle = AssetRegistry::RegisterPath(path);
    m_Tiles.Clear();
    m_Props.Clear();
    m_AnimatedTiles.Clear();
    m_TerrainRules.Clear();

    return TEFileSystem::ForEachLine(path,
                                     [this](const TEString &line)
                                     {
                                         TEString trimmed = line.Trim();
                                         if (trimmed.empty() || trimmed.StartsWith("#"))
                                             return true;

                                         if (trimmed.StartsWith("Atlas: "))
                                         {
                                             m_TextureAtlasHandle =
                                                 static_cast<AssetHandle>(trimmed.Mid(7).Trim().ToInt64());
                                         }
                                         else if (trimmed.StartsWith("AtlasSize: "))
                                         {
                                             auto parts = trimmed.Mid(11).Split(" ");
                                             if (parts.Num() >= 2)
                                             {
                                                 m_AtlasWidth = parts[0].ToInt();
                                                 m_AtlasHeight = parts[1].ToInt();
                                             }
                                         }
                                         else if (trimmed.StartsWith("Grid: "))
                                         {
                                             auto parts = trimmed.Mid(6).Split(" ");
                                             if (parts.Num() >= 4)
                                             {
                                                 m_TileWidth = parts[0].ToInt();
                                                 m_TileHeight = parts[1].ToInt();
                                                 m_Margin = parts[2].ToInt();
                                                 m_Spacing = parts[3].ToInt();
                                             }
                                         }
                                         else if (trimmed.StartsWith("Tile: "))
                                         {
                                             TEString content = trimmed.Mid(6);
                                             auto parts = content.Split(" ");
                                             if (parts.Num() >= 6)
                                             {
                                                 TileSetEntry entry;
                                                 entry.TileID = parts[0].ToInt();
                                                 entry.UVRect.x = parts[1].ToFloat();
                                                 entry.UVRect.y = parts[2].ToFloat();
                                                 entry.UVRect.z = parts[3].ToFloat();
                                                 entry.UVRect.w = parts[4].ToFloat();
                                                 entry.IsCollidable = (parts[5].ToInt() != 0);
                                                 if (parts.Num() > 6)
                                                     entry.Tag = parts[6];
                                                 if (parts.Num() > 7)
                                                     entry.CollisionType = static_cast<TileCollisionType>(parts[7].ToInt());
                                                 m_Tiles.Add(entry);
                                             }
                                         }
                                         else if (trimmed.StartsWith("TilePoly: "))
                                         {
                                             auto parts = trimmed.Mid(10).Split(" ");
                                             if (parts.Num() >= 3)
                                             {
                                                 int tid = parts[0].ToInt();
                                                 for (size_t i = 0; i < m_Tiles.Num(); ++i)
                                                 {
                                                     if (m_Tiles[i].TileID == tid)
                                                     {
                                                         m_Tiles[i].CollisionPolygon.Clear();
                                                         for (size_t p = 1; p + 1 < parts.Num(); p += 2)
                                                         {
                                                             m_Tiles[i].CollisionPolygon.Add(TEVector2(parts[p].ToFloat(), parts[p + 1].ToFloat()));
                                                         }
                                                         break;
                                                     }
                                                 }
                                             }
                                         }
                                         else if (trimmed.StartsWith("Prop: "))
                                         {
                                             auto parts = trimmed.Mid(6).Split(" ");
                                             if (parts.Num() >= 6)
                                             {
                                                 TilePropEntry prop;
                                                 prop.PropID = parts[0].ToInt();
                                                 prop.Pivot.x = parts[1].ToFloat();
                                                 prop.Pivot.y = parts[2].ToFloat();
                                                 prop.BlocksMovement = (parts[3].ToInt() != 0);
                                                 prop.Category = parts[4];
                                                 prop.Name = parts[5];
                                                 m_Props.Add(prop);
                                             }
                                         }
                                         else if (trimmed.StartsWith("PropCell: "))
                                         {
                                             auto parts = trimmed.Mid(10).Split(" ");
                                             if (parts.Num() >= 4)
                                             {
                                                 int pid = parts[0].ToInt();
                                                 for (size_t i = 0; i < m_Props.Num(); ++i)
                                                 {
                                                     if (m_Props[i].PropID == pid)
                                                     {
                                                         TilePropCell cell;
                                                         cell.OffsetX = parts[1].ToInt();
                                                         cell.OffsetY = parts[2].ToInt();
                                                         cell.TileID = parts[3].ToInt();
                                                         m_Props[i].Cells.Add(cell);
                                                         break;
                                                     }
                                                 }
                                             }
                                         }
                                         return true;
                                     });
}

bool TileSetAsset::SaveToFile(const TEString &path)
{
    TEString content = "# TimeEngine TileSet Asset\n";
    content += "Atlas: " + TEString::FromInt64(static_cast<int64_t>(m_TextureAtlasHandle)) + "\n";
    content += "AtlasSize: " + TEString::FromInt(m_AtlasWidth) + " " + TEString::FromInt(m_AtlasHeight) + "\n";
    content += "Grid: " + TEString::FromInt(m_TileWidth) + " " +
               TEString::FromInt(m_TileHeight) + " " +
               TEString::FromInt(m_Margin) + " " +
               TEString::FromInt(m_Spacing) + "\n";
    for (size_t i = 0; i < m_Tiles.Num(); ++i)
    {
        const auto &t = m_Tiles[i];
        content += "Tile: " + TEString::FromInt(t.TileID) + " " +
                   TEString::FromFloat(t.UVRect.x) + " " +
                   TEString::FromFloat(t.UVRect.y) + " " +
                   TEString::FromFloat(t.UVRect.z) + " " +
                   TEString::FromFloat(t.UVRect.w) + " " +
                   (t.IsCollidable ? "1" : "0") + " " +
                   t.Tag + " " +
                   TEString::FromInt(static_cast<int>(t.CollisionType)) + "\n";

        if (t.CollisionPolygon.Num() > 0)
        {
            content += "TilePoly: " + TEString::FromInt(t.TileID);
            for (size_t p = 0; p < t.CollisionPolygon.Num(); ++p)
            {
                content += " " + TEString::FromFloat(t.CollisionPolygon[p].x) +
                           " " + TEString::FromFloat(t.CollisionPolygon[p].y);
            }
            content += "\n";
        }
    }
    for (size_t i = 0; i < m_Props.Num(); ++i)
    {
        const auto &p = m_Props[i];
        content += "Prop: " + TEString::FromInt(p.PropID) + " " +
                   TEString::FromFloat(p.Pivot.x) + " " +
                   TEString::FromFloat(p.Pivot.y) + " " +
                   (p.BlocksMovement ? "1" : "0") + " " +
                   p.Category + " " +
                   p.Name + "\n";
        for (size_t c = 0; c < p.Cells.Num(); ++c)
        {
            content += "PropCell: " + TEString::FromInt(p.PropID) + " " +
                       TEString::FromInt(p.Cells[c].OffsetX) + " " +
                       TEString::FromInt(p.Cells[c].OffsetY) + " " +
                       TEString::FromInt(p.Cells[c].TileID) + "\n";
        }
    }
    return TEFileSystem::WriteAllText(path, content);
}

void TileSetAsset::OnContentBrowserCreate(const TEString &path)
{
    TEString baseName = "NewTileSet";
    TEString finalPath = path / (baseName + ".tetileset");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".tetileset");
    }

    SaveToFile(finalPath);
}

void TileSetAsset::RemoveProp(int propID)
{
    for (size_t i = 0; i < m_Props.Num(); ++i)
    {
        if (m_Props[i].PropID == propID)
        {
            m_Props.RemoveAt(i);
            return;
        }
    }
}

const TilePropEntry *TileSetAsset::FindProp(int propID) const
{
    for (size_t i = 0; i < m_Props.Num(); ++i)
    {
        if (m_Props[i].PropID == propID)
            return &m_Props[i];
    }
    return nullptr;
}

void TileSetAsset::RemoveTile(int tileID)
{
    for (size_t i = 0; i < m_Tiles.Num(); ++i)
    {
        if (m_Tiles[i].TileID == tileID)
        {
            m_Tiles.RemoveAt(i);
            return;
        }
    }
}

const TileSetEntry *TileSetAsset::FindTile(int tileID) const
{
    for (size_t i = 0; i < m_Tiles.Num(); ++i)
    {
        if (m_Tiles[i].TileID == tileID)
            return &m_Tiles[i];
    }
    return nullptr;
}

uint8_t TileSetAsset::CalculateWangBitmask(bool n, bool ne, bool e, bool se, bool s, bool sw, bool w, bool nw)
{
    // 8-neighbor bitmask:
    // North = bit 0 (1)
    // NorthEast = bit 1 (2) [only if n && e]
    // East = bit 2 (4)
    // SouthEast = bit 3 (8) [only if s && e]
    // South = bit 4 (16)
    // SouthWest = bit 5 (32) [only if s && w]
    // West = bit 6 (64)
    // NorthWest = bit 7 (128) [only if n && w]

    uint8_t mask = 0;
    if (n) mask |= (1 << 0);
    if (e) mask |= (1 << 2);
    if (s) mask |= (1 << 4);
    if (w) mask |= (1 << 6);

    // Corner constraints (only active if adjacent cardinal neighbors are present)
    if (ne && n && e) mask |= (1 << 1);
    if (se && s && e) mask |= (1 << 3);
    if (sw && s && w) mask |= (1 << 5);
    if (nw && n && w) mask |= (1 << 7);

    return mask;
}

int TileSetAsset::ResolveAutotileID(int terrainID, uint8_t bitmask) const
{
    const auto *rule = FindTerrainRule(terrainID);
    if (!rule)
        return -1;

    const auto *tileID = rule->BitmaskToTileMap.Find(bitmask);
    if (tileID)
        return *tileID;

    // Fallback: Strip corner bits and check cardinal-only mask
    uint8_t cardinalOnly = bitmask & 0x55; // 01010101 (N, E, S, W)
    const auto *fallbackTileID = rule->BitmaskToTileMap.Find(cardinalOnly);
    if (fallbackTileID)
        return *fallbackTileID;

    return -1;
}
