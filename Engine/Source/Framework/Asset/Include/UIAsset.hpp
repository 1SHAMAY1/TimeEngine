#pragma once

#include "Asset.hpp"
#include "AssetComponentContainer.hpp"
#include "DataAsset.hpp"
#include "UIDPIScaler.hpp"
#include "UIWidget.hpp"
#include "Widgets/UIContainers.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TESet.hpp"

struct UIAssetVariableDef
{
    TEString Name = "NewVar";
    DataPropertyValue Value;
};

struct UIAssetViewModelRef
{
    TEString Alias = "VM";    // Binding prefix, e.g. "Player" -> "Player.Health"
    TEString PathOrType = ""; // ViewModelAsset (.teasset) path OR registered C++ TEViewModel type name
    bool bIsAsset = true;     // true = ViewModelAsset (.teasset), false = C++ TEViewModelRegistry
};

struct UIWidgetNodeDef
{
    TEString Type = "UIBorder"; // Any widget type registered in UIWidgetRegistry
    TEString ID = "Widget";
    TEVector2 Position = {0.0f, 0.0f};
    TEVector2 Size = {140.0f, 36.0f};
    TEString Text = "";
    TEVector4 Color = {1.0f, 1.0f, 1.0f, 1.0f};
    float Value = 0.0f;
    float MinValue = 0.0f;
    float MaxValue = 1.0f;
    int ParentIndex = -1;

    // Common UI & Layout properties (9-slice is always active when textured; [0,0,0,0] = full image)
    UICanvasSlot CanvasSlot;
    UIMargin Padding = {8.0f, 8.0f, 8.0f, 8.0f};
    UIMargin NineSliceMargins;
    uint32_t TextureID = 0;
    TEString TexturePath = "";
    TEString SubWidgetAssetPath = "";              // Composable UserWidget (.teasset) CDO reference (e.g., HealthBar.teasset)
    TEArray<UIAssetVariableDef> InstanceOverrides; // Per-instance overrides over SubWidget's CDO variables
    TEString InputActionName = "";
    TEString TScriptPath = "";
    TEArray<UIBindingEntry> Bindings;
};

TE_CLASS()
class TE_API UIAsset : public Asset
{
public:
    GENERATED_BODY(UIAsset)

    UIAsset();
    UIAsset(const TEString &name);
    virtual ~UIAsset() override = default;

    void EnsureDefaultComponents();

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultIconPath() const override { return "Resources/Editor/Icons/Assets/2D/UIAssetIcon.png"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    const TEArray<UIWidgetNodeDef> &GetNodes() const { return m_Nodes; }
    TEArray<UIWidgetNodeDef> &GetNodesMutable() { return m_Nodes; }
    void AddNode(const UIWidgetNodeDef &node) { m_Nodes.Add(node); }
    void ClearNodes() { m_Nodes.Clear(); }

    // UIAsset-owned local variable container (UI-only, accessible in TScript)
    TEArray<UIAssetVariableDef> &GetVariablesMutable() { return m_Variables; }
    const TEArray<UIAssetVariableDef> &GetVariables() const { return m_Variables; }

    // Optional attached ViewModels (0, 1, or many ViewModelAsset .teasset files / C++ TEViewModel subclasses)
    TEArray<UIAssetViewModelRef> &GetAttachedViewModelsMutable() { return m_AttachedViewModels; }
    const TEArray<UIAssetViewModelRef> &GetAttachedViewModels() const { return m_AttachedViewModels; }

    void SetDefaultViewModelType(const TEString &typeName) { m_DefaultViewModelType = typeName; }
    const TEString &GetDefaultViewModelType() const { return m_DefaultViewModelType; }

    const TEString &GetTScriptSource() const { return m_TScriptSource; }
    void SetTScriptSource(const TEString &source) { m_TScriptSource = source; }

    TEArray<UIBindingEntry> &GetBindingsMutable() { return m_Bindings; }
    const TEArray<UIBindingEntry> &GetBindings() const { return m_Bindings; }
    void AddBinding(const UIBindingEntry &entry) { m_Bindings.Add(entry); }

    UIDPIScaleSettings GetDPIScaleSettings() const
    {
        UIDPIScaleSettings settings;
        settings.ReferenceResolution = m_DesignResolution;
        settings.ScaleRule = m_DPIScaleRule;
        return settings;
    }

    // Lazy ECS component container (non-DataAsset hierarchy)
    AssetComponentContainer &GetComponentContainer() { return m_Components; }
    const AssetComponentContainer &GetComponentContainer() const { return m_Components; }

    TERef<UIWidget> InstantiateWidgetTree(int recursionDepth = 0, const TESet<TEString> *visitedPaths = nullptr) const;

    // Gameplay Widget Factory API (usable from C++ and TScript)
    static TERef<UIWidget> CreateWidget(const TEString &uiAssetPath);

    const UIInputConfig &GetInputConfig() const { return m_InputConfig; }
    void SetInputConfig(const UIInputConfig &config) { m_InputConfig = config; }

    TE_PROPERTY(DisplayName = "Input Config", Category = "UI")
    UIInputConfig m_InputConfig;

    TE_PROPERTY(DisplayName = "Default ViewModel", Category = "UI")
    TEString m_DefaultViewModelType = ""; // Empty = None (zero ViewModel overhead by default)

    TE_PROPERTY(DisplayName = "Design Resolution", Category = "UI")
    TEVector2 m_DesignResolution = TEVector2(1920.0f, 1080.0f);

    TE_PROPERTY(DisplayName = "DPI Scale Rule", Category = "UI")
    EUIDPIScaleRule m_DPIScaleRule = EUIDPIScaleRule::ShortestSide;

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewUIAsset";
    TEString m_AssetTypeName = "UIAsset";
    TEString m_Description = "TimeEngine UI Layout Asset";
    TEArray<UIWidgetNodeDef> m_Nodes;
    TEArray<UIAssetVariableDef> m_Variables;
    TEArray<UIAssetViewModelRef> m_AttachedViewModels;
    TEArray<UIBindingEntry> m_Bindings;
    TEString m_TScriptSource;
    AssetComponentContainer m_Components;
};
