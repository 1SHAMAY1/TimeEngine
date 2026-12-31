#pragma once

#include "PreRequisites.h"
#include "Editor/ECS/EditorComponents.hpp"
#include "Math/TECurve.hpp"

class DataAsset;

// =============================================================================
// Tier 0 — Zero-Code Automatic Reflection Asset Editor Trait
// Operates directly on AssetWorld components via AssetTypeRegistry + TEReflectionRegistry.
// =============================================================================
class TE_API ReflectedAssetTrait
{
public:
    static void Draw(AssetEditorTabComponent &tab, const AssetEditorDescriptorComponent &desc);
    static bool Save(AssetEditorTabComponent &tab);
    static AssetEditorDescriptorComponent BuildDescriptor(const TEString &assetType, const TEString &reflectedTypeName,
                                                          const TEString &category = "General",
                                                          const TEString &description = "",
                                                          const TEString &iconKey = "");
};

// =============================================================================
// Tier 1 — Stateless DataAsset Property Editor Trait (replaces DataAssetEditor base)
// =============================================================================
struct TE_API DataAssetTraitConfig
{
    TEString AssetType = "DataAsset";
    TEString Category = "Data";
    TEString Description = "Generic typed property data asset";
    TEString IconKey = "Assets/Data/DataAssetIcon";
    bool SupportsReimport = false;
    TEArray<TEString> ImportExtensions;
    TETypePickerFilter TypeFilter;

    TEFunction<TEString(const TEString &name)> CreateDefaultTemplateFn;
    TEFunction<void(DataAsset &asset)> PopulateDefaultsFn;
    TEFunction<void(AssetEditorTabComponent &tab)> OnDrawPreviewFn;
    TEFunction<void(AssetEditorTabComponent &tab)> OnDrawCustomPanelFn;
    TEFunction<void(const TEString &assetPath)> OnCloseTabFn;
    TEFunction<void(UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)> DrawIconFn;
    TEFunction<bool(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min, const TEVector2 &max)>
        DrawThumbnailFn;
    TEFunction<bool(const TEString &sourceExt)> CanImportExtensionFn;
    TEFunction<TEString(const TEString &sourceExt)> ImportTargetExtensionFn;
    TEFunction<void(AssetImportConfig &config)> InitImportConfigFn;
    TEFunction<void(AssetImportConfig &config)> DrawImportSettingsFn;
    TEFunction<void(const TEString &assetPath)> ContextMenuFn;
    TEFunction<TEOption<UITheme>()> CustomThemeFn;
};

class TE_API DataAssetTrait
{
public:
    static void Draw(AssetEditorTabComponent &tab, const DataAssetTraitConfig &cfg);
    static bool Save(AssetEditorTabComponent &tab);
    static void CloseTab(const TEString &assetPath);
    static void ClearAllStates();
    static void PopulateGenericDefaults(DataAsset &asset);
    static AssetEditorDescriptorComponent BuildDescriptor(const DataAssetTraitConfig &cfg);
};

// =============================================================================
// Tier 1 — Stateless Curve Canvas Trait (replaces CurveAssetEditorBase)
// =============================================================================
struct CurveChannelDesc
{
    TEString Name;
    TEColor Color;
    TECurveFloat *Curve = nullptr;
};

struct CurveEditorTabState
{
    int32 SelectedChannel = 0;
    int32 SelectedKey = 0;
    int32 DraggingChannel = -1;
    int32 DraggingKey = -1;
    int32 DraggingTangent = 0; // 0 = none, 1 = arrive, 2 = leave
    bool ChannelVisible[4] = {true, true, true, true};
    bool ViewInitialized = false;
    float32 ViewMinT = 0.0f;
    float32 ViewMaxT = 1.0f;
    float32 ViewMinV = -0.1f;
    float32 ViewMaxV = 1.1f;
};

class TE_API CurveCanvasTrait
{
public:
    static CurveEditorTabState &GetTabState(const TEString &assetPath);
    static void CloseTab(const TEString &assetPath);
    static void ClearAllStates();
    static bool DrawWorkspace(AssetEditorTabComponent &tab, const TEString &title,
                              TEArray<CurveChannelDesc> &channels,
                              const TECurveColor *colorGradientPreview = nullptr,
                              const TEFunction<bool(AssetEditorTabComponent &)> &saveFn = nullptr);
};
