#pragma once

#include "Dialogs/SpriteExportLayer.hpp"
#include "Editor/ECS/EditorComponents.hpp"
#include "Framebuffer.hpp"
#include "RenderCommand.hpp"
#include "SpriteEditorTypes.hpp"
#include "Submodes/ISubmode.hpp"

class SpriteEditorLayer;
class PixelPaintSubmode;

class SpriteMode
{
public:
    SpriteMode();
    ~SpriteMode();

    bool ShouldHideStandardPanels() const { return true; }
    bool WantsFullscreenWorkspace() const { return true; }

    TEScope<SpriteExportLayer> m_ExportLayer;
    PixelPaintSubmode *m_PixelPaintSubmode = nullptr;

    TEString GetName() const { return "Sprite Mode"; }
    TEString GetWorkspaceWindowName() const { return "Sprite Studio"; }
    TEString GetIcon() const { return "S"; }

    void OnEnter();
    void OnUpdate(float dt);
    void OnTimeGUIRender(); // Renders decentralized submode UI
    void OnExit();
    bool OnShortcut(const TEString &shortcutId);

    // Submode Management
    void SwitchSubmode(int newIdx);

    // Undo / Redo System
    void SaveUndoState();
    void Undo();
    void Redo();

    // Export & Rendering
    void RefreshPreview();
    void PerformExport();
    void RenderVectorShapes(TimeGUIDrawList dl, TEVector2 origin, TEVector2 cellSize, float zoom = 1.0f,
                            TEVector2 pan = TEVector2(0, 0), int hoveredIdx = -1, int selectedIdx = -1,
                            int frameIndex = -1, int onlyGroupIdx = -1);
    void RenderPixelGrid(TimeGUIDrawList dl, TEVector2 origin, TEVector2 cellSize, float zoom = 1.0f,
                         TEVector2 pan = TEVector2(0, 0), int frameIndex = -1);

    void AddColorToHistory(TEVector4 color);
    void SavePartPresetsToIni() const;
    void LoadPartPresetsFromIni();

public:
    // Shared Mode State
    SpriteCreationMode m_CreationMode = SpriteCreationMode::PixelPaint;
    TEArray<TEScope<ISubmode>> m_Submodes;
    int m_ActiveSubmodeIndex = 0; // Default to PixelPaint

    // Vector Editor State
    TEArray<VectorFrame> m_VectorFrames;
    int m_ActiveVectorFrameIndex = 0;
    TEArray<VectorElement> m_VectorElements;
    VectorShapeType m_ActiveVectorTool = VectorShapeType::Pen;
    TEVector4 m_ActiveFillColor = TEVector4(0.25f, 0.55f, 0.95f, 1.0f);
    bool m_ActiveFillEnabled = true;
    TEVector4 m_ActiveStrokeColor = TEVector4(1.0f, 1.0f, 1.0f, 1.0f);
    float m_ActiveStrokeThickness = 2.0f;
    float m_DefaultStrokeRounding = 0.0f;
    float m_DefaultFillRounding = 0.0f;
    bool m_DefaultSubtract = false;
    VectorBooleanOp m_DefaultBooleanOp = VectorBooleanOp::None;
    int m_SelectedElementIdx = -1;
    int m_SelectedGroupIdx = -1;
    TEArray<VectorPartPreset> m_PartPresets;
    VectorElement m_CurrentDrawingElement;
    bool m_IsDrawing = false;
    int m_ActiveAnchorIdx = -1;
    bool m_IsDraggingAnchor = false;
    bool m_IsMovingShape = false;
    TEVector2 m_DragStartMousePos = TEVector2(0.0f, 0.0f);
    bool m_IsMarqueeSelecting = false;
    TEVector2 m_MarqueeStart = TEVector2(0, 0);
    TEVector2 m_MarqueeEnd = TEVector2(0, 0);

    // Pixel Paint / Animation State (Piskel Studio)
    TEArray<PixelFrame> m_PixelFrames;
    int m_ActiveFrameIndex = 0;
    int m_ActiveLayerIndex = 0;
    int m_PixelGridWidth = 32;
    int m_PixelGridHeight = 32;
    TEVector4 m_PixelPaintColor = TEVector4(1.0f, 1.0f, 1.0f, 1.0f);
    TEArray<TEVector4> m_ColorHistory;

    // Canvas / Framebuffers
    TEVector2 m_CanvasPan = TEVector2(0.0f, 0.0f);
    float m_CanvasZoom = 1.0f;
    TERef<Framebuffer> m_PreviewFB = nullptr;
    TERef<Framebuffer> m_VectorCanvasFB = nullptr;
    TEVector2 m_LastSimSize = TEVector2(0, 0);

    // Export Options
    bool m_ShowExportPopup = false;
    bool m_ExportIsSheet = false;
    bool m_ExportTransparent = true;
    bool m_ExportRequested = false;
    bool m_ExportMatchIDE = true;
    bool m_PreviewDirty = true;
    TEString m_ExportPath = "Sandbox/SavedSprites/NewSprite.png";
    TEVector2 m_ExportSize = TEVector2(128, 128);
    TEVector2 m_ExportOffset = TEVector2(0.0f, 0.0f);
    int m_ExportFrames = 1, m_ExportCols = 1, m_ExportRows = 1;
    int m_LastVtxCount = 0, m_LastCmdCount = 0;

    // Undo / Redo Stacks
    TEArray<SpriteModeState> m_UndoStack;
    TEArray<SpriteModeState> m_RedoStack;
    bool m_IsUndoingRedoing = false;
};
