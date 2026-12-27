#pragma once
#include "Core.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "AssetManager.hpp"

struct EditorTab
{
    TEString Title;
    TEString AssetPath;
    TEString Type;
    AssetHandle LoadedAssetHandle = NullAssetHandle;
};

class TE_API AssetEditor
{
public:
    virtual ~AssetEditor() = default;
    virtual TEString GetAssetType() const = 0;
    TEString GetAssetExtension() const { return ".teasset"; }
    virtual TEString GetAssetCategory() const { return "General"; }
    virtual TEString GetAssetDescription() const { return ""; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const { return ""; }
    virtual void DrawEditor(EditorTab &tab) = 0;
    virtual void OnRender(EditorTab &tab) { (void)tab; }
    virtual bool SaveTab(EditorTab &tab)
    {
        if (tab.LoadedAssetHandle != NullAssetHandle && AssetWorld::Get().HasAssetEntity(tab.LoadedAssetHandle))
        {
            return AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath);
        }
        return false;
    }
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const {}
    // Optional live preview thumbnail for Content Browser tiles. Return true if drawn.
    // Future engine and plugin editors override this without modifying ContentBrowserPanel.
    virtual bool DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const
    {
        (void)assetPath;
        (void)min;
        (void)max;
        return false;
    }

    // Decentralized Import & Reimport hooks
    virtual bool CanImportExtension(const TEString &sourceExt) const { return false; }
    virtual TEArray<TEString> GetSupportedImportExtensions() const { return {}; }
    virtual TEString GetImportTargetExtension(const TEString &sourceExt) const { return GetAssetExtension(); }
    virtual void OnInitImportConfig(AssetImportConfig &config) const {}
    virtual void DrawImportSettings(AssetImportConfig &config) {}
    virtual bool SupportsReimport() const { return false; }

    // Optional visual Graph View toggle hooks (implemented by DualViewAssetEditor)
    virtual bool SupportsGraphView() const { return false; }
    virtual bool SetGraphViewMode(const TEString &assetPath, bool enabled)
    {
        (void)assetPath;
        (void)enabled;
        return false;
    }

    // Optional custom right-click context actions for this asset type in Content Browser
    virtual void OnContentBrowserContextMenu(const TEString &assetPath) { (void)assetPath; }
};
