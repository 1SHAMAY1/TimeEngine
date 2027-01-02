#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEOption.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "Reflection/TETypeIds.hpp"
#include "AssetWorld.hpp"
#include "KeyCodes.hpp"
#include "ShortcutManager.hpp"
#include "TimeUITypes.hpp"
#include "InputRouting.hpp"
#include "EngineTypes/SmartPointers.hpp"

class Event;
class EditorLayer;
struct AssetImportConfig;

// =============================================================================
// Pure-ECS EditorWorld POD Components (Zero Virtual Hierarchies, Zero Bloat)
// =============================================================================

TE_ENUM()
enum class EEditorSlot : uint8_t
{
    None = 0,
    Menubar,
    ToolbarLeft,
    ToolbarCenter,
    ToolbarRight,
    ViewportTL,
    ViewportTR,
    ViewportBL,
    ViewportBR,
    CommandPalette
};

TE_ENUM()
enum class ESettingsScope : uint8_t
{
    Editor = 0,
    Project = 1,
    User = 2,
    Plugin = 3
};

struct TE_API EditorShortcutComponent
{
    KeyCode Key = 0;
    KeyModifier Modifiers = KeyModifier::None;
    TEString Context = "Global"; // "Global", "Editor", "Viewport", or active ModeId
    bool Enabled = true;
};

struct TE_API EditorPlacementComponent
{
    EEditorSlot Slot = EEditorSlot::None;
    int32_t Priority = 100;
    float Width = 0.0f;
    TEString Icon;
    TEFunction<void()> CustomDrawFn;
};

struct TE_API EditorCommandComponent
{
    TEString ID;
    TEString Label;
    TEString Tooltip;
    TEString Category = "General";
    TEString ShortcutDisplay;
    EditorShortcutComponent Shortcut;
    bool HasShortcut = false;
    TEArray<EditorPlacementComponent> Placements;

    TEFunction<void()> ExecuteFn;
    TEFunction<bool()> IsVisibleFn;
    TEFunction<bool()> IsEnabledFn;
    TEFunction<bool()> IsActiveFn;
    TEFunction<TEString()> GetLabelFn;
    TEFunction<TEString()> GetTooltipFn;
};

/// Decentralized session contributor (populates EditorWorld commands/shortcuts when EditorLayer attaches)
struct TE_API EditorSessionContributorDesc
{
    TEString Id;
    TEFunction<void(TERef<EditorLayer>)> OnAttachFn;
    TEFunction<bool(const TEString &shortcutId, TERef<EditorLayer>)> OnShortcutFn;
};

TE_ENUM()
enum class EEditorDockSlot : uint8_t
{
    None = 0,
    Center,
    RightTop,
    RightBottom,
    Bottom,
    Left
};

struct TE_API EditorPanelComponent
{
    TEString PanelId;
    TEString Title;
    UIDockZone DefaultDockZone = UIDockZone::Right;
    EEditorDockSlot DefaultDockSlot = EEditorDockSlot::None;
    int32_t DefaultDockPriority = 100;
    bool DefaultOpen = true;
    bool Open = true;
    bool Attached = false;
    bool MenuExposed = true;
    TEArray<TEString> MenuCategories;
    bool ManagesOwnWindow = false;
    UISignalID SignalId = 0;
    bool Retained = false;
    uint64_t LastFocusFrame = 0;
    TEOption<UITheme> CustomTheme;
    TEFunction<void()> OnAttachFn;
    TEFunction<void()> DrawFn;
    TEFunction<void(TERef<EditorLayer>)> DrawWithEditorFn;
    TEFunction<bool()> IsOpenFn;
    TEFunction<void(bool)> SetOpenFn;
    TEFunction<bool(const TEString &shortcutId, TERef<EditorLayer>)> OnShortcutFn;
    TEFunction<bool(const TEString &assetPath)> RevealAssetFn;
    TEFunction<TEArray<TEString>()> EnumerateSubStatesFn;
    TEFunction<bool(const TEString &subState)> SetSubStateFn;
};

struct TE_API EditorModeComponent
{
    TEString ModeId;
    TEString Name;
    TEString Icon;
    TEString WorkspaceWindowName;
    bool WantsSplitView = false;
    bool WantsFullscreen = false;

    TEFunction<bool()> WantsSplitViewFn;
    TEFunction<bool(const TEString &panelId)> PanelPolicyFn;
    TEFunction<bool(const Entity &entity)> CanSelectEntityFn;
    TEFunction<float(float viewportWidth)> GetViewportLeftInsetFn;
    TEFunction<void()> OnEnterFn;
    TEFunction<void()> OnExitFn;
    TEFunction<void(float dt)> OnUpdateFn;
    TEFunction<void()> OnTimeGUIRenderFn;
    TEFunction<bool(const TEString &shortcutId)> OnShortcutFn;
    TEFunction<void(EditorLayer *editor, const TEVector2 &vpMin, const TEVector2 &vpSize)> OnViewportOverlayFn;
    TEFunction<void(EditorLayer *editor, const TEVector2 &vpMin, const TEVector2 &vpSize)> OnViewportSplitViewFn;
    TEFunction<TEArray<TEString>()> EnumerateSubModesFn;
    TEFunction<bool(const TEString &subMode)> SetSubModeFn;

    bool IsPanelAllowed(const TEString &panelId) const { return PanelPolicyFn ? PanelPolicyFn(panelId) : true; }
    bool WantsViewportSplitView() const { return WantsSplitViewFn ? WantsSplitViewFn() : WantsSplitView; }
    bool CanSelectEntity(const Entity &entity) const { return CanSelectEntityFn ? CanSelectEntityFn(entity) : true; }
    float GetViewportLeftInset(float viewportWidth) const
    {
        return GetViewportLeftInsetFn ? GetViewportLeftInsetFn(viewportWidth) : 0.0f;
    }
};

struct TE_API AssetEditorTabComponent
{
    TEString Title;
    TEString DockTitle;
    TEString AssetPath;
    TEString AssetType;
    AssetHandle LoadedAssetHandle = NullAssetHandle;
    bool Dirty = false;
    bool GraphViewActive = false;
    uint32_t DockNodeId = 0;
    bool Open = true;
    uint64_t LastFocusFrame = 0;
};

enum EAssetEditorTrait : uint32_t
{
    EAssetEditorTrait_None = 0u,
    EAssetEditorTrait_ReflectedProperties = 1u << 0,
    EAssetEditorTrait_DataAssetProperties = 1u << 1,
    EAssetEditorTrait_TScriptDualView = 1u << 2,
    EAssetEditorTrait_CurveCanvas = 1u << 3,
    EAssetEditorTrait_ViewportPreview2D = 1u << 4,
    EAssetEditorTrait_ECSTree = 1u << 5
};

struct TE_API AssetEditorStatusInfo
{
    uint32_t ErrorCount = 0;
    uint32_t WarningCount = 0;
    float32 ValidateMs = 0.0f;
    TEString LastSavedTime;
    uint64_t FileSizeBytes = 0;
    TEArray<TEPair<TEString, TEString>> Metrics;
};

struct TE_API AssetEditorDescriptorComponent
{
    TEString AssetType;
    TEString Extension = ".teasset";
    TEString Category = "General";
    TEString Description;
    TEString ReflectedTypeName;
    uint32_t Traits = EAssetEditorTrait_None;
    UIDockZone DefaultDockZone = UIDockZone::Center;
    int32_t Priority = 100;
    bool AutoSynthesized = false;
    bool SupportsGraphView = false;
    bool SupportsReimport = false;
    TEString ImportHeaderLabel;
    TEArray<TEString> ImportExtensions;

    TEFunction<bool(const TEString &sourceExt)> CanImportExtensionFn;
    TEFunction<TEString(const TEString &sourceExt)> ImportTargetExtensionFn;
    TEFunction<TEString(const TEString &name)> CreateDefaultTemplateFn;
    TEFunction<void *(AssetWorld &world, AssetHandle handle)> ResolveReflectedDataFn;
    TEFunction<void(AssetEditorTabComponent &tab)> DrawToolbarExtraFn;
    TEFunction<void(AssetEditorTabComponent &tab)> DrawEditorFn;
    TEFunction<void(AssetEditorTabComponent &tab)> OnRenderFn;
    TEFunction<bool(AssetEditorTabComponent &tab)> SaveFn;
    TEFunction<bool(const TEString &assetPath, bool enabled)> SetGraphViewModeFn;
    TEFunction<TEArray<TEString>()> EnumerateViewStatesFn;
    TEFunction<bool(const TEString &assetPath, const TEString &stateId)> SetViewStateFn;
    TEFunction<void(const TEString &assetPath)> OnCloseTabFn;
    TEFunction<void()> OnShutdownFn;
    TEFunction<void(UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)> DrawIconFn;
    TEFunction<bool(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min, const TEVector2 &max)>
        DrawThumbnailFn;
    TEFunction<void(AssetImportConfig &config)> InitImportConfigFn;
    TEFunction<void(AssetImportConfig &config)> DrawImportSettingsFn;
    TEFunction<void(const TEString &assetPath)> ContextMenuFn;
    TEFunction<TEOption<UITheme>()> CustomThemeFn;
    TEFunction<AssetEditorStatusInfo(AssetEditorTabComponent &tab)> GetStatusInfoFn;

    bool SupportsImportExtension(const TEString &sourceExt) const
    {
        if (CanImportExtensionFn)
            return CanImportExtensionFn(sourceExt);
        for (size_t i = 0; i < ImportExtensions.Num(); ++i)
        {
            if (ImportExtensions[i].Equals(sourceExt, ESearchCase::IgnoreCase))
                return true;
        }
        return false;
    }
};

struct TE_API SettingsPageComponent
{
    ESettingsScope Scope = ESettingsScope::Editor;
    TEString PageId;
    TEString Category = "General";
    TEString DisplayName;
    TEString Tooltip;
    int32_t Order = 100;
    bool RequiresRestart = false;

    // Zero-UI Reflection Binding: when CustomDrawFn is empty, EditorSettingsSystem renders via TEPropertyDrawerRegistry
    TETypeId TargetStructTypeId = TE_INVALID_TYPE_ID;
    void *TargetDataPtr = nullptr;
    TEFunction<void()> OnChangedFn;
    TEFunction<void()> ResetToDefaultsFn;

    // Optional bespoke UI override (e.g. live theme swatches or keybind remapper)
    TEFunction<void()> CustomDrawFn;
};

struct TE_API EditorDockStateComponent
{
    uint32_t RootDockSpaceId = 1u;
    uint32_t MainDockNodeId = 0u;
    uint32_t SlotNodeIds[6] = {0u, 0u, 0u, 0u, 0u, 0u};
    TEVector2 LastViewportSize{0.0f, 0.0f};
    bool LayoutInitialized = false;
};

struct TE_API EditorWindowRectComponent
{
    TEString WindowId;
    UIRect Rect{100.0f, 100.0f, 480.0f, 360.0f};
    bool Collapsed = false;
    float ExpandedHeight = 360.0f;
};

struct TE_API EditorOverlayComponent
{
    TEString OverlayId;
    int32_t Priority = 100;
    bool Active = false;
    TEFunction<void()> DrawFn;
};

struct TE_API EditorModalComponent
{
    TEString ModalId;
    TEString Title;
    int32_t Priority = 100;
    TEFunction<bool()> IsOpenFn;
    TEFunction<void()> DrawFn;
    TEFunction<void(const TEString &subState)> OpenForCaptureFn;
    TEFunction<void()> CloseForCaptureFn;
    TEFunction<TEArray<TEString>()> EnumerateSubStatesFn;
};

TE_ENUM()
enum class EUICaptureCategory : uint8_t
{
    Screen = 0,
    Panel,
    FloatingPanel,
    SettingsPage,
    Modal,
    Mode,
    SubMode,
    AssetEditor,
    Popup
};

struct TE_API UICaptureTargetDesc
{
    TEString TargetId;
    EUICaptureCategory Category = EUICaptureCategory::Screen;
    TEString Description;
    uint32_t WarmupFrames = 4u;
    bool SupportsInputAudit = false;
    TEFunction<bool(const TEString &subState)> PrepareFn;
    TEFunction<void()> RestoreFn;
    TEFunction<TEArray<TEString>()> EnumerateSubStatesFn;
};

// =============================================================================
// High-Value POD Replacements for Legacy OOP Registries
// =============================================================================

/// Flat Drag & Drop rule table (replaces IDragDropHandler + 5 subclasses + DragDropRegistry)
struct TE_API DragDropRule
{
    TEString RuleId;
    TEString PayloadType = "*";
    TEString TargetContext = "*";
    int32_t Priority = 0;
    TEFunction<bool(const void *payloadData, size_t size)> CanDropFn;
    TEFunction<void(const void *payloadData, size_t size)> OnDropFn;
    // Context-aware overloads (contextPtr = const DragDropContext*, payloadPtr = const DragDropPayload*)
    TEFunction<bool(const void *contextPtr, const void *payloadPtr)> CanDropCtxFn;
    TEFunction<bool(const void *contextPtr, const void *payloadPtr)> OnDropCtxFn;
    TEFunction<TEString(const void *contextPtr, const void *payloadPtr)> TooltipCtxFn;
};

/// Flat Undo / Redo ring-buffer entry (replaces IEditorCommand subclasses)
struct TE_API EditorUndoEntry
{
    TEString Label;
    uint64_t MergeKey = 0;
    uint64_t TimestampMs = 0;
    TEFunction<void()> DoFn;
    TEFunction<void()> UndoFn;
    TEArray<uint8_t> Payload;
};

class TE_API EditorUndoRingBuffer
{
public:
    explicit EditorUndoRingBuffer(size_t maxEntries = 256u) : m_MaxEntries(maxEntries > 0 ? maxEntries : 1u) {}

    void PushAndExecute(EditorUndoEntry entry);
    void PushExecuted(EditorUndoEntry entry);
    bool Undo();
    bool Redo();
    void JumpToIndex(size_t targetIndex);
    bool CanUndo() const { return m_Cursor > 0; }
    bool CanRedo() const { return m_Cursor < m_Entries.Num(); }
    TEString GetNextUndoLabel() const;
    TEString GetNextRedoLabel() const;
    void BreakMergeChain() { m_MergeBroken = true; }
    void Clear();

    void SetMaxEntries(size_t maxEntries);
    size_t GetMaxEntries() const { return m_MaxEntries; }
    void SetMergeWindowMs(uint64_t windowMs) { m_MergeWindowMs = windowMs; }
    uint64_t GetMergeWindowMs() const { return m_MergeWindowMs; }
    void SetOnChanged(TEFunction<void()> callback) { m_OnChanged = TEMove(callback); }

    size_t Count() const { return m_Entries.Num(); }
    size_t Cursor() const { return m_Cursor; }
    const TEArray<EditorUndoEntry> &Entries() const { return m_Entries; }

private:
    TEArray<EditorUndoEntry> m_Entries;
    size_t m_Cursor = 0;
    size_t m_MaxEntries = 256u;
    uint64_t m_MergeWindowMs = 1500u;
    bool m_MergeBroken = false;
    TEFunction<void()> m_OnChanged;
};

/// Flat Savable entry attached to open tabs/scenes (replaces ISavable / EditorSaveManager)
struct TE_API EditorSavableComponent
{
    TEString Id;
    TEString DisplayName;
    TEString Type;
    TEString Path;
    bool Dirty = false;
    TEFunction<bool()> IsDirtyFn;
    TEFunction<void(bool)> SetDirtyFn;
    TEFunction<bool()> SaveFn;

    bool IsDirty() const { return IsDirtyFn ? IsDirtyFn() : Dirty; }
    void SetDirty(bool dirty)
    {
        Dirty = dirty;
        if (SetDirtyFn)
            SetDirtyFn(dirty);
    }
    bool Save() const { return SaveFn ? SaveFn() : false; }
};

/// Plain Viewport Client descriptor (replaces IViewportClient + 2 subclasses)
struct TE_API ViewportClientDesc
{
    TEString Id;
    bool AutoCapture = false;
    bool IsGameplayViewport = false;
    bool WantsEditorGrid = true;
    bool WantsEditorGizmos = true;
    bool WantsEditorOverlays = true;
    TEFunction<void()> OnActivateFn;
    TEFunction<void()> OnDeactivateFn;
    TEFunction<void(float dt, const InputSurface &surface)> OnUpdateFn;
    TEFunction<bool(const InputSurface &surface)> OnViewportClickFn;
    TEFunction<void(UIDrawList &dl, const InputSurface &surface)> OnOverlayFn;
};

/// Flat CLI Command descriptor (replaces ICLICommand subclasses)
struct TE_API CLICommandDesc
{
    TEString Name;
    TEString Description;
    TEString ArgsSchema;
    TEFunction<int32_t(const TEArray<TEString> &args)> ExecuteFn;
};
