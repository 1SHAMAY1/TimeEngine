#pragma once

#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"

enum class TileCollisionType : uint8
{
    None = 0,
    FullRect = 1,
    CustomPolygon = 2
};

struct TileSetEntry
{
    int32 TileID = 0;
    TEVector4 UVRect = {0.0f, 0.0f, 1.0f, 1.0f};
    bool IsCollidable = false;
    TileCollisionType CollisionType = TileCollisionType::FullRect;
    TEArray<TEVector2> CollisionPolygon; // Normalized [0, 1] tile-local vertices
    TEString Tag = "Ground";
};

struct TilePropCell
{
    int32 OffsetX = 0;
    int32 OffsetY = 0;
    int32 TileID = 0;
};

struct TilePropEntry
{
    int32 PropID = 0;
    TEString Name = "NewProp";
    TEArray<TilePropCell> Cells;
    TEVector2 Pivot = {0.5f, 1.0f};
    TEString Category = "Props";
    bool BlocksMovement = true;
};

// Animated Tile Sequence
struct AnimatedTileEntry
{
    int32 MasterTileID = 0;
    TEArray<int32> FrameTileIDs;
    float32 FrameRate = 8.0f;
};

// Wang 47-Tile Autotile Rule Set
struct TerrainAutotileRule
{
    int32 TerrainID = 0;
    TEString TerrainName = "Terrain";
    // Maps 8-neighbor bitmask (0..255) to TileID
    TEMap<uint8, int32> BitmaskToTileMap;
};

// Pure-data TileSet asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API TileSetAsset
{
    GENERATED_BODY(TileSetAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewTileSet";
    TE_PROPERTY(DisplayName = "Texture Atlas Handle")
    AssetHandle TextureAtlasHandle = NullAssetHandle;
    TE_PROPERTY(DisplayName = "Atlas Width")
    int32 AtlasWidth = 256;
    TE_PROPERTY(DisplayName = "Atlas Height")
    int32 AtlasHeight = 256;
    TE_PROPERTY(DisplayName = "Tile Width")
    int32 TileWidth = 32;
    TE_PROPERTY(DisplayName = "Tile Height")
    int32 TileHeight = 32;
    TE_PROPERTY(DisplayName = "Margin")
    int32 Margin = 0;
    TE_PROPERTY(DisplayName = "Spacing")
    int32 Spacing = 0;

    TEArray<TileSetEntry> Tiles;
    TEArray<TilePropEntry> Props;
    TEMap<int32, AnimatedTileEntry> AnimatedTiles;
    TEMap<int32, TerrainAutotileRule> TerrainRules;

    TileSetAsset() = default;
    explicit TileSetAsset(const TEString &name) : Name(name) {}

    const TEString &GetName() const { return Name; }
    void SetName(const TEString &name) { Name = name; }

    AssetHandle GetTextureAtlasHandle() const { return TextureAtlasHandle; }
    void SetTextureAtlasHandle(AssetHandle handle) { TextureAtlasHandle = handle; }

    const TEArray<TileSetEntry> &GetTiles() const { return Tiles; }
    TEArray<TileSetEntry> &GetTilesMutable() { return Tiles; }
    void AddTile(const TileSetEntry &entry) { Tiles.Add(entry); }
    void RemoveTile(int32 tileID);
    void ClearTiles() { Tiles.Clear(); }
    const TileSetEntry *FindTile(int32 tileID) const;

    int32 GetAtlasWidth() const { return AtlasWidth; }
    void SetAtlasWidth(int32 w) { AtlasWidth = w > 0 ? w : 1; }
    int32 GetAtlasHeight() const { return AtlasHeight; }
    void SetAtlasHeight(int32 h) { AtlasHeight = h > 0 ? h : 1; }
    int32 GetTileWidth() const { return TileWidth; }
    void SetTileWidth(int32 w) { TileWidth = w > 0 ? w : 1; }
    int32 GetTileHeight() const { return TileHeight; }
    void SetTileHeight(int32 h) { TileHeight = h > 0 ? h : 1; }
    int32 GetMargin() const { return Margin; }
    void SetMargin(int32 m) { Margin = m >= 0 ? m : 0; }
    int32 GetSpacing() const { return Spacing; }
    void SetSpacing(int32 s) { Spacing = s >= 0 ? s : 0; }

    const TEArray<TilePropEntry> &GetProps() const { return Props; }
    TEArray<TilePropEntry> &GetPropsMutable() { return Props; }
    void AddProp(const TilePropEntry &prop) { Props.Add(prop); }
    void RemoveProp(int32 propID);
    const TilePropEntry *FindProp(int32 propID) const;

    void AddAnimatedTile(const AnimatedTileEntry &animTile) { AnimatedTiles[animTile.MasterTileID] = animTile; }
    const AnimatedTileEntry *FindAnimatedTile(int32 masterTileID) const { return AnimatedTiles.Find(masterTileID); }
    TEMap<int32, AnimatedTileEntry> &GetAnimatedTilesMutable() { return AnimatedTiles; }
    const TEMap<int32, AnimatedTileEntry> &GetAnimatedTiles() const { return AnimatedTiles; }

    void RegisterTerrainRule(const TerrainAutotileRule &rule) { TerrainRules[rule.TerrainID] = rule; }
    const TerrainAutotileRule *FindTerrainRule(int32 terrainID) const { return TerrainRules.Find(terrainID); }
    TEMap<int32, TerrainAutotileRule> &GetTerrainRulesMutable() { return TerrainRules; }
    const TEMap<int32, TerrainAutotileRule> &GetTerrainRules() const { return TerrainRules; }

    // Canonical Wang 47-Tile Bitmask Solver Helper
    static uint8 CalculateWangBitmask(bool n, bool ne, bool e, bool se, bool s, bool sw, bool w, bool nw);
    int32 ResolveAutotileID(int32 terrainID, uint8 bitmask) const;

    static bool LoadFromFile(TileSetAsset &outAsset, const TEString &path);
    static bool SaveToFile(const TileSetAsset &asset, const TEString &path);
};
