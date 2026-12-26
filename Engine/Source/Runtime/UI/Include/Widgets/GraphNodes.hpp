#pragma once

#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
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
    FlowControl = 1, // FlowControlGraphNode (Branch, Switch, While, For, ForRange, Sequence, Parallel, Break, Return)
    Operator = 2,    // OperatorGraphNode (compact headerless binary/unary operator badge)
    Note = 3         // NoteGraphNode (translucent resizable background comment frame)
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
    Unresolved = 10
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
};

struct TE_API GraphSpriteRef
{
    TimeGUI::TimeGUITextureID TextureID = nullptr;
    TEVector2 UVMin = {0.0f, 0.0f};
    TEVector2 UVMax = {1.0f, 1.0f};
    TEVector2 PixelSize = {64.0f, 64.0f};
    bool IsValid() const { return TextureID != nullptr; }
};

using GraphTextureResolverFn = TEFunction<GraphSpriteRef(const TEString &resourcePath)>;

TE_API TEColor GetPinColorForType(const TEString &typeName, ENodePinKind kind);
TE_API TEColor GetHeaderColorForRole(EGraphNodeRole role, EFlowControlKind flowKind = EFlowControlKind::Branch);
TE_API float GetInlineWidgetWidthForType(const TEString &typeName);
TE_API uint32 PackGraphColor(const TEColor &color, float alphaScale = 1.0f);

/**
 * Base class for all visual graph nodes.
 * Directly represents data-driven nodes (dynamic Events/Hooks, Call, Property Get/Set, VarDecl, Literal, Unresolved)
 * without spawning redundant subclasses for every engine type or function.
 */
class TE_API GraphNode
{
public:
    virtual ~GraphNode() = default;

    uint64 Id = 0;
    TEString LayoutKey;
    TEString Title;
    TEString Subtitle;
    TEString Category;
    TEString IconPath;
    TEString SymbolName;   // Function, property, variable, event, or operator symbol name
    TEString OwnerType;    // Optional target class/component/namespace
    TEString Metadata;     // Optional extra descriptor (e.g. unresolved warning or literal type)
    TEString WarningText;  // Non-empty renders an amber warning badge on the node

    EGraphNodeKind Kind = EGraphNodeKind::Generic;
    EGraphNodeRole Role = EGraphNodeRole::Call;

    TEColor HeaderColor = TEColor(0.17f, 0.42f, 0.69f, 1.0f);
    TEVector2 Position = {0.0f, 0.0f};
    TEVector2 Size = {210.0f, 96.0f};
    bool Selected = false;
    bool HasCustomColor = false;

    TEArray<GraphPin> Inputs;
    TEArray<GraphPin> Outputs;

    // Cached screen-space bounds of the dynamic expand pill button (+ Case / + Then / + Branch)
    TEVector2 CachedExpandBtnMin = {0.0f, 0.0f};
    TEVector2 CachedExpandBtnMax = {0.0f, 0.0f};

    virtual void BuildPins() {}
    virtual TEString GetIconPath() const { return IconPath; }
    virtual bool IsCommentNote() const { return false; }
    virtual bool CanExpandPins() const { return false; }
    virtual TEString GetExpandButtonLabel() const { return ""; }
    virtual void ExpandDynamicPin(uint64 &nextPinId) { (void)nextPinId; }

    virtual TEVector2 MeasureSize(float zoom) const;
    virtual void Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                      bool hovered, const GraphTextureResolverFn &texResolver,
                      const TEFunction<bool(uint64)> &isPinConnected);

    GraphPin *FindPin(uint64 pinId);
    const GraphPin *FindPin(uint64 pinId) const;
    GraphPin *FindPinByName(const TEString &name, ENodePinDir dir);
    const GraphPin *FindPinByName(const TEString &name, ENodePinDir dir) const;

    virtual TERef<GraphNode> Clone() const;

protected:
    void CopyBaseTo(GraphNode &dst) const;
    void DrawPins(TimeGUIDrawList &dl, const TEVector2 &screenMin, float headerH, float zoom,
                  const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected);
};

/**
 * Justified subclass #1: Control-flow nodes with branching multi-exec outputs
 * and dynamic pin expansion (+ Add Case / + Add Then / + Add Branch).
 */
class TE_API FlowControlGraphNode : public GraphNode
{
public:
    FlowControlGraphNode(EFlowControlKind flowKind = EFlowControlKind::Branch);

    EFlowControlKind FlowKind = EFlowControlKind::Branch;
    int32 DynamicBranchCount = 2;
    TEArray<TEString> CaseValues; // Used when FlowKind == Switch

    virtual TEString GetIconPath() const override;
    virtual bool CanExpandPins() const override;
    virtual TEString GetExpandButtonLabel() const override;
    virtual void ExpandDynamicPin(uint64 &nextPinId) override;
    virtual TERef<GraphNode> Clone() const override;
};

/**
 * Justified subclass #2: Compact headerless operator badge (+, -, ==, &&, !).
 */
class TE_API OperatorGraphNode : public GraphNode
{
public:
    OperatorGraphNode(const TEString &op = "+", bool isUnary = false);

    TEString Operator = "+";
    bool IsUnary = false;

    virtual TEVector2 MeasureSize(float zoom) const override;
    virtual void Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                      bool hovered, const GraphTextureResolverFn &texResolver,
                      const TEFunction<bool(uint64)> &isPinConnected) override;
    virtual TERef<GraphNode> Clone() const override;
};

/**
 * Justified subclass #3: Resizable translucent comment frame behind nodes,
 * stored exclusively in ---GRAPH_LAYOUT--- (never emitted into TScript source).
 */
class TE_API NoteGraphNode : public GraphNode
{
public:
    NoteGraphNode(const TEString &text = "Note");

    TEString NoteText = "Note";

    virtual TEString GetIconPath() const override;
    virtual bool IsCommentNote() const override { return true; }
    virtual TEVector2 MeasureSize(float zoom) const override;
    virtual void Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                      bool hovered, const GraphTextureResolverFn &texResolver,
                      const TEFunction<bool(uint64)> &isPinConnected) override;
    virtual TERef<GraphNode> Clone() const override;
};
