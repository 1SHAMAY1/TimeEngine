#pragma once

#include "PreRequisites.h"
#include "AssetComponentContainer.hpp"
#include "DataAsset.hpp"
#include "UIDPIScaler.hpp"
#include "UIAnchor.hpp"
#include "UIBindingTypes.hpp"
#include "UIInputConfig.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TESet.hpp"

class EntityManager;

struct UIAssetVariableDef
{
    TEString Name = "NewVar";
    DataPropertyValue Value;
};

struct UIAssetViewModelRef
{
    TEString Alias = "VM";    // Binding prefix, e.g. "Player" -> "Player.Health"
    TEString PathOrType = ""; // ViewModelAsset (.teasset) path OR reflected ECS Component name
    bool bIsAsset = true;     // true = ViewModelAsset (.teasset), false = Reflected ECS Component
};

TE_CLASS()
class TE_API UIAsset
{
public:
    GENERATED_BODY(UIAsset)

    UIAsset();
    explicit UIAsset(const TEString &name);
    ~UIAsset() = default;

    void EnsureDefaultComponents();

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    bool LoadFromFile(const TEString &path);
    bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

    // UIAsset-owned local variable container (populates HUDDataStoreComponent when non-empty)
    TEArray<UIAssetVariableDef> &GetVariablesMutable() { return m_Variables; }
    const TEArray<UIAssetVariableDef> &GetVariables() const { return m_Variables; }

    // Optional attached Data Stores / Reflected ECS Component sources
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

    // Pure-ECS component hierarchy container (single source of truth)
    AssetComponentContainer &GetComponentContainer() { return m_Components; }
    const AssetComponentContainer &GetComponentContainer() const { return m_Components; }

    /// Spawns this UIAsset directly into pure-ECS HUD entities in em (zero UIWidget allocations).
    uint64_t SpawnIntoECS(EntityManager &em, uint64_t parentEntity = 0, int recursionDepth = 0,
                          const TESet<TEString> *visitedPaths = nullptr) const;

    /// Gameplay UI Factory API (loads from disk and spawns pure-ECS HUD entities into em).
    static uint64_t SpawnAssetIntoECS(EntityManager &em, const TEString &uiAssetPath, uint64_t parentEntity = 0);

    /// Recursively destroys a spawned HUD entity tree from em.
    static void DespawnFromECS(EntityManager &em, uint64_t rootEntity);

    const UIInputConfig &GetInputConfig() const { return m_InputConfig; }
    void SetInputConfig(const UIInputConfig &config) { m_InputConfig = config; }

    TE_PROPERTY(DisplayName = "Input Config", Category = "UI")
    UIInputConfig m_InputConfig;

    TE_PROPERTY(DisplayName = "Default Data Source", Category = "UI")
    TEString m_DefaultViewModelType = ""; // Empty = None (zero HUDDataStoreComponent overhead by default)

    TE_PROPERTY(DisplayName = "Design Resolution", Category = "UI")
    TEVector2 m_DesignResolution = TEVector2(1920.0f, 1080.0f);

    TE_PROPERTY(DisplayName = "DPI Scale Rule", Category = "UI")
    EUIDPIScaleRule m_DPIScaleRule = EUIDPIScaleRule::ShortestSide;

private:
    TEString m_Name = "NewUIAsset";
    TEArray<UIAssetVariableDef> m_Variables;
    TEArray<UIAssetViewModelRef> m_AttachedViewModels;
    TEArray<UIBindingEntry> m_Bindings;
    TEString m_TScriptSource;
    AssetComponentContainer m_Components;
};
