#pragma once
#include "PreRequisites.h"
#include "Editor/ECS/EditorComponents.hpp"

class EditorLayoutManager;
class UIIconAtlas;
class VCSManager;
class LocalHistoryManager;
class MultiplayerPIELauncher;

/// Unified Pure-ECS EditorWorld storing all editor commands, shortcuts, panels,
/// modes, asset editors, settings pages, drag-drop rules, savables, undo ring-buffer,
/// viewport clients, input processors, CLI descriptors, and editor shell resources.
class TE_API EditorWorld
{
public:
    EditorWorld();
    ~EditorWorld();
    EditorWorld(const EditorWorld &) = delete;
    EditorWorld &operator=(const EditorWorld &) = delete;

    static EditorWorld &Get();

    // World-owned editor shell resources (deterministic init/shutdown lifecycle)
    static void BindActiveResources();
    static void ShutdownResources();
    static EditorLayoutManager &GetLayout();
    static UIIconAtlas &GetIconAtlas();
    static VCSManager &GetVCS();
    static LocalHistoryManager &GetLocalHistory();
    static MultiplayerPIELauncher &GetPIELauncher();

    // Commands & Shortcuts (single source of truth for Shortcuts, Menubar, Toolbar, Overlays)
    static void RegisterCommand(const EditorCommandComponent &cmd);
    static void UnregisterCommand(const TEString &id);
    static EditorCommandComponent *FindCommand(const TEString &id);
    static TEArray<EditorCommandComponent> &GetCommands();

    // Decentralized Editor Session Contributors (Menubar/Toolbar/Shortcut registrars)
    static void RegisterSessionContributor(const EditorSessionContributorDesc &desc);
    static void UnregisterSessionContributor(const TEString &id);
    static void PopulateSessionContributors(TERef<EditorLayer> editor);
    static bool DispatchSessionShortcut(const TEString &shortcutId, TERef<EditorLayer> editor);
    static TEArray<EditorSessionContributorDesc> &GetSessionContributors();

    // Panels
    static void RegisterPanel(const EditorPanelComponent &panel);
    static void UnregisterPanel(const TEString &panelId);
    static EditorPanelComponent *FindPanel(const TEString &panelId);
    static bool IsPanelOpen(const TEString &panelId);
    static void SetPanelOpen(const TEString &panelId, bool open);
    static void TogglePanelOpen(const TEString &panelId);
    static void AttachPanels();
    static bool DispatchPanelShortcut(const TEString &shortcutId, TERef<EditorLayer> editor);
    static bool CanRevealAssetInPanel();
    static bool RevealAssetInPanel(const TEString &assetPath);
    static void ResetPanelsToDefault();
    static TEArray<EditorPanelComponent> &GetPanels();

    // Editor Modes (also hosts Sprite Editor submodes)
    static void RegisterMode(const EditorModeComponent &mode);
    static void UnregisterMode(const TEString &modeId);
    static EditorModeComponent *FindMode(const TEString &modeId);
    static TEArray<EditorModeComponent> &GetModes();
    static void SetActiveMode(const TEString &modeId);
    static EditorModeComponent *GetActiveMode();
    static const TEString &GetActiveModeId();

    // Asset Editors & Open Tabs (Unified 3-Tier Pure-ECS Catalog)
    static void RegisterAssetEditor(const AssetEditorDescriptorComponent &desc);
    static void UnregisterAssetEditor(const TEString &assetType);
    static void EnsureTier0AssetEditors();
    static AssetEditorDescriptorComponent *FindAssetEditor(const TEString &assetType);
    static AssetEditorDescriptorComponent *FindAssetEditorForPath(const TEString &path);
    static AssetEditorDescriptorComponent *FindAssetEditorByImportExt(const TEString &ext);
    static TEArray<AssetEditorDescriptorComponent> &GetAssetEditors();
    static TEArray<AssetEditorTabComponent> &GetOpenAssetTabs();

    // Decentralized Type Picker Extensions (plugins append supported parameter types without editing Engine/)
    static void ExtendAssetParamTypes(const TEString &assetType, const TEString &typeName);
    static TEArray<TEString> GetExtendedAssetParamTypes(const TEString &assetType);
    static void ClearAssetParamTypeExtensions();

    // Unified Editor & Project Settings Pages (Scope = Editor | Project | User | Plugin)
    static void RegisterSettingsPage(const SettingsPageComponent &page);
    static void UnregisterSettingsPage(const TEString &pageId);
    static SettingsPageComponent *FindSettingsPage(const TEString &pageId);
    static TEArray<SettingsPageComponent> &GetSettingsPages();

    // Dock State, Window Rects, Deferred Overlays & Top-Most Modals
    static EditorDockStateComponent &GetDockState();
    static TEArray<EditorWindowRectComponent> &GetWindowRects();
    static void RegisterOverlay(const EditorOverlayComponent &overlay);
    static void UnregisterOverlay(const TEString &overlayId);
    static TEArray<EditorOverlayComponent> &GetOverlays();

    static void RegisterModal(const EditorModalComponent &modal);
    static void UnregisterModal(const TEString &modalId);
    static EditorModalComponent *FindModal(const TEString &modalId);
    static TEArray<EditorModalComponent> &GetModals();
    static bool IsAnyModalOpen();

    // Decentralized UI Capture Targets (custom screens, popups, plugin surfaces)
    static void RegisterCaptureTarget(const UICaptureTargetDesc &target);
    static void UnregisterCaptureTarget(const TEString &targetId);
    static UICaptureTargetDesc *FindCaptureTarget(const TEString &targetId);
    static TEArray<UICaptureTargetDesc> &GetCaptureTargets();

    // Drag-Drop Rules (POD table — priority-sorted descending, wildcard "*" supported)
    static void RegisterDragDropRule(const DragDropRule &rule);
    static void UnregisterDragDropRule(const TEString &ruleId);
    static void ClearDragDropRules();
    static const DragDropRule *FindDragDropRule(const TEString &payloadType, const TEString &targetContext,
                                                const void *contextPtr = nullptr, const void *payloadPtr = nullptr,
                                                const void *rawData = nullptr, size_t rawSize = 0);
    static bool DispatchDragDrop(const TEString &payloadType, const TEString &targetContext, const void *data,
                                 size_t size, bool executeDrop = true);
    static bool DispatchDragDropWithContext(const TEString &payloadType, const TEString &targetContext,
                                            const void *contextPtr, const void *payloadPtr, bool executeDrop = true);
    static TEArray<DragDropRule> &GetDragDropRules();

    // Flat Undo/Redo Ring Buffer
    static EditorUndoRingBuffer &GetUndoHistory();

    // Savables (replaces legacy ISavable / EditorSaveManager)
    static void RegisterSavable(const EditorSavableComponent &savable);
    static void UnregisterSavable(const TEString &id);
    static EditorSavableComponent *FindSavable(const TEString &id);
    static TEArray<EditorSavableComponent> GetDirtySavables();
    static bool HasUnsavedChanges();
    static size_t GetDirtyCount();
    static void SetActiveSavableId(const TEString &id);
    static const TEString &GetActiveSavableId();
    static bool SaveActive();
    static bool SaveById(const TEString &id);
    static bool SaveAllDirty();
    static void ClearSavables();
    static TEArray<EditorSavableComponent> &GetSavables();

    // Auto-Save Metronome
    static void UpdateAutoSave(float dt);
    static void SetAutoSaveEnabled(bool enabled);
    static void SetAutoSaveInterval(float seconds);
    static bool IsAutoSaveEnabled();

    // Save Prompt Dispatch (UI modal hooks registered by SaveAllToolbarOverlay)
    static void RequestSavePrompt(bool isAppExit = false);
    static void RequestSavePromptWithAction(TEFunction<void()> onProceed);
    static void SetSavePromptCallback(TEFunction<void(bool)> onRequest);
    static void SetSavePromptWithActionCallback(TEFunction<void(TEFunction<void()>)> onRequest);

    // Viewport Clients
    static void RegisterViewportClient(const ViewportClientDesc &desc);
    static void SetActiveViewportClient(const TEString &id);
    static ViewportClientDesc *GetActiveViewportClient();

    // Priority-Sorted Input Processors
    static void RegisterInputProcessor(const InputProcessorDesc &proc);
    static void UnregisterInputProcessor(const TEString &name);
    static TEArray<InputProcessorDesc> &GetInputProcessors();

    // Flat CLI Commands
    static void RegisterCLICommand(const CLICommandDesc &cmd);
    static void UnregisterCLICommand(const TEString &name);
    static CLICommandDesc *FindCLICommand(const TEString &name);
    static TEArray<CLICommandDesc> &GetCLICommands();

    static void ClearAll();

private:
    TEArray<EditorCommandComponent> m_Commands;
    TEArray<EditorSessionContributorDesc> m_SessionContributors;
    TEArray<EditorPanelComponent> m_Panels;
    TEArray<EditorModeComponent> m_Modes;
    TEString m_ActiveModeId;
    TEArray<AssetEditorDescriptorComponent> m_AssetEditors;
    TEArray<AssetEditorTabComponent> m_OpenTabs;
    TEMap<TEString, TEArray<TEString>> m_AssetParamTypeExtensions;
    TEArray<SettingsPageComponent> m_SettingsPages;
    EditorDockStateComponent m_DockState;
    TEArray<EditorWindowRectComponent> m_WindowRects;
    TEArray<EditorOverlayComponent> m_Overlays;
    TEArray<EditorModalComponent> m_Modals;
    TEArray<UICaptureTargetDesc> m_CaptureTargets;
    TEArray<DragDropRule> m_DragDropRules;
    EditorUndoRingBuffer m_UndoHistory;
    TEArray<EditorSavableComponent> m_Savables;
    TEString m_ActiveSavableId;
    bool m_AutoSaveEnabled = false;
    float m_AutoSaveInterval = 300.0f;
    float m_AutoSaveTimer = 0.0f;
    TEFunction<void(bool)> m_SavePromptCallback;
    TEFunction<void(TEFunction<void()>)> m_SavePromptWithActionCallback;
    TEArray<ViewportClientDesc> m_ViewportClients;
    TEString m_ActiveViewportClientId;
    TEArray<CLICommandDesc> m_CLICommands;

    TEScope<EditorLayoutManager> m_LayoutManager;
    TEScope<UIIconAtlas> m_IconAtlas;
    TEScope<VCSManager> m_VCSManager;
    TEScope<LocalHistoryManager> m_LocalHistory;
    TEScope<MultiplayerPIELauncher> m_PIELauncher;
    bool m_ResourcesBound = false;
};

// Decentralized zero-central-list self-registration macros (place next to each feature/plugin)
#define TE_REGISTER_EDITOR_COMMAND(Name, BuilderFn)                                                                    \
    inline static bool s_TEEditorCmdReg_##Name = []()                                                                  \
    {                                                                                                                  \
        EditorWorld::RegisterCommand(BuilderFn());                                                                     \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_EDITOR_CONTRIBUTOR(Name, BuilderFn)                                                                \
    inline static bool s_TEEditorContribReg_##Name = []()                                                              \
    {                                                                                                                  \
        EditorWorld::RegisterSessionContributor(BuilderFn());                                                          \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_EDITOR_PANEL_DESC(Name, BuilderFn)                                                                 \
    inline static bool s_TEEditorPanelReg_##Name = []()                                                                \
    {                                                                                                                  \
        EditorWorld::RegisterPanel(BuilderFn());                                                                       \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_EDITOR_MODE_DESC(Name, BuilderFn)                                                                  \
    inline static bool s_TEEditorModeReg_##Name = []()                                                                 \
    {                                                                                                                  \
        EditorWorld::RegisterMode(BuilderFn());                                                                        \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_ASSET_EDITOR_DESC(Name, BuilderFn)                                                                 \
    inline static bool s_TEAssetEditorDescReg_##Name = []()                                                            \
    {                                                                                                                  \
        EditorWorld::RegisterAssetEditor(BuilderFn());                                                                 \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_ASSET_EDITOR_EXT(Name, BuilderFn) TE_REGISTER_ASSET_EDITOR_DESC(Name, BuilderFn)

#define TE_REGISTER_SETTINGS_PAGE(Name, BuilderFn)                                                                     \
    inline static bool s_TESettingsPageReg_##Name = []()                                                               \
    {                                                                                                                  \
        EditorWorld::RegisterSettingsPage(BuilderFn());                                                                \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_DRAG_DROP_RULE(Name, BuilderFn)                                                                    \
    inline static bool s_TEDragDropRuleReg_##Name = []()                                                               \
    {                                                                                                                  \
        EditorWorld::RegisterDragDropRule(BuilderFn());                                                                \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_CLI_COMMAND(Name, BuilderFn)                                                                       \
    inline static bool s_TECLICmdReg_##Name = []()                                                                     \
    {                                                                                                                  \
        EditorWorld::RegisterCLICommand(BuilderFn());                                                                  \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_VIEWPORT_CLIENT(Name, BuilderFn)                                                                   \
    inline static bool s_TEViewportClientReg_##Name = []()                                                             \
    {                                                                                                                  \
        EditorWorld::RegisterViewportClient(BuilderFn());                                                              \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_EDITOR_MODAL(Name, BuilderFn)                                                                      \
    inline static bool s_TEEditorModalReg_##Name = []()                                                                \
    {                                                                                                                  \
        EditorWorld::RegisterModal(BuilderFn());                                                                       \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_UI_CAPTURE_TARGET(Name, BuilderFn)                                                                 \
    inline static bool s_TEUICaptureTargetReg_##Name = []()                                                            \
    {                                                                                                                  \
        EditorWorld::RegisterCaptureTarget(BuilderFn());                                                               \
        return true;                                                                                                   \
    }();
