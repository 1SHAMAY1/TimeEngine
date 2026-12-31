#pragma once

#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"
#include "InstancingTypes.hpp"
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

TE_CLASS(Component, DisplayName = "Tilemap Component", Category = "2D Rendering", IconKey = "Assets/2D/TileSetIcon")
class TE_API TilemapComponent
{
public:
    GENERATED_BODY(TilemapComponent)

    TE_PROPERTY(DisplayName = "Grid Width")
    int GridWidth = 32;
    TE_PROPERTY(DisplayName = "Grid Height")
    int GridHeight = 32;
    TE_PROPERTY(DisplayName = "Tile Size")
    TEVector2 TileSize = TEVector2(32.0f, 32.0f);
    TE_PROPERTY(DisplayName = "Auto Colliders")
    bool AutoColliders = true;
    TE_PROPERTY(DisplayName = "TileSet Asset")
    AssetHandle TileSetHandle = 0;
    TE_PROPERTY(DisplayName = "Material Asset")
    AssetHandle MaterialHandle = 0;

    TilemapComponent();
    ~TilemapComponent() = default;

    void OnAttach(EntityManager *em, EntityID ownerID);
    void Tick(float deltaTime, EntityManager *em = nullptr, EntityID ownerID = NullEntity);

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
    TE_FUNCTION()
    size_t GetLayerCount() const { return m_Layers.Num(); }
    TE_FUNCTION()
    int AddLayer(const TEString &name, int zIndex = 0, bool collidable = true);
    TE_FUNCTION()
    void RemoveLayer(size_t layerIndex);
    TE_FUNCTION()
    void ClearLayers();
    void MoveLayer(size_t fromIndex, size_t toIndex);

    // Native Pipe-Separated ('|') Serialization
    void SerializeLayersToLines(TEArray<TEString> &outLines) const;
    bool DeserializeLayerLine(const TEString &line);
    TE_FUNCTION()
    void SetLayerVisibility(size_t layerIndex, bool visible);
    TE_FUNCTION()
    void SetLayerCollidable(size_t layerIndex, bool collidable);
    TilemapLayer *GetLayer(size_t layerIndex);
    const TilemapLayer *GetLayer(size_t layerIndex) const;

    // Single / Default Layer Accessors (Layer 0)
    TE_FUNCTION()
    void SetTile(int x, int y, int tileID, bool flipH = false, bool flipV = false, int rotationSteps = 0);
    TileData GetTile(int x, int y) const;
    TE_FUNCTION()
    void ClearTile(int x, int y);
    TE_FUNCTION()
    void ClearAll();

    // Multi-Layer Explicit Tile Operations (Infinite Sparse Coordinates)
    TE_FUNCTION()
    void SetTileOnLayer(size_t layerIndex, int x, int y, int tileID, bool flipH = false, bool flipV = false,
                        int rotationSteps = 0);
    TileData GetTileOnLayer(size_t layerIndex, int x, int y) const;
    TE_FUNCTION()
    int GetTileIDOnLayer(int layerIndex, int x, int y) const
    {
        return (layerIndex >= 0) ? GetTileOnLayer(TECast<size_t>(layerIndex), x, y).TileID : -1;
    }
    TE_FUNCTION()
    void ClearTileOnLayer(size_t layerIndex, int x, int y);

    // Advanced Painting & Editing Operations
    TE_FUNCTION()
    void FillRect(size_t layerIndex, int x0, int y0, int x1, int y1, int tileID);
    TE_FUNCTION()
    void FloodFill(size_t layerIndex, int startX, int startY, int newTileID);
    void PaintAutotile(size_t layerIndex, int x, int y, int terrainID, const struct TileSetAsset *tileSet);
    void EraseAutotile(size_t layerIndex, int x, int y, int terrainID, const struct TileSetAsset *tileSet);
    void StampProp(size_t layerIndex, int anchorX, int anchorY, int propID, const struct TileSetAsset *tileSet);
    bool TileBelongsToTerrain(int tileID, int terrainID, const struct TileSetAsset *tileSet) const;

    // Frustum / Viewport Culling & Bounds Helpers
    bool GetVisibleTileRange(const TEVector2 &worldMin, const TEVector2 &worldMax, const TEVector2 &tilemapOrigin,
                             int &outMinX, int &outMinY, int &outMaxX, int &outMaxY) const;
    bool GetPopulatedTileBounds(size_t layerIndex, int &outMinX, int &outMinY, int &outMaxX, int &outMaxY) const;

    // Coordinate Helpers (Infinite)
    bool WorldToGrid(const TEVector2 &worldPos, const TEMatrix4 &worldModel, int &outX, int &outY) const;
    bool WorldToGridUnclamped(const TEVector2 &worldPos, const TEMatrix4 &worldModel, int &outX, int &outY) const;
    bool ExpandToInclude(int gx, int gy, int &outShiftX, int &outShiftY);
    TEVector2 GridToWorldCenter(int gx, int gy, const TEMatrix4 &worldModel) const;

    TE_FUNCTION()
    void Resize(int newWidth, int newHeight);
    void RebuildColliders(EntityManager *em, EntityID ownerID);
    TE_FUNCTION(CallInEditor, DisplayName = "Mark Colliders Dirty", Category = "Actions",
                Tooltip = "Schedules tilemap colliders to rebuild on the next tick")
    void MarkCollidersDirty() { m_CollidersDirty = true; }
    bool AreCollidersDirty() const { return m_CollidersDirty; }

    TE_FUNCTION()
    void SetTileSetHandle(AssetHandle handle) { TileSetHandle = handle; }
    TE_FUNCTION()
    AssetHandle GetTileSetHandle() const { return TileSetHandle; }

    const TEArray<TilemapLayer> &GetLayers() const { return m_Layers; }
    TEArray<TilemapLayer> &GetLayersMutable() { return m_Layers; }
    const TEArray<TileData> &GetTiles() const; // Legacy compatibility

    // External Map Import
    bool LoadFromTMX(const TEString &tmxFilePath);

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const;

private:
    TEArray<TilemapLayer> m_Layers;
    TEArray<EntityID> m_GeneratedColliderEntities;
    float m_AnimTime = 0.0f;
    bool m_CollidersDirty = false;
};

