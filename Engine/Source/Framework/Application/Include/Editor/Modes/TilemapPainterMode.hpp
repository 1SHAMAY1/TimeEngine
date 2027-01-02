#pragma once
#include "PreRequisites.h"
#include "Editor/ECS/EditorComponents.hpp"
#include "TilemapComponent.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"

struct TileSetAsset;
class Texture;
class Scene;

enum class TilemapBrushTool : uint8_t
{
    Brush = 0,
    Erase = 1,
    RectFill = 2,
    FloodFill = 3,
    Autotile = 4,
    Eyedropper = 5,
    Prop = 6
};

struct TileChangeEntry
{
    size_t LayerIndex = 0;
    int X = 0;
    int Y = 0;
    TileData Before;
    TileData After;
};

class TE_API TilemapPainterMode
{
public:
    TilemapPainterMode() = default;
    ~TilemapPainterMode() = default;

    static EditorModeComponent BuildDescriptor();

    TEString GetName() const { return "Tilemap Painter"; }
    TEString GetIcon() const { return ""; }

    bool ShouldHideStandardPanels() const { return false; }
    bool IsPanelAllowed(const TEString & /*panelId*/) const { return true; }
    bool WantsFullscreenWorkspace() const { return false; }

    void OnEnter();
    void OnUpdate(float dt);
    void OnTimeGUIRender();
    void OnViewportOverlayRender(EditorLayer *editor, const TEVector2 &vpMin, const TEVector2 &vpSize);
    bool WantsViewportSplitView() const { return m_PanelOpen; }
    float GetViewportLeftInset(float viewportWidth) const;
    void OnViewportSplitViewRender(EditorLayer *editor, const TEVector2 &vpMin, const TEVector2 &vpSize);
    bool CanSelectEntity(const Entity &entity) const;
    void OnExit();

    void SetActiveTool(TilemapBrushTool tool) { m_ActiveTool = tool; }
    TilemapBrushTool GetActiveTool() const { return m_ActiveTool; }

    void SetActiveLayer(size_t layerIndex) { m_ActiveLayer = layerIndex; }
    size_t GetActiveLayer() const { return m_ActiveLayer; }

    void SetSelectedTileID(int tileID) { m_SelectedTileID = tileID; }
    int GetSelectedTileID() const { return m_SelectedTileID; }

    void SetSelectedTerrainID(int terrainID) { m_SelectedTerrainID = terrainID; }
    int GetSelectedTerrainID() const { return m_SelectedTerrainID; }

    void SetSelectedPropID(int propID) { m_SelectedPropID = propID; }
    int GetSelectedPropID() const { return m_SelectedPropID; }

    static bool DrawTileSetAssetPicker(const char *label, TilemapComponent *tilemap, const TERef<Scene> &scene);
    static bool DrawMaterialAssetPicker(const char *label, TilemapComponent *tilemap, const TERef<Scene> &scene);

private:
    TilemapComponent *ResolveTargetTilemap(EditorLayer *editor, EntityID &outEntityID) const;
    void DrawTargetTilemapPicker(EditorLayer *editor, const TERef<Scene> &scene, EntityID &inOutTargetEntity,
                                 TilemapComponent *&inOutTilemap);
    void DrawToolStrip();
    void DrawBrushTransformBar();
    void DrawLayersList(TilemapComponent *tilemap, const TERef<Scene> &scene);
    void DrawTilesPalette(const TileSetAsset *tileSet, const TERef<Texture> &atlasTex);
    void DrawTerrainPalette(const TileSetAsset *tileSet, const TERef<Texture> &atlasTex);
    void DrawPropsPalette(const TileSetAsset *tileSet, const TERef<Texture> &atlasTex);
    TEVector4 ResolvePreviewUV(const TileSetAsset *tileSet, int tileID) const;

    TilemapBrushTool m_ActiveTool = TilemapBrushTool::Brush;
    size_t m_ActiveLayer = 0;
    EntityID m_LastTargetEntity = 0;
    int m_SelectedTileID = 0;
    int m_SelectedTerrainID = 0;
    int m_SelectedPropID = 0;
    int m_PaletteTab = 0; // 0 = Tiles, 1 = Terrain, 2 = Props

    bool m_FlipH = false;
    bool m_FlipV = false;
    bool m_PanelOpen = true;
    int m_RotationSteps = 0;
    bool m_ShowGrid = true;
    bool m_AutoRebuildColliders = true;
    float m_ThumbnailSize = 40.0f;
    float m_AnimPreviewTimer = 0.0f;
    TEString m_TagFilter;

    // Stroke & Rect-Fill Live Interaction State
    bool m_IsPaintingStroke = false;
    int m_StrokeMouseButton = 0;
    int m_RectStartX = 0;
    int m_RectStartY = 0;
    int m_LastPaintedX = -99999;
    int m_LastPaintedY = -99999;
    size_t m_StrokeLayerIndex = 0;
    TEMap<int64_t, TileChunk> m_StrokeBeforeChunks;
};
