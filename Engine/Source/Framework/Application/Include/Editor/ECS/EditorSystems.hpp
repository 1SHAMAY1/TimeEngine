#pragma once
#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"

/// Pure-ECS Editor Systems driving native ForgeUI (zero OOP registry loops).

class TE_API EditorShortcutSystem
{
public:
    static bool DispatchKey(KeyCode key, KeyModifier mods, const TEString &activeContext);
    static TEString FormatChord(const EditorShortcutComponent &sc);
    static bool RebindShortcut(const TEString &commandId, KeyCode key, KeyModifier mods);
    static bool SaveBindingsToDisk(const TEString &iniPath);
    static bool LoadBindingsFromDisk(const TEString &iniPath);
};

class TE_API EditorBarSystem
{
public:
    static void RenderMenuBar();
    static void RenderToolbar();
    static void RenderViewportOverlays(const TEVector2 &vpMin, const TEVector2 &vpSize);
};

class TE_API EditorPanelSystem
{
public:
    static void RenderPanels(TERef<EditorLayer> editor = nullptr);
    static void RenderOverlays();
};

class TE_API EditorModalSystem
{
public:
    static void RenderModals();
};

class TE_API AssetEditorSystem
{
public:
    static TEString BuildSafeDockTitle(const TEString &assetPath, const TEArray<AssetEditorTabComponent> &existingTabs);
    static AssetEditorTabComponent *OpenAsset(const TEString &assetPath, const TEString &assetType,
                                              AssetHandle handle = NullAssetHandle);
    static void QueueCloseAsset(const TEString &assetPath);
    static void FlushPendingCloses();
    static void CloseAsset(const TEString &assetPath);
    static bool SaveTab(AssetEditorTabComponent &tab);
    static void OnRender();
    static void RenderOpenTabs();
    static TEArray<TEString> CollectSupportedImportExtensions();
};

class TE_API EditorSettingsSystem
{
public:
    static void RenderSettingsPanel(ESettingsScope scope, TEString &searchQuery, int32_t &selectedPageIdx);
    static int32_t FindSortedPageIndex(ESettingsScope scope, const TEString &pageIdOrName);
    static TEArray<TEString> CollectScopePageIds(ESettingsScope scope);
};

class Scene;

class TE_API EditorDragDropSystem
{
public:
    static bool BeginSource(const TEString &type, const void *data, size_t size, const TEString &tooltip = "");
    static bool BeginSourceString(const TEString &type, const TEString &str, const TEString &tooltip = "");
    static bool BeginSourcePathArray(const TEArray<TEString> &paths, const TEString &tooltip = "");
    static bool BeginSourceEntity(uint64_t entityId, const TEString &entityName = "");
    static bool BeginSourceEntityArray(const TEArray<uint64_t> &entityIds, const TEString &tooltip = "");
    static bool ExecuteTarget(const TEString &targetContextId, void *userData = nullptr,
                              TERef<EditorLayer> editor = nullptr, const TEString &allowedPayloadType = "");
    static void DrawDropTargetHighlight(const TEVector2 &min, const TEVector2 &max, bool isValid,
                                        float rounding = 4.0f);

    static TEArray<uint8_t> EncodeStringArray(const TEArray<TEString> &strings);
    static TEArray<TEString> DecodeStringArray(const void *data, size_t size);
    static TEArray<uint8_t> EncodeEntityArray(const TEArray<uint64_t> &entities);
    static TEArray<uint64_t> DecodeEntityArray(const void *data, size_t size);
    static bool ValidateExtension(const TEString &path, const TEString &expectedExtensions);
    static bool IsDescendantOf(TERef<Scene> scene, uint64_t candidateChildId, uint64_t candidateParentId);
};
