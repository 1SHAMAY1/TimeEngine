#pragma once

#include "UIWidget.hpp"
#include "Widgets/GraphNodes.hpp"

struct TE_API GraphSnapshot
{
    TEArray<TERef<GraphNode>> Nodes;
    TEArray<GraphLink> Links;
    uint64 NextNodeId = 1;
    uint64 NextPinId = 1;
    uint64 NextLinkId = 1;
};

/**
 * Reusable UE5-style node graph canvas widget built strictly on TimeGUI.
 * Knows nothing about TScript, ASTs, or specific asset types.
 */
class TE_API UINodeGraph : public UIWidget
{
public:
    UINodeGraph(const TEString &id = "##UINodeGraph");
    virtual ~UINodeGraph() override = default;

    void DrawSelf() override;

    // Graph mutation
    void Clear();
    uint64 AddNode(TERef<GraphNode> node);
    bool RemoveNode(uint64 nodeId);
    uint64 AllocateNodeId() { return m_NextNodeId++; }
    uint64 AllocatePinId() { return m_NextPinId++; }

    GraphPin AddPin(GraphNode &node, const TEString &name, const TEString &typeName, ENodePinKind kind, ENodePinDir dir,
                    const TEString &inlineDefault = "", bool editableInline = false);

    // Link management & strict validation
    bool CanConnectPins(uint64 fromNodeId, uint64 fromPinId, uint64 toNodeId, uint64 toPinId,
                        TEString *outReason = nullptr) const;
    bool AddLink(uint64 fromNodeId, uint64 fromPinId, uint64 toNodeId, uint64 toPinId, TEString *outReason = nullptr);
    bool RemoveLink(uint64 linkId);
    size_t BreakLinksForPin(uint64 nodeId, uint64 pinId);
    size_t BreakLinksForNode(uint64 nodeId);
    size_t PruneDanglingLinks();

    // Queries
    const TEArray<TERef<GraphNode>> &GetNodes() const { return m_Nodes; }
    TEArray<TERef<GraphNode>> &GetNodes() { return m_Nodes; }
    const TEArray<GraphLink> &GetLinks() const { return m_Links; }

    GraphNode *FindNode(uint64 nodeId);
    const GraphNode *FindNode(uint64 nodeId) const;
    const GraphPin *FindPin(uint64 nodeId, uint64 pinId) const;
    bool IsPinConnected(uint64 pinId) const;
    TEArray<GraphLink> GetOutgoingLinks(uint64 nodeId, uint64 pinId) const;
    const GraphLink *GetIncomingLink(uint64 nodeId, uint64 pinId) const;

    // Cycle check for exec flow safety
    bool HasExecCycleFrom(uint64 startNodeId) const;
    bool WouldCreateExecCycle(uint64 fromNodeId, uint64 toNodeId) const;
    bool HasEventNode(const TEString &eventName) const;

    // Palette & resources
    void SetPalette(const TEArray<GraphPaletteEntry> &entries) { m_Palette = entries; }
    const TEArray<GraphPaletteEntry> &GetPalette() const { return m_Palette; }
    void SetTextureResolver(GraphTextureResolverFn resolver) { m_TextureResolver = TEMove(resolver); }

    // Camera / layout
    void AutoLayout();
    void ZoomToFit();
    void RequestInitialFrame() { m_PendingInitialFrame = true; }
    void SetPan(const TEVector2 &pan) { m_Pan = pan; }
    const TEVector2 &GetPan() const { return m_Pan; }
    void SetZoom(float zoom);
    float GetZoom() const { return m_Zoom; }
    void SetSnapToGrid(bool snap) { m_SnapToGrid = snap; }
    bool IsSnapToGrid() const { return m_SnapToGrid; }

    // Undo / Redo
    void PushUndoSnapshot();
    bool Undo();
    bool Redo();
    void ClearUndoHistory();

    // Callbacks
    TEFunction<void()> OnGraphChanged;
    TEFunction<void(uint64 nodeId)> OnNodeSelected;
    TEFunction<TERef<GraphNode>(const GraphPaletteEntry &entry, const TEVector2 &worldPos)> OnCreateNodeFromPalette;

    // Optional inline warnings rendered in mini-toolbar / canvas banner
    void SetDiagnosticsBanner(const TEString &banner) { m_DiagnosticsBanner = banner; }
    const TEString &GetDiagnosticsBanner() const { return m_DiagnosticsBanner; }

private:
    GraphSnapshot CaptureSnapshot() const;
    void RestoreSnapshot(const GraphSnapshot &snap);
    void NotifyChanged();
    void DrawToolbar();
    void DrawGrid(TimeGUIDrawList &dl, const TEVector2 &origin, const TEVector2 &size) const;
    void DrawLinks(TimeGUIDrawList &dl, const TEVector2 &origin) const;
    bool DrawInlinePinWidgets(const TEVector2 &origin, const TEVector2 &canvasSize);
    void DrawPalettePopup();
    void DrawNodeContextMenu();
    void DrawSelectedNodeInspectorPopup();
    void DuplicateSelectedNodes();
    void CopySelectedNodes();
    void PasteCopiedNodes();
    void DeleteSelectedNodes();
    bool HitTestPin(const TEVector2 &mousePos, uint64 &outNodeId, uint64 &outPinId, ENodePinDir &outDir,
                    ENodePinKind &outKind) const;
    TEVector2 ScreenToWorld(const TEVector2 &screenPos, const TEVector2 &origin) const;
    TEVector2 WorldToScreen(const TEVector2 &worldPos, const TEVector2 &origin) const;

    TEArray<TERef<GraphNode>> m_Nodes;
    TEArray<GraphLink> m_Links;
    TEArray<GraphPaletteEntry> m_Palette;
    GraphTextureResolverFn m_TextureResolver;

    uint64 m_NextNodeId = 1;
    uint64 m_NextPinId = 1;
    uint64 m_NextLinkId = 1;

    TEVector2 m_Pan = {40.0f, 40.0f};
    float m_Zoom = 1.0f;
    TEVector2 m_LastCanvasSize = {960.0f, 540.0f};
    bool m_PendingInitialFrame = false;
    bool m_SnapToGrid = true;
    static constexpr float kGridSnapSize = 16.0f;

    uint64 m_SelectedNodeId = 0;
    uint64 m_HoveredNodeId = 0;
    uint64 m_DraggingNodeId = 0;
    uint64 m_ResizingNoteId = 0;
    uint64 m_EditingNoteId = 0;
    uint64 m_ContextNodeId = 0;
    bool m_IsPanning = false;
    bool m_IsMarqueeSelecting = false;
    bool m_UndoPushedForDrag = false;
    TEVector2 m_DragStartMouse = {0.0f, 0.0f};
    TEVector2 m_DragStartNodePos = {0.0f, 0.0f};
    TEVector2 m_DragStartNoteSize = {280.0f, 130.0f};
    TEVector2 m_MarqueeStart = {0.0f, 0.0f};
    TEVector2 m_MarqueeEnd = {0.0f, 0.0f};
    TEMap<uint64, TEVector2> m_GroupDragStartPositions;

    bool m_IsLinking = false;
    uint64 m_LinkStartNodeId = 0;
    uint64 m_LinkStartPinId = 0;
    ENodePinDir m_LinkStartDir = ENodePinDir::Output;
    ENodePinKind m_LinkStartKind = ENodePinKind::Exec;

    // Pending wire-to-empty-canvas auto-connect state
    bool m_PendingWireConnect = false;
    uint64 m_PendingWireNodeId = 0;
    uint64 m_PendingWirePinId = 0;
    ENodePinDir m_PendingWireDir = ENodePinDir::Output;
    ENodePinKind m_PendingWireKind = ENodePinKind::Exec;

    bool m_OpenPaletteRequested = false;
    bool m_OpenNodeContextRequested = false;
    TEVector2 m_PaletteWorldPos = {0.0f, 0.0f};
    TEString m_PaletteSearch;

    // Clipboard for Ctrl+C / Ctrl+V
    TEArray<TERef<GraphNode>> m_ClipboardNodes;

    TEString m_DiagnosticsBanner;
    TEArray<GraphSnapshot> m_UndoStack;
    TEArray<GraphSnapshot> m_RedoStack;
    static constexpr size_t kMaxUndo = 48;
};
