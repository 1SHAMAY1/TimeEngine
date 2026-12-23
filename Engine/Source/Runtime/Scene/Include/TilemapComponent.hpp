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

    TE_PROPERTY(int, GridWidth, "Grid Width", 32)
    TE_PROPERTY(int, GridHeight, "Grid Height", 32)
    TE_PROPERTY(TEVector2, TileSize, "Tile Size", TEVector2(32.0f, 32.0f))
    TE_PROPERTY(bool, AutoColliders, "Auto Colliders", true)
    TE_PROPERTY(AssetHandle, TileSetHandle, "TileSet Asset", 0)
    TE_PROPERTY(AssetHandle, MaterialHandle, "Material Asset", 0)

    TilemapComponent();
    virtual ~TilemapComponent() override = default;

    virtual void OnAttach() override;
    virtual void Tick(float deltaTime) override;

    // Multi-Layer Management
    size_t GetLayerCount() const { return m_Layers.Num(); }
    int AddLayer(const TEString &name, int zIndex = 0, bool collidable = true);
    void RemoveLayer(size_t layerIndex);
    void ClearLayers();
    void MoveLayer(size_t fromIndex, size_t toIndex);

    // Native Pipe-Separated ('|') Serialization
    void SerializeLayersToLines(TEArray<TEString> &outLines) const;
    bool DeserializeLayerLine(const TEString &line);
    void SetLayerVisibility(size_t layerIndex, bool visible);
    void SetLayerCollidable(size_t layerIndex, bool collidable);
    TilemapLayer *GetLayer(size_t layerIndex);
    const TilemapLayer *GetLayer(size_t layerIndex) const;

    // Single / Default Layer Accessors (Layer 0)
    void SetTile(int x, int y, int tileID, bool flipH = false, bool flipV = false, int rotationSteps = 0);
    TileData GetTile(int x, int y) const;
    void ClearTile(int x, int y);
    void ClearAll();

    // Multi-Layer Explicit Tile Operations
    void SetTileOnLayer(size_t layerIndex, int x, int y, int tileID, bool flipH = false, bool flipV = false,
                        int rotationSteps = 0);
    TileData GetTileOnLayer(size_t layerIndex, int x, int y) const;
    void ClearTileOnLayer(size_t layerIndex, int x, int y);

    // Advanced Painting & Editing Operations
    void FillRect(size_t layerIndex, int x0, int y0, int x1, int y1, int tileID);
    void FloodFill(size_t layerIndex, int startX, int startY, int newTileID);
    void PaintAutotile(size_t layerIndex, int x, int y, int terrainID, const class TileSetAsset *tileSet);
    void EraseAutotile(size_t layerIndex, int x, int y, int terrainID, const class TileSetAsset *tileSet);
    void StampProp(size_t layerIndex, int anchorX, int anchorY, int propID, const class TileSetAsset *tileSet);
    bool TileBelongsToTerrain(int tileID, int terrainID, const class TileSetAsset *tileSet) const;

    // Frustum / Viewport Culling Helper
    bool GetVisibleTileRange(const TEVector2 &worldMin, const TEVector2 &worldMax, const TEVector2 &tilemapOrigin,
                             int &outMinX, int &outMinY, int &outMaxX, int &outMaxY) const;

    // Coordinate Helpers
    bool WorldToGrid(const TEVector2 &worldPos, const TEMatrix4 &worldModel, int &outX, int &outY) const;
    TEVector2 GridToWorldCenter(int gx, int gy, const TEMatrix4 &worldModel) const;

    void Resize(int newWidth, int newHeight);
    void RebuildColliders();
    void MarkCollidersDirty() { m_CollidersDirty = true; }
    bool AreCollidersDirty() const { return m_CollidersDirty; }

    void SetTileSetHandle(AssetHandle handle) { TileSetHandle = handle; }
    AssetHandle GetTileSetHandle() const { return TileSetHandle; }

    const TEArray<TilemapLayer> &GetLayers() const { return m_Layers; }
    TEArray<TilemapLayer> &GetLayersMutable() { return m_Layers; }
    const TEArray<TileData> &GetTiles() const; // Compatibility with legacy single-layer callers

    // External Map Import
    bool LoadFromTMX(const TEString &tmxFilePath);

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TEArray<TilemapLayer> m_Layers;
    TEArray<EntityID> m_GeneratedColliderEntities;
    float m_AnimTime = 0.0f;
    bool m_CollidersDirty = false;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(TilemapComponent, "Tilemap Component")
TE_REGISTER_PROPERTY(TilemapComponent, int, GridWidth, "Grid Width")
TE_REGISTER_PROPERTY(TilemapComponent, int, GridHeight, "Grid Height")
TE_REGISTER_PROPERTY(TilemapComponent, TEVector2, TileSize, "Tile Size")
TE_REGISTER_PROPERTY(TilemapComponent, bool, AutoColliders, "Auto Colliders")
TE_REGISTER_PROPERTY(TilemapComponent, AssetHandle, TileSetHandle, "TileSet Asset")
TE_REGISTER_PROPERTY(TilemapComponent, AssetHandle, MaterialHandle, "Material Asset")
TE_REGISTER_PRESET(TilemapComponent, "Tilemap Layer", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<TilemapComponent>(id); })
#endif
