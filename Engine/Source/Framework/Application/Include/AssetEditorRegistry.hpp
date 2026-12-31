#pragma once
#include "Editor/ECS/EditorComponents.hpp"
#include "GameplayUtils.hpp"

class TE_API AssetEditorRegistry
{
public:
    static void Init();

    // Pure-ECS descriptor API (zero OOP virtuals)
    static AssetEditorDescriptorComponent *FindDescriptor(const TEString &assetType);
    static AssetEditorDescriptorComponent *FindDescriptorForPath(const TEString &path);
    static AssetEditorDescriptorComponent *FindDescriptorForImportExtension(const TEString &sourceExt);
    static const TEArray<AssetEditorDescriptorComponent> &GetRegisteredDescriptors();

    static TEString ReadAssetTypeHeader(const TEString &path);
    static bool DrawAssetIcon(const TEString &assetType, const TEVector2 &min, const TEVector2 &max);
    static void OpenAsset(const TEString &assetPath, const TEString &explicitAssetType = "");
    static void CloseAsset(const TEString &assetPath);
    static void MarkAssetDirty(const TEString &assetPath, bool dirty = true);
    static bool IsAssetDirty(const TEString &assetPath);
    static bool HasOpenTab(const TEString &assetPath);
    static void OpenAssetPicker(const TEString &targetDirectory);

    static void SetDefaultDockID(uint32 dockId);
    static void OnRender();
    static void OnTimeGUIRender();
    static void Clear();

    // Decentralized Import Dialog
    static TEString BuildImportFileDialogFilter();
    static void OpenImportDialog(const TEString &targetDirectory, const TEString &sourceFilePath = "");
    static void OpenBatchImportDialog(const TEString &targetDirectory, const TEArray<TEString> &sourceFilePaths);
};
