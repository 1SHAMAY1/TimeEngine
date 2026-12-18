#pragma once
#include "AssetEditor.hpp"
#include "TileSetAsset.hpp"
#include "Texture.hpp"

class TE_API TileSetAssetEditor : public AssetEditor
{
public:
    TileSetAssetEditor() = default;
    virtual ~TileSetAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "TileSet"; }
    virtual TEString GetAssetExtension() const override { return ".tetileset"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tetileset"}; }
    virtual TEString GetAssetCategory() const override { return "2D Art"; }
    virtual TEString GetAssetDescription() const override { return "2D TileSet & Tilemap Definition Editor"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "TileSet: " + name + "\nTextureAtlas: \nGridSize: 32 32\n";
    }

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    void DrawAtlasPane(const TERef<TileSetAsset> &tileset, const TEString &assetPath);
    void DrawSelectMode(const TERef<TileSetAsset> &tileset, const TEString &assetPath);
    void DrawTileEditModal(const TERef<TileSetAsset> &tileset, const TEString &assetPath);
    void DrawPropsMode(const TERef<TileSetAsset> &tileset, const TEString &assetPath);
    void DrawTerrainsMode(const TERef<TileSetAsset> &tileset, const TEString &assetPath);

    TEVector4 GetLiveTileUV(const TERef<TileSetAsset> &tileset, const TileSetEntry &entry) const;
    void DrawTileThumbnail(const TERef<TileSetAsset> &tileset, int tileID, const TEVector2 &size) const;

    TERef<Texture> m_CachedAtlasTexture;
    int m_SelectedTileIndex = -1;
    TEArray<int> m_MultiSelectedTileIndices;
    bool m_OpenTileEditModal = false;
    int m_DraggingVertexIndex = -1;
    float m_AnimPreviewTimer = 0.0f;

    int m_SelectedPropIndex = -1;
    int m_NewPropCellOffsetX = 0;
    int m_NewPropCellOffsetY = 0;

    int m_SelectedTerrainID = 0;
    bool m_Neighbors[8] = {false, false, false, false, false, false, false, false}; // NW, N, NE, W, E, SW, S, SE
};
