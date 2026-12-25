#pragma once

#include "Asset.hpp"
#include "ComponentRegistry.hpp"
#include "InstancingTypes.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "EngineTypes/TEString.hpp"

static constexpr int kTilemapChunkSize = 16;
static constexpr int kTilemapChunkArea = kTilemapChunkSize * kTilemapChunkSize;

struct TileData
{
    int TileID = -1; // -1 = empty
    bool FlipH = false;
    bool FlipV = false;
    int RotationSteps = 0; // 0=0 deg, 1=90 deg, 2=180 deg, 3=270 deg
};

struct TileChunk
{
    TEFixedArray<TileData, kTilemapChunkArea> Tiles;
    uint16_t NonEmptyCount = 0;

    // Cached GPU-ready 2D instance list (rebuilt only when tiles/opacity/animation change)
    mutable TEArray<QuadInstanceData2D> CachedInstances;
    mutable bool bRenderDirty = true;
    mutable bool bHasAnimatedTiles = false;
    mutable float CachedOpacity = -1.0f;

    TileChunk()
    {
        for (size_t i = 0; i < static_cast<size_t>(kTilemapChunkArea); ++i)
        {
            Tiles[i] = TileData{};
        }
    }
};

struct TilemapLayer
{
    TEString Name = "Layer";
    int ZIndex = 0;
    float Opacity = 1.0f;
    bool bIsVisible = true;
    bool bIsCollidable = true;
    TEMap<int64_t, TileChunk> Chunks;
};

TE_CLASS(Component, DisplayName = "Tilemap Component")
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

    // Sparse Chunk Coordinate Helpers
    static int FloorDivChunk(int coord)
    {
        return (coord >= 0) ? (coord / kTilemapChunkSize)
                            : -(((-coord) + kTilemapChunkSize - 1) / kTilemapChunkSize);
    }
    static int FloorModChunk(int coord)
    {
        int r = coord % kTilemapChunkSize;
        return (r < 0) ? (r + kTilemapChunkSize) : r;
    }
    static int64_t PackChunkKey(int32_t cx, int32_t cy)
    {
        return static_cast<int64_t>((static_cast<uint64_t>(static_cast<uint32_t>(cx)) << 32) |
                                    static_cast<uint64_t>(static_cast<uint32_t>(cy)));
    }
    static void UnpackChunkKey(int64_t key, int32_t &outCX, int32_t &outCY)
    {
        uint64_t u = static_cast<uint64_t>(key);
        outCX = static_cast<int32_t>(static_cast<uint32_t>(u >> 32));
        outCY = static_cast<int32_t>(static_cast<uint32_t>(u & 0xFFFFFFFFu));
    }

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

    // Multi-Layer Explicit Tile Operations (Infinite Sparse Coordinates)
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

    // Frustum / Viewport Culling & Bounds Helpers
    bool GetVisibleTileRange(const TEVector2 &worldMin, const TEVector2 &worldMax, const TEVector2 &tilemapOrigin,
                             int &outMinX, int &outMinY, int &outMaxX, int &outMaxY) const;
    bool GetPopulatedTileBounds(size_t layerIndex, int &outMinX, int &outMinY, int &outMaxX, int &outMaxY) const;

    // Coordinate Helpers (Infinite)
    bool WorldToGrid(const TEVector2 &worldPos, const TEMatrix4 &worldModel, int &outX, int &outY) const;
    bool WorldToGridUnclamped(const TEVector2 &worldPos, const TEMatrix4 &worldModel, int &outX, int &outY) const;
    bool ExpandToInclude(int gx, int gy, int &outShiftX, int &outShiftY);
    TEVector2 GridToWorldCenter(int gx, int gy, const TEMatrix4 &worldModel) const;

    void Resize(int newWidth, int newHeight);
    void RebuildColliders();
    void MarkCollidersDirty() { m_CollidersDirty = true; }
    bool AreCollidersDirty() const { return m_CollidersDirty; }

    void SetTileSetHandle(AssetHandle handle) { TileSetHandle = handle; }
    AssetHandle GetTileSetHandle() const { return TileSetHandle; }

    const TEArray<TilemapLayer> &GetLayers() const { return m_Layers; }
    TEArray<TilemapLayer> &GetLayersMutable() { return m_Layers; }
    const TEArray<TileData> &GetTiles() const; // Legacy compatibility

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
TE_REGISTER_PRESET(TilemapComponent, "Tilemap Layer", "2D Rendering",
                   [](EntityID id, EntityManager *em) { em->AddComponent<TilemapComponent>(id); })
#endif
