#pragma once

#include "Asset.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

struct TileData
{
    int TileID = -1; // -1 = empty
    bool FlipH = false;
    bool FlipV = false;
    int RotationSteps = 0; // 0=0 deg, 1=90 deg, 2=180 deg, 3=270 deg
};

struct TilemapLayer
{
    TEString Name = "Layer";
    int ZIndex = 0;
    float Opacity = 1.0f;
    bool bIsVisible = true;
    bool bIsCollidable = true;
    TEArray<TileData> Tiles;
};

class TE_API TilemapComponent : public TComponent
{
public:
    GENERATED_BODY(TilemapComponent)

    T_PROPERTY(int, GridWidth, "Grid Width", 32)
    T_PROPERTY(int, GridHeight, "Grid Height", 32)
    T_PROPERTY(TEVector2, TileSize, "Tile Size", TEVector2(32.0f, 32.0f))
    T_PROPERTY(bool, AutoColliders, "Auto Colliders", true)

    TilemapComponent();
    virtual ~TilemapComponent() override = default;

    virtual void OnAttach() override;

    // Multi-Layer Management
    size_t GetLayerCount() const { return m_Layers.Num(); }
    int AddLayer(const TEString &name, int zIndex = 0, bool collidable = true);
    void RemoveLayer(size_t layerIndex);
    TilemapLayer *GetLayer(size_t layerIndex);
    const TilemapLayer *GetLayer(size_t layerIndex) const;

    // Single / Default Layer Accessors (Layer 0)
    void SetTile(int x, int y, int tileID, bool flipH = false, bool flipV = false);
    TileData GetTile(int x, int y) const;
    void ClearTile(int x, int y);
    void ClearAll();

    // Multi-Layer Explicit Tile Operations
    void SetTileOnLayer(size_t layerIndex, int x, int y, int tileID, bool flipH = false, bool flipV = false);
    TileData GetTileOnLayer(size_t layerIndex, int x, int y) const;
    void ClearTileOnLayer(size_t layerIndex, int x, int y);

    // Advanced Painting & Editing Operations
    void FillRect(size_t layerIndex, int x0, int y0, int x1, int y1, int tileID);
    void FloodFill(size_t layerIndex, int startX, int startY, int newTileID);
    void PaintAutotile(size_t layerIndex, int x, int y, int terrainID, const class TileSetAsset *tileSet);

    void Resize(int newWidth, int newHeight);
    void RebuildColliders();

    void SetTileSetHandle(AssetHandle handle) { m_TileSetHandle = handle; }
    AssetHandle GetTileSetHandle() const { return m_TileSetHandle; }

    const TEArray<TilemapLayer> &GetLayers() const { return m_Layers; }
    const TEArray<TileData> &GetTiles() const; // Compatibility with legacy single-layer callers

    // External Map Import
    bool LoadFromTMX(const TEString &tmxFilePath);

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    AssetHandle m_TileSetHandle = 0;
    TEArray<TilemapLayer> m_Layers;
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(TilemapComponent, "Tilemap Component")
T_REGISTER_PROPERTY(TilemapComponent, int, GridWidth, "Grid Width")
T_REGISTER_PROPERTY(TilemapComponent, int, GridHeight, "Grid Height")
T_REGISTER_PROPERTY(TilemapComponent, TEVector2, TileSize, "Tile Size")
T_REGISTER_PROPERTY(TilemapComponent, bool, AutoColliders, "Auto Colliders")
T_REGISTER_PRESET(TilemapComponent, "Tilemap Layer", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<TilemapComponent>(id); })
#endif
