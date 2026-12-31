#pragma once

#include "PreRequisites.h"
#include "DataAsset.hpp"
#include "Editor/ECS/EditorComponents.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEString.hpp"
#include "Renderer2D.hpp"
#include "Scene.hpp"
#include "TEViewportContext.hpp"
#include "TScriptGraphModel.hpp"
#include "Widgets/UICodeEdit.hpp"
#include "Widgets/UINodeGraph.hpp"

class AssetComponentContainer;
struct ComponentMetadata;

enum class EDualViewMode : uint8
{
    Code = 0,
    Graph = 1
};

enum class EDualViewLogSeverity : uint8
{
    Info = 0,
    Warning = 1,
    Error = 2
};

enum class EDualViewLogFilter : uint8
{
    All = 0,
    Errors = 1,
    Warnings = 2,
    Log = 3
};

struct DualViewLogEntry
{
    EDualViewLogSeverity Severity = EDualViewLogSeverity::Info;
    int32 Line = 0;
    int32 Column = 0;
    TEString Timestamp;
    TEString Source;
    TEString Message;
};

struct DualViewVariable
{
    TEString Name;
    TEString TypeName = "float";
    DataPropertyValue Value = DataPropertyValue::CreateDefaultForType("float");
    TEString Category = "Default";
    TEMemberModifiers Modifiers = TEMemberModifiers::Public();
    TEScope<TEPropertySpec> RareSpec; // Lazy 8-byte cold metadata (nullptr until designer customizes)

    DualViewVariable() = default;
    DualViewVariable(const DualViewVariable &other)
        : Name(other.Name), TypeName(other.TypeName), Value(other.Value), Category(other.Category),
          Modifiers(other.Modifiers)
    {
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
    }
    DualViewVariable &operator=(const DualViewVariable &other)
    {
        if (this == &other)
            return *this;
        Name = other.Name;
        TypeName = other.TypeName;
        Value = other.Value;
        Category = other.Category;
        Modifiers = other.Modifiers;
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
        else
            RareSpec.Reset();
        return *this;
    }
    DualViewVariable(DualViewVariable &&) noexcept = default;
    DualViewVariable &operator=(DualViewVariable &&) noexcept = default;

    TEPropertySpec &EnsureSpec()
    {
        if (!RareSpec)
        {
            RareSpec = CreateScope<TEPropertySpec>();
            if (Category != "Default")
                RareSpec->Category = Category;
        }
        return *RareSpec;
    }
    void TrimSpecIfDefault()
    {
        if (RareSpec && RareSpec->IsDefault())
            RareSpec.Reset();
    }
};

struct DualViewTabState
{
    explicit DualViewTabState(const TEString &editorId = "##UICodeEdit") : CodeEditor(editorId) {}

    UICodeEdit CodeEditor;
    UINodeGraph GraphEditor;
    GraphLayoutData GraphLayout;
    EDualViewMode ViewMode = EDualViewMode::Code;
    bool GraphDirty = false;
    TEScope<Scene> PreviewScene;
    Entity PreviewEntity = Entity();
    TEString ParentClassName;
    TEArray<DualViewVariable> Variables;
    TEArray<DualViewLogEntry> OutputLogs;
    EDualViewLogFilter LogFilter = EDualViewLogFilter::All;
    bool AutoScrollLog = true;
    bool LogScrollDirty = false;
    float32 LogScrollY = 0.0f;
    float32 LastValidateMs = 0.0f;
    uint32 LastErrorCount = 0;
    uint32 LastWarningCount = 0;
    TEString LastSavedTimeStr;
    uint64 CachedFileSizeBytes = 0;
    TEString NewVarName = "NewParam";
    TEString NewVarTypeName = "float";
    TEContainerKind NewVarContainer = TEContainerKind::Single;
    TEString NewVarKeyTypeName = "String";
    TEString SelectedComponentClass;
    EntityID SelectedNodeID = 0;
    EntityID RenamingNodeID = 0;
    TEString RenameNodeBuffer;
    TESet<EntityID> CollapsedECSNodes;
    TEString ComponentSearchFilter;
    TEArray<TEString> InheritedComponents;
    ComponentMask HiddenComponents;
    TERef<TEViewportContext> PreviewViewport;
    TERef<Framebuffer> RetiredPreviewFramebuffer;
    TERef<Renderer2D> PreviewRenderer;
    uint32 PendingPreviewWidth = 0;
    uint32 PendingPreviewHeight = 0;
    float32 PreviewZoom = 1.6f;
    bool PreviewActive = false;
    bool PreviewDrawnSinceRender = false;
    uint32 InactivePreviewTicks = 0;
    bool Loaded = false;
};

// =============================================================================
// Tier 1 — Stateless TScript Dual-View Trait (replaces DualViewAssetEditor base)
// =============================================================================
struct TE_API DualViewTraitConfig
{
    TEString AssetType;
    TEString Category = "Scripting";
    TEString Description;
    TEString IconKey;
    TEString ReflectedClassName;
    TEString DefaultParentClassName;
    TEString DefaultGraphStarterNote;
    bool HasPreview = false;
    bool UsesMultiPaneLayout = false;
    bool UsesECSTree = false;
    bool AllowNestedECSNodes = false;
    bool AllowClassDeclInCode = false;
    bool AllowTopLevelVarInCode = false;
    TETypePickerFilter VariableTypeFilter;

    TEFunction<TEString(const TEString &name)> CreateDefaultTemplateFn;
    TEFunction<void *(AssetEditorTabComponent &tab)> GetClassDefaultsDataFn;
    TEFunction<AssetComponentContainer *(AssetEditorTabComponent &tab)> GetAssetComponentContainerFn;
    TEFunction<bool(const ComponentMetadata &meta)> IsComponentAllowedInHierarchyFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state, EntityID parentNodeId)> OnDrawAddNodeMenuFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnInitPreviewSceneFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnInitVariablesFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnVariablesChangedFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnDrawToolbarFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnDrawMiddleBottomFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnDrawPreviewFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnDrawInspectorFn;
    TEFunction<void(AssetEditorTabComponent &tab, DualViewTabState &state)> OnDrawBottomRightFn;
    TEFunction<TEArray<TEPair<TEString, TEString>>(AssetEditorTabComponent &tab, DualViewTabState &state)>
        OnGetStatusMetricsFn;
    TEFunction<bool(AssetEditorTabComponent &tab, TEString &outSource)> LoadSourceFn;
    TEFunction<bool(AssetEditorTabComponent &tab, const TEString &source)> SaveSourceFn;
    TEFunction<void(UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)> DrawIconFn;
    TEFunction<bool(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min, const TEVector2 &max)>
        DrawThumbnailFn;
    TEFunction<void(const TEString &assetPath)> ContextMenuFn;
    TEFunction<TEOption<UITheme>()> CustomThemeFn;
    TEFunction<TEArray<TEString>(AssetEditorTabComponent &tab, DualViewTabState &state, const GraphNode &node,
                                const TEString &pinName, const TEString &pinType)>
        OnQueryPinChoicesFn;
    TEFunction<TEArray<TEString>()> EnumerateSubTabsFn;
    TEFunction<bool(const TEString &assetPath, const TEString &subTab)> SetSubTabFn;
};

class TE_API DualViewTrait
{
public:
    static DualViewTabState &GetOrCreateTabState(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg);
    static TERef<DualViewTabState> FindTabState(const TEString &assetPath);
    static void CloseTab(const TEString &assetPath);
    static void ClearAllStates();

    static void Draw(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg);
    static void OnRender(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg);
    static bool Save(AssetEditorTabComponent &tab, const DualViewTraitConfig &cfg);
    static bool SetGraphViewMode(const TEString &assetPath, bool enabled, const DualViewTraitConfig &cfg);
    static bool SwitchViewMode(DualViewTabState &state, EDualViewMode targetMode, const DualViewTraitConfig &cfg);

    static GraphLayoutData BuildDefaultGraphLayoutForSource(const TEString &tscriptSource,
                                                            const TEArray<DualViewVariable> &variables,
                                                            const DualViewTraitConfig &cfg);
    static bool DefaultLoadSource(const AssetEditorTabComponent &tab, TEString &outSource);
    static bool DefaultSaveSource(const AssetEditorTabComponent &tab, const TEString &source,
                                  const DualViewTraitConfig &cfg);

    static void DrawECSViewportPreview(AssetEditorTabComponent &tab, DualViewTabState &state,
                                       const TEString &title = "ECS Viewport Preview", float32 height = 160.0f);
    static void DrawParentClassPicker(AssetEditorTabComponent &tab, DualViewTabState &state,
                                      const DualViewTraitConfig &cfg);
    static void DrawECSHierarchy(AssetEditorTabComponent &tab, DualViewTabState &state,
                                 const DualViewTraitConfig &cfg);
    static void DrawSelectedComponentInspector(AssetEditorTabComponent &tab, DualViewTabState &state,
                                               const DualViewTraitConfig &cfg);
    static void DrawClassDefaults(AssetEditorTabComponent &tab, DualViewTabState &state,
                                  const DualViewTraitConfig &cfg);
    static void DrawVariableContainer(AssetEditorTabComponent &tab, DualViewTabState &state,
                                      const DualViewTraitConfig &cfg);
    static void DrawDefaultInspector(AssetEditorTabComponent &tab, DualViewTabState &state,
                                     const DualViewTraitConfig &cfg);
    static void StripDualViewSections(TEString &source, DualViewTabState &state);
    static void ComputeDiagnosticCounts(const TEArray<CodeDiagnostic> &diags, uint32 &outErrors, uint32 &outWarnings);
    static bool MatchesLogFilter(EDualViewLogFilter filter, EDualViewLogSeverity severity, bool isDiagnostic);
    static void DrawOutputLog(AssetEditorTabComponent &tab, DualViewTabState &state);
    static void AppendOutputLog(DualViewTabState &state, const TEString &line,
                                EDualViewLogSeverity severity = EDualViewLogSeverity::Info,
                                const TEString &source = "", int32 lineNum = 0, int32 colNum = 0);
    static void SyncCodeEditorReflection(AssetEditorTabComponent &tab, DualViewTabState &state,
                                         const DualViewTraitConfig &cfg);
    static void ValidateCodeEditor(AssetEditorTabComponent &tab, DualViewTabState &state, const TEString &src,
                                   const DualViewTraitConfig &cfg);

    static AssetEditorDescriptorComponent BuildDescriptor(const DualViewTraitConfig &cfg);
};
