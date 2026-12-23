#pragma once

#include "Asset.hpp"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"

enum class TileCollisionType : uint8_t
{
    None = 0,
    FullRect = 1,
    CustomPolygon = 2
};

struct TileSetEntry
{
    int TileID = 0;
    TEVector4 UVRect = {0.0f, 0.0f, 1.0f, 1.0f};
    bool IsCollidable = false;
    TileCollisionType CollisionType = TileCollisionType::FullRect;
    TEArray<TEVector2> CollisionPolygon; // Normalized [0, 1] tile-local vertices
    TEString Tag = "Ground";
};

struct TilePropCell
{
    int OffsetX = 0;
    int OffsetY = 0;
    int TileID = 0;
};

struct TilePropEntry
{
    int PropID = 0;
    TEString Name = "NewProp";
    TEArray<TilePropCell> Cells;
    TEVector2 Pivot = {0.5f, 1.0f};
    TEString Category = "Props";
    bool BlocksMovement = true;
};

// Animated Tile Sequence
struct AnimatedTileEntry
{
    int MasterTileID = 0;
    TEArray<int> FrameTileIDs;
    float FrameRate = 8.0f;
};

// Wang 47-Tile Autotile Rule Set
struct TerrainAutotileRule
{
    int TerrainID = 0;
    TEString TerrainName = "Terrain";
    // Maps 8-neighbor bitmask (0..255) to TileID
    TEMap<uint8_t, int> BitmaskToTileMap;
};

TE_CLASS()
class TE_API TileSetAsset : public Asset
{
public:
    GENERATED_BODY(TileSetAsset)

    TileSetAsset();
    TileSetAsset(const TEString &name);
    virtual ~TileSetAsset() override = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".tetileset"; }
    virtual TEString GetDefaultIconPath() const override { return "Resources/Editor/Icons/Assets/2D/TileSetIcon.png"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path);
    virtual void OnContentBrowserCreate(const TEString &path) override;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    AssetHandle GetTextureAtlasHandle() const { return m_TextureAtlasHandle; }
    void SetTextureAtlasHandle(AssetHandle handle) { m_TextureAtlasHandle = handle; }

    const TEArray<TileSetEntry> &GetTiles() const { return m_Tiles; }
    TEArray<TileSetEntry> &GetTilesMutable() { return m_Tiles; }
    void AddTile(const TileSetEntry &entry) { m_Tiles.Add(entry); }
    void RemoveTile(int tileID);
    void ClearTiles() { m_Tiles.Clear(); }
    const TileSetEntry *FindTile(int tileID) const;

    // Grid Slicing & Atlas Metadata
    int GetAtlasWidth() const { return m_AtlasWidth; }
    void SetAtlasWidth(int w) { m_AtlasWidth = w > 0 ? w : 1; }
    int GetAtlasHeight() const { return m_AtlasHeight; }
    void SetAtlasHeight(int h) { m_AtlasHeight = h > 0 ? h : 1; }
    int GetTileWidth() const { return m_TileWidth; }
    void SetTileWidth(int w) { m_TileWidth = w > 0 ? w : 1; }
    int GetTileHeight() const { return m_TileHeight; }
    void SetTileHeight(int h) { m_TileHeight = h > 0 ? h : 1; }
    int GetMargin() const { return m_Margin; }
    void SetMargin(int m) { m_Margin = m >= 0 ? m : 0; }
    int GetSpacing() const { return m_Spacing; }
    void SetSpacing(int s) { m_Spacing = s >= 0 ? s : 0; }

    // Props Registry (Single & Multi-Tile Props)
    const TEArray<TilePropEntry> &GetProps() const { return m_Props; }
    TEArray<TilePropEntry> &GetPropsMutable() { return m_Props; }
    void AddProp(const TilePropEntry &prop) { m_Props.Add(prop); }
    void RemoveProp(int propID);
    const TilePropEntry *FindProp(int propID) const;

    // Animated Tiles
    void AddAnimatedTile(const AnimatedTileEntry &animTile) { m_AnimatedTiles[animTile.MasterTileID] = animTile; }
    const AnimatedTileEntry *FindAnimatedTile(int masterTileID) const { return m_AnimatedTiles.Find(masterTileID); }
    TEMap<int, AnimatedTileEntry> &GetAnimatedTilesMutable() { return m_AnimatedTiles; }
    const TEMap<int, AnimatedTileEntry> &GetAnimatedTiles() const { return m_AnimatedTiles; }

    // Autotiling / Terrain Rules
    void RegisterTerrainRule(const TerrainAutotileRule &rule) { m_TerrainRules[rule.TerrainID] = rule; }
    const TerrainAutotileRule *FindTerrainRule(int terrainID) const { return m_TerrainRules.Find(terrainID); }
    TEMap<int, TerrainAutotileRule> &GetTerrainRulesMutable() { return m_TerrainRules; }
    const TEMap<int, TerrainAutotileRule> &GetTerrainRules() const { return m_TerrainRules; }
    
    // Canonical Wang 47-Tile Bitmask Solver Helper
    static uint8_t CalculateWangBitmask(bool n, bool ne, bool e, bool se, bool s, bool sw, bool w, bool nw);
    int ResolveAutotileID(int terrainID, uint8_t bitmask) const;

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewTileSet";
    TEString m_AssetTypeName = "TileSetAsset";
    TEString m_Description = "TimeEngine 2D TileSet Asset";

    AssetHandle m_TextureAtlasHandle = 0;
    int m_AtlasWidth = 256;
    int m_AtlasHeight = 256;
    int m_TileWidth = 32;
    int m_TileHeight = 32;
    int m_Margin = 0;
    int m_Spacing = 0;
    TEArray<TileSetEntry> m_Tiles;
    TEArray<TilePropEntry> m_Props;
    TEMap<int, AnimatedTileEntry> m_AnimatedTiles;
    TEMap<int, TerrainAutotileRule> m_TerrainRules;
};
