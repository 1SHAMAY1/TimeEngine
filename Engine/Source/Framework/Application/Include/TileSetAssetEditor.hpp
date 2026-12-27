#pragma once
#include "DataAssetEditor.hpp"
#include "TileSetAsset.hpp"
#include "Texture.hpp"

class TE_API TileSetAssetEditor : public DataAssetEditor
{
public:
    TileSetAssetEditor() = default;
    virtual ~TileSetAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "TileSetAsset"; }
    virtual TEString GetAssetCategory() const override { return "2D Art"; }
    virtual TEString GetAssetDescription() const override { return "2D TileSet & Tilemap Definition Editor"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "TileSetAsset: " + name + "\nTextureAtlas: \nGridSize: 32 32\n";
    }

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
    virtual bool DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const override;

private:
    void DrawAtlasPane(TileSetAsset *tileset, const TEString &assetPath);
    void DrawSelectMode(TileSetAsset *tileset, const TEString &assetPath);
    void DrawTileEditModal(TileSetAsset *tileset, const TEString &assetPath);
    void DrawPropsMode(TileSetAsset *tileset, const TEString &assetPath);
    void DrawTerrainsMode(TileSetAsset *tileset, const TEString &assetPath);

    TERef<Texture> ResolveAtlasTexture(AssetHandle handle) const;
    TEVector4 GetLiveTileUV(const TileSetAsset *tileset, const TileSetEntry &entry) const;
    void DrawTileThumbnail(const TileSetAsset *tileset, int32 tileID, const TEVector2 &size) const;

    TERef<Texture> m_CachedAtlasTexture;
    AssetHandle m_CachedAtlasHandle = NullAssetHandle;
    mutable TEMap<TEString, TERef<Texture>> m_ThumbnailCache;
    mutable uint64 m_ThumbnailRegistryGen = 0;
    int32 m_SelectedTileIndex = -1;
    TEArray<int32> m_MultiSelectedTileIndices;
    bool m_OpenTileEditModal = false;
    int32 m_DraggingVertexIndex = -1;
    float32 m_AnimPreviewTimer = 0.0f;

    int32 m_SelectedPropIndex = -1;
    int32 m_NewPropCellOffsetX = 0;
    int32 m_NewPropCellOffsetY = 0;

    int32 m_SelectedTerrainID = 0;
    bool m_Neighbors[8] = {false, false, false, false, false, false, false, false}; // NW, N, NE, W, E, SW, S, SE
};
