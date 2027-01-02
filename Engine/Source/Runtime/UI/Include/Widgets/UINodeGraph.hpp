#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "MathUtils.hpp"
#include "TEColor.hpp"
#include "TimeGUI.hpp"

enum class ENodePinKind : uint8
{
    Exec = 0,
    Data = 1
};

enum class ENodePinDir : uint8
{
    Input = 0,
    Output = 1
};

enum class EGraphNodeKind : uint8
{
    Generic = 0,     // Standard GraphNode (dynamic Event/Hook, Call, Property, VarDecl, Literal)
    FlowControl = 1, // FlowControl node (Branch, Switch, While, For, ForRange, Sequence, Parallel, Break, Return)
    Operator = 2,    // Compact headerless binary/unary operator badge
    Note = 3         // Translucent resizable background comment frame
};

enum class EGraphNodeRole : uint8
{
    Event = 0,
    Call = 1,
    PureCall = 2,
    GetProperty = 3,
    SetProperty = 4,
    VarDecl = 5,
    Literal = 6,
    FlowControl = 7,
    Operator = 8,
    Note = 9,
    Unresolved = 10,
    FunctionEntry = 11,
    FunctionReturn = 12
};

struct TE_API GraphLocalVar
{
    TEString Name;
    TEString TypeName = "float";
    TEString DefaultValue = "0";
};

enum class EFlowControlKind : uint8
{
    Branch = 0,
    Switch = 1,
    While = 2,
    ForRange = 3,
    For = 4,
    Sequence = 5,
    Parallel = 6,
    Break = 7,
    Return = 8
};

struct TE_API GraphPin
{
    uint64 Id = 0;
    uint64 NodeId = 0;
    TEString Name;
    TEString TypeName = "any";
    ENodePinKind Kind = ENodePinKind::Data;
    ENodePinDir Dir = ENodePinDir::Input;
    TEColor Color = TEColor(0.63f, 0.68f, 0.75f, 1.0f);
    TEString InlineDefaultValue;
    bool EditableInline = false;
    TEArray<TEString> EnumOptions; // Optional dynamic enum choices for inline combo box

    // Computed in screen/canvas space during draw for hit-testing, wire anchors & inline widgets
    TEVector2 CachedCanvasPos = {0.0f, 0.0f};
    TEVector2 CachedInlinePos = {0.0f, 0.0f};
    TEVector2 CachedInlineSize = {0.0f, 0.0f};
    bool HasInlineWidgetRect = false;
};

struct TE_API GraphLink
{
    uint64 Id = 0;
    uint64 FromNodeId = 0;
    uint64 FromPinId = 0;
    uint64 ToNodeId = 0;
    uint64 ToPinId = 0;
    bool IsExec = false;
};

struct TE_API GraphPaletteEntry
{
    TEString Label;
    TEString Category;
    TEString Description;
    TEString FactoryKey; // e.g. "flow:branch", "op:+", "call:Math.Lerp", "var:get:speed", "event:on_update"
    TEString TypeName;
    TEString IconPath;
    TEColor HeaderColor = TEColor(0.17f, 0.42f, 0.69f, 1.0f);
    EGraphNodeRole Role = EGraphNodeRole::Call;
    bool IsPure = false;
    bool IsLatent = false;
};

struct TE_API GraphSpriteRef
{
    TimeGUITextureID TextureID = 0;
    TEVector2 UVMin = {0.0f, 0.0f};
    TEVector2 UVMax = {1.0f, 1.0f};
    TEVector2 PixelSize = {64.0f, 64.0f};
    bool IsValid() const { return TextureID != 0; }
};

using GraphTextureResolverFn = TEFunction<GraphSpriteRef(const TEString &resourcePath)>;

TE_API TEColor GetPinColorForType(const TEString &typeName, ENodePinKind kind);
TE_API TEColor GetHeaderColorForRole(EGraphNodeRole role, EFlowControlKind flowKind = EFlowControlKind::Branch);
TE_API float GetInlineWidgetWidthForType(const TEString &typeName);
TE_API uint32 PackGraphColor(const TEColor &color, float alphaScale = 1.0f);

/**
 * Flattened non-virtual POD visual graph node representing Generic, FlowControl,
 * Operator, and Note nodes with zero inheritance or virtual dispatch.
 */
struct TE_API GraphNode
{
    uint64 Id = 0;
    TEString LayoutKey;
    TEString Title;
    TEString Subtitle;
    TEString Category;
    TEString IconPath;
    TEString SymbolName;  // Function, property, variable, event, or operator symbol name
    TEString OwnerType;   // Optional target class/component
    TEString Metadata;    // Optional extra descriptor (e.g. unresolved warning or literal type)
    TEString WarningText; // Non-empty renders an amber warning badge on the node

    EGraphNodeKind Kind = EGraphNodeKind::Generic;
    EGraphNodeRole Role = EGraphNodeRole::Call;

    TEColor HeaderColor = TEColor(0.17f, 0.42f, 0.69f, 1.0f);
    TEVector2 Position = {0.0f, 0.0f};
    TEVector2 Size = {210.0f, 96.0f};
    bool Selected = false;
    bool HasCustomColor = false;
    bool IsLatent = false;                  // Renders LatentClockIcon badge top-right when true
    bool IsPureFunction = false;            // FunctionEntry/FunctionReturn/Call without Exec pins
    bool Collapsed = false;                 // FunctionEntry fold toggle for lower lanes
    TEString ReturnType;                    // Primary return type for FunctionEntry / FunctionReturn
    TEArray<GraphLocalVar> LocalVariables;  // Scoped local vars owned by FunctionEntry
    TEArray<GraphLocalVar> FunctionReturns; // Typed return outputs owned by FunctionEntry

    TEArray<GraphPin> Inputs;
    TEArray<GraphPin> Outputs;

    // Kind-specific POD fields (FlowControl / Operator / Note)
    EFlowControlKind FlowKind = EFlowControlKind::Branch;
    int32 DynamicBranchCount = 2;
    TEArray<TEString> CaseValues; // Used when Kind == FlowControl && FlowKind == Switch
    TEString Operator = "+";      // Used when Kind == Operator
    bool IsUnary = false;         // Used when Kind == Operator
    TEString NoteText = "Note";   // Used when Kind == Note

    // Cached screen-space bounds of the dynamic expand pill button (+ Case / + Then / + Branch)
    TEVector2 CachedExpandBtnMin = {0.0f, 0.0f};
    TEVector2 CachedExpandBtnMax = {0.0f, 0.0f};

    static TERef<GraphNode> MakeFlowControl(EFlowControlKind flowKind = EFlowControlKind::Branch);
    static TERef<GraphNode> MakeOperator(const TEString &op = "+", bool isUnary = false);
    static TERef<GraphNode> MakeNote(const TEString &text = "Note");

    TEString GetIconPath() const;
    bool IsCommentNote() const { return Kind == EGraphNodeKind::Note; }
    bool CanExpandPins() const;
    TEString GetExpandButtonLabel() const;
    void ExpandDynamicPin(uint64 &nextPinId);

    TEVector2 MeasureSize(float zoom) const;
    void Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom, bool hovered,
              const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected);

    GraphPin *FindPin(uint64 pinId);
    const GraphPin *FindPin(uint64 pinId) const;
    GraphPin *FindPinByName(const TEString &name, ENodePinDir dir);
    const GraphPin *FindPinByName(const TEString &name, ENodePinDir dir) const;

    TERef<GraphNode> Clone() const;

private:
    void DrawPins(TimeGUIDrawList &dl, const TEVector2 &screenMin, float headerH, float zoom,
                  const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected);
    void DrawGeneric(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom, bool hovered,
                     const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected);
    void DrawOperator(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                      bool hovered, const GraphTextureResolverFn &texResolver,
                      const TEFunction<bool(uint64)> &isPinConnected);
    void DrawNote(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom, bool hovered,
                  const GraphTextureResolverFn &texResolver);
};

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
class TE_API UINodeGraph
{
public:
    UINodeGraph(const TEString &id = "##UINodeGraph");
    ~UINodeGraph() = default;

    void Draw()
    {
        if (m_Visible)
            DrawSelf();
    }
    void DrawSelf();

    const TEString &GetID() const { return m_ID; }
    void SetSize(const TEVector2 &size) { m_Size = size; }
    const TEVector2 &GetSize() const { return m_Size; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsVisible() const { return m_Visible; }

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
    GraphNode *FindFunctionEntry(const TEString &fnName);
    const GraphNode *FindFunctionEntry(const TEString &fnName) const;
    uint64 FindOwningFunctionNodeId(uint64 nodeId) const;
    uint64 GetSelectedNodeId() const { return m_SelectedNodeId; }
    void FocusNode(uint64 nodeId);
    void SyncFunctionSignature(uint64 funcEntryId, const TEString &oldSymbolName = "");
    void RequestNewFunctionPopup() { m_OpenNewFuncRequested = true; }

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
    TEFunction<void(uint64 activeFuncNodeId)> OnActiveFunctionChanged;
    TEFunction<TERef<GraphNode>(const GraphPaletteEntry &entry, const TEVector2 &worldPos)> OnCreateNodeFromPalette;
    TEFunction<TEArray<TEString>(const GraphNode &node, const TEString &pinName, const TEString &pinType)>
        OnQueryPinChoices;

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
    void DrawNewFunctionPopup();
    void DrawNodeContextMenu();
    void DrawSelectedNodeInspectorPopup();
    bool IsNodeHiddenByCollapse(uint64 nodeId) const;
    void DuplicateSelectedNodes();
    void CopySelectedNodes();
    void PasteCopiedNodes();
    void DeleteSelectedNodes();
    bool HitTestPin(const TEVector2 &mousePos, uint64 &outNodeId, uint64 &outPinId, ENodePinDir &outDir,
                    ENodePinKind &outKind) const;
    TEVector2 ScreenToWorld(const TEVector2 &screenPos, const TEVector2 &origin) const;
    TEVector2 WorldToScreen(const TEVector2 &worldPos, const TEVector2 &origin) const;

    TEString m_ID;
    TEVector2 m_Size = {0.0f, 0.0f};
    bool m_Visible = true;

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
    bool m_OpenNewFuncRequested = false;
    TEString m_NewFuncName = "NewFunction";
    int32 m_NewFuncReturnIdx = 0;
    bool m_NewFuncPure = false;
    uint64 m_LastActiveFuncId = 0;
    TEVector2 m_PaletteWorldPos = {0.0f, 0.0f};
    TEString m_PaletteSearch;

    // Clipboard for Ctrl+C / Ctrl+V
    TEArray<TERef<GraphNode>> m_ClipboardNodes;

    TEString m_DiagnosticsBanner;
    TEArray<GraphSnapshot> m_UndoStack;
    TEArray<GraphSnapshot> m_RedoStack;
    static constexpr size_t kMaxUndo = 48;
};
