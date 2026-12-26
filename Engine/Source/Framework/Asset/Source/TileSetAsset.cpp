#include "PreRequisites.h"
#include "TileSetAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"

bool TileSetAsset::LoadFromFile(TileSetAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    outAsset.TextureAtlasHandle = NullAssetHandle;
    outAsset.Tiles.Clear();
    outAsset.Props.Clear();
    outAsset.AnimatedTiles.Clear();
    outAsset.TerrainRules.Clear();

    return TEFileSystem::ForEachLine(
        path,
        [&outAsset](const TEString &line)
        {
            TEString trimmed = line.Trim();
            if (trimmed.empty() || trimmed.StartsWith("#"))
                return true;

            if (trimmed.StartsWith("TileSetAsset: "))
            {
                TEString parsedName = trimmed.Mid(14).Trim();
                if (!parsedName.empty())
                    outAsset.Name = parsedName;
            }
            else if (trimmed.StartsWith("TileSet: "))
            {
                TEString parsedName = trimmed.Mid(9).Trim();
                if (!parsedName.empty())
                    outAsset.Name = parsedName;
            }
            else if (trimmed.StartsWith("Texture: ") || trimmed.StartsWith("TextureAtlas: "))
            {
                size_t prefixLen = trimmed.StartsWith("Texture: ") ? 9 : 14;
                TEString texPath = trimmed.Mid(prefixLen).Trim();
                if (!texPath.empty())
                {
                    AssetHandle texHandle = AssetManager::LoadAsset(texPath);
                    if (texHandle != 0)
                        outAsset.TextureAtlasHandle = texHandle;
                }
            }
            else if (trimmed.StartsWith("Atlas: "))
            {
                AssetHandle parsed = TECast<AssetHandle>(trimmed.Mid(7).Trim().ToInt64());
                if (parsed != 0)
                    outAsset.TextureAtlasHandle = parsed;
            }
            else if (trimmed.StartsWith("GridSize: "))
            {
                auto parts = trimmed.Mid(10).Split(" ");
                if (parts.Num() >= 2)
                {
                    outAsset.TileWidth = parts[0].ToInt();
                    outAsset.TileHeight = parts[1].ToInt();
                }
            }
            else if (trimmed.StartsWith("AtlasSize: "))
            {
                auto parts = trimmed.Mid(11).Split(" ");
                if (parts.Num() >= 2)
                {
                    outAsset.AtlasWidth = parts[0].ToInt();
                    outAsset.AtlasHeight = parts[1].ToInt();
                }
            }
            else if (trimmed.StartsWith("Grid: "))
            {
                auto parts = trimmed.Mid(6).Split(" ");
                if (parts.Num() >= 4)
                {
                    outAsset.TileWidth = parts[0].ToInt();
                    outAsset.TileHeight = parts[1].ToInt();
                    outAsset.Margin = parts[2].ToInt();
                    outAsset.Spacing = parts[3].ToInt();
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
                        entry.CollisionType = TECast<TileCollisionType>(parts[7].ToInt());
                    outAsset.Tiles.Add(entry);
                }
            }
            else if (trimmed.StartsWith("TilePoly: "))
            {
                auto parts = trimmed.Mid(10).Split(" ");
                if (parts.Num() >= 3)
                {
                    int32 tid = parts[0].ToInt();
                    for (size_t i = 0; i < outAsset.Tiles.Num(); ++i)
                    {
                        if (outAsset.Tiles[i].TileID == tid)
                        {
                            outAsset.Tiles[i].CollisionPolygon.Clear();
                            for (size_t p = 1; p + 1 < parts.Num(); p += 2)
                            {
                                outAsset.Tiles[i].CollisionPolygon.Add(
                                    TEVector2(parts[p].ToFloat(), parts[p + 1].ToFloat()));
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
                    outAsset.Props.Add(prop);
                }
            }
            else if (trimmed.StartsWith("PropCell: "))
            {
                auto parts = trimmed.Mid(10).Split(" ");
                if (parts.Num() >= 4)
                {
                    int32 pid = parts[0].ToInt();
                    for (size_t i = 0; i < outAsset.Props.Num(); ++i)
                    {
                        if (outAsset.Props[i].PropID == pid)
                        {
                            TilePropCell cell;
                            cell.OffsetX = parts[1].ToInt();
                            cell.OffsetY = parts[2].ToInt();
                            cell.TileID = parts[3].ToInt();
                            outAsset.Props[i].Cells.Add(cell);
                            break;
                        }
                    }
                }
            }
            return true;
        });
}

bool TileSetAsset::SaveToFile(const TileSetAsset &asset, const TEString &path)
{
    TEString content = "TileSetAsset: " + (asset.Name.IsEmpty() ? path.GetStem() : asset.Name) + "\n";
    content += "Atlas: " + TEString::FromInt64(TECast<int64>(asset.TextureAtlasHandle)) + "\n";
    content += "AtlasSize: " + TEString::FromInt(asset.AtlasWidth) + " " + TEString::FromInt(asset.AtlasHeight) + "\n";
    content += "Grid: " + TEString::FromInt(asset.TileWidth) + " " + TEString::FromInt(asset.TileHeight) + " " +
               TEString::FromInt(asset.Margin) + " " + TEString::FromInt(asset.Spacing) + "\n";
    for (size_t i = 0; i < asset.Tiles.Num(); ++i)
    {
        const auto &t = asset.Tiles[i];
        content += "Tile: " + TEString::FromInt(t.TileID) + " " + TEString::FromFloat(t.UVRect.x) + " " +
                   TEString::FromFloat(t.UVRect.y) + " " + TEString::FromFloat(t.UVRect.z) + " " +
                   TEString::FromFloat(t.UVRect.w) + " " + (t.IsCollidable ? "1" : "0") + " " + t.Tag + " " +
                   TEString::FromInt(TECast<int32>(t.CollisionType)) + "\n";

        if (t.CollisionPolygon.Num() > 0)
        {
            content += "TilePoly: " + TEString::FromInt(t.TileID);
            for (size_t p = 0; p < t.CollisionPolygon.Num(); ++p)
            {
                content += " " + TEString::FromFloat(t.CollisionPolygon[p].x) + " " +
                           TEString::FromFloat(t.CollisionPolygon[p].y);
            }
            content += "\n";
        }
    }
    for (size_t i = 0; i < asset.Props.Num(); ++i)
    {
        const auto &p = asset.Props[i];
        content += "Prop: " + TEString::FromInt(p.PropID) + " " + TEString::FromFloat(p.Pivot.x) + " " +
                   TEString::FromFloat(p.Pivot.y) + " " + (p.BlocksMovement ? "1" : "0") + " " + p.Category + " " +
                   p.Name + "\n";
        for (size_t c = 0; c < p.Cells.Num(); ++c)
        {
            content += "PropCell: " + TEString::FromInt(p.PropID) + " " + TEString::FromInt(p.Cells[c].OffsetX) + " " +
                       TEString::FromInt(p.Cells[c].OffsetY) + " " + TEString::FromInt(p.Cells[c].TileID) + "\n";
        }
    }
    return TEFileSystem::WriteAllText(path, content);
}

void TileSetAsset::RemoveProp(int32 propID)
{
    for (size_t i = 0; i < Props.Num(); ++i)
    {
        if (Props[i].PropID == propID)
        {
            Props.RemoveAt(i);
            return;
        }
    }
}

const TilePropEntry *TileSetAsset::FindProp(int32 propID) const
{
    for (size_t i = 0; i < Props.Num(); ++i)
    {
        if (Props[i].PropID == propID)
            return &Props[i];
    }
    return nullptr;
}

void TileSetAsset::RemoveTile(int32 tileID)
{
    for (size_t i = 0; i < Tiles.Num(); ++i)
    {
        if (Tiles[i].TileID == tileID)
        {
            Tiles.RemoveAt(i);
            return;
        }
    }
}

const TileSetEntry *TileSetAsset::FindTile(int32 tileID) const
{
    for (size_t i = 0; i < Tiles.Num(); ++i)
    {
        if (Tiles[i].TileID == tileID)
            return &Tiles[i];
    }
    return nullptr;
}

uint8 TileSetAsset::CalculateWangBitmask(bool n, bool ne, bool e, bool se, bool s, bool sw, bool w, bool nw)
{
    uint8 mask = 0;
    if (n)
        mask |= (1 << 0);
    if (e)
        mask |= (1 << 2);
    if (s)
        mask |= (1 << 4);
    if (w)
        mask |= (1 << 6);

    if (ne && n && e)
        mask |= (1 << 1);
    if (se && s && e)
        mask |= (1 << 3);
    if (sw && s && w)
        mask |= (1 << 5);
    if (nw && n && w)
        mask |= (1 << 7);

    return mask;
}

int32 TileSetAsset::ResolveAutotileID(int32 terrainID, uint8 bitmask) const
{
    const auto *rule = FindTerrainRule(terrainID);
    if (!rule)
        return -1;

    const auto *tileID = rule->BitmaskToTileMap.Find(bitmask);
    if (tileID)
        return *tileID;

    uint8 cardinalOnly = bitmask & 0x55; // 01010101 (N, E, S, W)
    const auto *fallbackTileID = rule->BitmaskToTileMap.Find(cardinalOnly);
    if (fallbackTileID)
        return *fallbackTileID;

    return -1;
}

static AssetTypeDescriptor MakeTileSetAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "TileSetAsset";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<TileSetAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/2D/TileSetIcon.png";
    desc.DefaultHoverDescription = "TimeEngine 2D TileSet Asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<TileSetAsset>(h);
        if (!data)
            data = w.AddData<TileSetAsset>(h);
        return data && TileSetAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<TileSetAsset>(h);
        return data && TileSetAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<TileSetAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<TileSetAsset>(dst);
        if (!dstData)
            dstData = w.AddData<TileSetAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<TileSetAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewTileSet" : name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        TEString baseName = "NewTileSet";
        TEString finalPath = path / (baseName + ".teasset");
        int32 counter = 1;
        while (TEFileSystem::Exists(finalPath))
        {
            finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
        }
        TileSetAsset tileSet(finalPath.GetStem());
        TileSetAsset::SaveToFile(tileSet, finalPath);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(TileSetAsset, MakeTileSetAssetDescriptor())
