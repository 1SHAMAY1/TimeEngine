#pragma once
#include "AssetEditor.hpp"
#include "GameplayUtils.hpp"

class TE_API AssetEditorRegistry
{
public:
    static void Init();
    static void Register(TERef<AssetEditor> editor);
    static TERef<AssetEditor> GetEditor(const TEString &assetType);
    static TERef<AssetEditor> GetEditorForPath(const TEString &path);
    static TEString ReadAssetTypeHeader(const TEString &path);
    static TEArray<TERef<AssetEditor>> GetRegisteredEditors();
    static bool DrawAssetIcon(const TEString &assetType, const TEVector2 &min, const TEVector2 &max);
    static void OpenAsset(const TEString &assetPath, const TEString &explicitAssetType = "");
    static void CloseAsset(const TEString &assetPath);
    static void MarkAssetDirty(const TEString &assetPath, bool dirty = true);
    static bool IsAssetDirty(const TEString &assetPath);
    static void OpenAssetPicker(const TEString &targetDirectory);

    static void SetDefaultDockID(uint32 dockId);
    static void OnRender();
    static void OnTimeGUIRender();
    static void Clear();

    // Decentralized Import Dialog
    static TERef<AssetEditor> GetEditorForImportExtension(const TEString &sourceExt);
    static TEString BuildImportFileDialogFilter();
    static void OpenImportDialog(const TEString &targetDirectory, const TEString &sourceFilePath = "");
    static void OpenBatchImportDialog(const TEString &targetDirectory, const TEArray<TEString> &sourceFilePaths);

private:
    friend class AssetTabSavable;
    static TEMap<TEString, TERef<AssetEditor>> &GetEditorsMap();
    static TEArray<EditorTab> &GetOpenTabs();
};

template <typename T> struct AssetEditorAutoRegister
{
    AssetEditorAutoRegister() { AssetEditorRegistry::Register(CreateRef<T>()); }
};

#define TE_REGISTER_ASSET_EDITOR(EditorClass) inline AssetEditorAutoRegister<EditorClass> s_AutoRegister_##EditorClass;
