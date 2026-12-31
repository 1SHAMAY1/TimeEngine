#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Panels/ContentBrowserPanel.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Widgets/UISearchBar.hpp"

static void DrawFolderTreeNodes(const TEString &currentDir, TEString &selectedDir)
{
    auto dirs = TEFileSystem::GetDirectories(currentDir);
    for (const auto &subDir : dirs)
    {
        TEString dirName = subDir.GetFilename();
        if (dirName.StartsWith("."))
            continue;

        bool hasSubDirs = !TEFileSystem::GetDirectories(subDir).IsEmpty();
        bool nodeOpen = TimeGUI::TreeNode(dirName.c_str(), false, selectedDir == subDir, !hasSubDirs);
        if (TimeGUI::IsItemClicked())
            selectedDir = subDir;

        if (nodeOpen)
        {
            if (hasSubDirs)
                DrawFolderTreeNodes(subDir, selectedDir);
            TimeGUI::TreePop();
        }
    }
}

void AssetEditorRegistry::Init()
{
    EditorWorld::EnsureTier0AssetEditors();
}

AssetEditorDescriptorComponent *AssetEditorRegistry::FindDescriptor(const TEString &assetType)
{
    return EditorWorld::FindAssetEditor(assetType);
}

AssetEditorDescriptorComponent *AssetEditorRegistry::FindDescriptorForPath(const TEString &path)
{
    return EditorWorld::FindAssetEditorForPath(path);
}

AssetEditorDescriptorComponent *AssetEditorRegistry::FindDescriptorForImportExtension(const TEString &sourceExt)
{
    return EditorWorld::FindAssetEditorByImportExt(sourceExt);
}

const TEArray<AssetEditorDescriptorComponent> &AssetEditorRegistry::GetRegisteredDescriptors()
{
    EditorWorld::EnsureTier0AssetEditors();
    return EditorWorld::GetAssetEditors();
}

TEString AssetEditorRegistry::ReadAssetTypeHeader(const TEString &path)
{
    return AssetManager::ParseTeAssetLine1Type(path);
}

bool AssetEditorRegistry::DrawAssetIcon(const TEString &assetType, const TEVector2 &min, const TEVector2 &max)
{
    TimeGUIDrawList dl = TimeGUI::GetDrawList();

    // 1. Plugin / asset-type registered icon path (zero engine hardcoding)
    if (const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByName(assetType))
    {
        if (!desc->DefaultIconPath.IsEmpty() && !desc->DefaultIconPath.EndsWith("FileIcon.png"))
        {
            if (UIIconAtlas::Get().DrawIcon(dl, desc->DefaultIconPath, min, max))
                return true;
        }
    }

    // 2. Pure-ECS EditorWorld decentralized AssetEditorDescriptorComponent custom icon
    AssetEditorDescriptorComponent *ecsDesc = FindDescriptor(assetType);
    if (!ecsDesc)
        ecsDesc = FindDescriptorForPath(assetType);
    if (ecsDesc && ecsDesc->DrawIconFn)
    {
        ecsDesc->DrawIconFn(dl, min, max);
        return true;
    }

    // 3. Dynamic atlas convention match (discovers any <AssetType>Icon.png across engine & plugins)
    const TEString dynamicKey = UIIconAtlas::Get().FindKeyByAssetType(assetType);
    if (!dynamicKey.IsEmpty() && UIIconAtlas::Get().DrawIcon(dl, dynamicKey, min, max))
        return true;

    return false;
}

static bool SaveAssetTabByPath(const TEString &path, const TEString &type, const TEString &displayName)
{
    AssetEditorDescriptorComponent *desc = AssetEditorRegistry::FindDescriptor(type);
    if (!desc)
        desc = AssetEditorRegistry::FindDescriptorForPath(path);

    if (desc && desc->SaveFn)
    {
        auto &openTabs = EditorWorld::GetOpenAssetTabs();
        for (size_t i = 0; i < openTabs.Num(); ++i)
        {
            if (openTabs[i].AssetPath == path)
            {
                if (desc->SaveFn(openTabs[i]))
                {
                    openTabs[i].Dirty = false;
                    return true;
                }
                break;
            }
        }

        AssetEditorTabComponent fallbackTab;
        fallbackTab.Title = displayName.empty() ? path.GetFilename() : displayName;
        fallbackTab.AssetPath = path;
        fallbackTab.AssetType = type;
        fallbackTab.LoadedAssetHandle =
            AssetRegistry::Exists(path) ? AssetRegistry::RegisterPath(path) : NullAssetHandle;

        if (desc->SaveFn(fallbackTab))
            return true;
    }

    if (AssetRegistry::Exists(path))
    {
        AssetHandle h = AssetRegistry::RegisterPath(path);
        if (AssetWorld::Get().HasAssetEntity(h))
            AssetSaveSystem::Save(AssetWorld::Get(), h, path);
    }
    return true;
}

static EditorSavableComponent MakeAssetTabSavable(const TEString &path, const TEString &type,
                                                  const TEString &displayName, bool dirty)
{
    EditorSavableComponent sav;
    sav.Id = path;
    sav.DisplayName = displayName.empty() ? path.GetFilename() : displayName;
    sav.Type = type;
    sav.Path = path;
    sav.Dirty = dirty;
    sav.SaveFn = [path, type, displayName]() { return SaveAssetTabByPath(path, type, displayName); };
    return sav;
}

bool AssetEditorRegistry::HasOpenTab(const TEString &assetPath)
{
    const auto &openTabs = EditorWorld::GetOpenAssetTabs();
    for (size_t i = 0; i < openTabs.Num(); ++i)
    {
        if (openTabs[i].AssetPath == assetPath)
            return true;
    }
    return false;
}

void AssetEditorRegistry::OpenAsset(const TEString &assetPath, const TEString &explicitAssetType)
{
    auto &openTabs = EditorWorld::GetOpenAssetTabs();
    for (size_t i = 0; i < openTabs.Num(); ++i)
    {
        if (openTabs[i].AssetPath == assetPath)
        {
            AssetEditorSystem::OpenAsset(assetPath, openTabs[i].AssetType, openTabs[i].LoadedAssetHandle);
            return;
        }
    }

    EditorWorld::EnsureTier0AssetEditors();

    AssetEditorDescriptorComponent *desc = !explicitAssetType.IsEmpty() ? FindDescriptor(explicitAssetType) : nullptr;
    if (!desc)
        desc = FindDescriptorForPath(assetPath);

    const TEString assetType = !explicitAssetType.IsEmpty()
                                   ? explicitAssetType
                                   : (desc ? desc->AssetType : EditorUtils::GetAssetTypeLabel(assetPath));
    const TEString filename = assetPath.GetFilename();
    const AssetHandle handle = AssetRegistry::RegisterPath(assetPath);

    AssetWorld &world = AssetWorld::Get();
    if (!world.HasAssetEntity(handle))
    {
        const AssetTypeDescriptor *typeDesc = AssetTypeRegistry::Get().FindByName(assetType);
        const AssetTypeID typeID = typeDesc ? typeDesc->TypeID : 0;
        const TEString typeName = typeDesc ? typeDesc->TypeName : assetType;
        world.CreateAssetEntity(handle, typeID, typeName, assetPath.GetStem(), assetPath);
    }

    if (!EditorWorld::FindSavable(assetPath))
        EditorWorld::RegisterSavable(MakeAssetTabSavable(assetPath, assetType, filename, false));

    AssetEditorSystem::OpenAsset(assetPath, assetType, handle);
}

void AssetEditorRegistry::CloseAsset(const TEString &assetPath) { AssetEditorSystem::QueueCloseAsset(assetPath); }

void AssetEditorRegistry::MarkAssetDirty(const TEString &assetPath, bool dirty)
{
    EditorSavableComponent *savable = EditorWorld::FindSavable(assetPath);
    if (savable)
    {
        savable->SetDirty(dirty);
    }
    else
    {
        AssetEditorDescriptorComponent *desc = FindDescriptorForPath(assetPath);
        const TEString assetType = desc ? desc->AssetType : EditorUtils::GetAssetTypeLabel(assetPath);
        EditorWorld::RegisterSavable(MakeAssetTabSavable(assetPath, assetType, assetPath.GetFilename(), dirty));
    }

    auto &openTabs = EditorWorld::GetOpenAssetTabs();
    bool isTabOpen = false;
    for (size_t i = 0; i < openTabs.Num(); ++i)
    {
        if (openTabs[i].AssetPath == assetPath)
        {
            openTabs[i].Dirty = dirty;
            isTabOpen = true;
            break;
        }
    }

    if (!dirty && !isTabOpen)
        EditorWorld::UnregisterSavable(assetPath);
}

bool AssetEditorRegistry::IsAssetDirty(const TEString &assetPath)
{
    EditorSavableComponent *savable = EditorWorld::FindSavable(assetPath);
    return savable && savable->IsDirty();
}

static bool s_ShowAssetPickerModal = false;
static TEString s_AssetPickerTargetDirectory = "";
static TEString s_AssetPickerNewName = "NewAsset";
static int s_SelectedAssetPickerIndex = 0;
static TERef<UISearchBar> s_AssetPickerSearchBar;

static bool s_ShowImportModal = false;
static AssetImportConfig s_ActiveImportConfig;
static TEString s_ActiveImportAssetType;

struct BatchCandidate
{
    AssetImportConfig Config;
    TEString AssetType;
    bool Selected = true;
};
static TEArray<BatchCandidate> s_BatchCandidates;
static bool s_ShowBatchModal = false;

void AssetEditorRegistry::OpenAssetPicker(const TEString &targetDirectory)
{
    s_ShowAssetPickerModal = true;
    s_AssetPickerTargetDirectory = targetDirectory;
    s_AssetPickerNewName = "NewAsset";
    s_SelectedAssetPickerIndex = 0;
    if (!s_AssetPickerSearchBar)
        s_AssetPickerSearchBar = CreateRef<UISearchBar>("Search asset types...", "##AssetPickerModalSearch");
    s_AssetPickerSearchBar->Clear();
}

void AssetEditorRegistry::SetDefaultDockID(uint32 dockId) { EditorWorld::GetDockState().MainDockNodeId = dockId; }

void AssetEditorRegistry::OnRender() { AssetEditorSystem::OnRender(); }

void AssetEditorRegistry::OnTimeGUIRender() { AssetEditorSystem::RenderOpenTabs(); }

static void DrawAssetPickerModal()
{
    if (!s_ShowAssetPickerModal)
        return;

    if (TimeGUI::BeginModal("Asset Picker Context Action", &s_ShowAssetPickerModal, TEVector2(840.0f, 580.0f)))
    {
        const auto &descriptors = AssetEditorRegistry::GetRegisteredDescriptors();

            TimeGUI::Text("Asset Picker");

            TimeGUI::BeginRow(6.0f);
            TimeGUI::Text("Target Folder:");
            TimeGUI::InputText("##AssetPickerTargetDirInput", s_AssetPickerTargetDirectory,
                               UIDimension::Px(390.0f));

            if (TimeGUI::Button("Active Folder", TEVector2(106.0f, 0.0f)))
                s_AssetPickerTargetDirectory = ContentBrowserPanel::GetActiveContentBrowserDirectory();
            if (TimeGUI::IsItemHovered())
                TimeGUI::SetTooltip("Use current folder open in Content Browser");

            if (EditorUtils::PrimaryButton("Browse...", TEVector2(82.0f, 0.0f)))
                TimeGUI::OpenPopup("AssetPickerFolderTreePopup");

            if (TimeGUI::Button("Assets", TEVector2(70.0f, 0.0f)))
                s_AssetPickerTargetDirectory = Project::GetAssetDirectory();
            TimeGUI::EndRow();

            if (TimeGUI::BeginPopup("AssetPickerFolderTreePopup"))
            {
                TimeGUI::TextColored(TEColor(0.35f, 0.70f, 1.0f, 1.0f), "Select Destination Folder");
                TimeGUI::Separator();

                const TEString projDir = Project::GetProjectDirectory();
                const TEString assetsDir = Project::GetAssetDirectory();

                TimeGUI::BeginPanel("##AssetPickerFolderTreeScroll", TEVector2(360.0f, 220.0f), true);
                if (TimeGUI::Selectable(" Project Root", s_AssetPickerTargetDirectory == projDir))
                    s_AssetPickerTargetDirectory = projDir;

                if (TimeGUI::TreeNode(" Assets", true, s_AssetPickerTargetDirectory == assetsDir, false))
                {
                    if (TimeGUI::IsItemClicked())
                        s_AssetPickerTargetDirectory = assetsDir;
                    DrawFolderTreeNodes(assetsDir, s_AssetPickerTargetDirectory);
                    TimeGUI::TreePop();
                }
                TimeGUI::EndPanel();
                TimeGUI::Separator();

                TimeGUI::BeginRow(6.0f);
                if (EditorUtils::PrimaryButton("Select Folder", TEVector2(120.0f, 0.0f)))
                    TimeGUI::CloseCurrentPopup();
                if (TimeGUI::Button("Close", TEVector2(70.0f, 0.0f)))
                    TimeGUI::CloseCurrentPopup();
                TimeGUI::EndRow();

                TimeGUI::EndPopup();
            }

            TimeGUI::Separator();

            if (s_AssetPickerSearchBar)
                s_AssetPickerSearchBar->Draw();

            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::BeginPanel("##AssetPickerOptionList", TEVector2(0.0f, 300.0f), true);
            TEArray<int> matchingIndices;
            for (size_t i = 0; i < descriptors.Num(); ++i)
            {
                const auto &ed = descriptors[i];
                if (s_AssetPickerSearchBar && !s_AssetPickerSearchBar->Matches(ed.AssetType) &&
                    !s_AssetPickerSearchBar->Matches(ed.Category) &&
                    !s_AssetPickerSearchBar->Matches(ed.Extension))
                {
                    continue;
                }
                matchingIndices.push_back(TECast<int>(i));
            }

            if (s_SelectedAssetPickerIndex < 0 && !matchingIndices.IsEmpty())
                s_SelectedAssetPickerIndex = matchingIndices[0];

            for (int idx : matchingIndices)
            {
                const auto &ed = descriptors[idx];
                const bool isSelected = (s_SelectedAssetPickerIndex == idx);

                TimeGUI::PushID(idx);
                TimeGUI::BeginRow(8.0f);
                TimeGUI::Spacer(TEVector2(30.0f, 30.0f));
                const TEVector4 iconRect = TimeGUI::GetItemRect();
                const TEVector2 iconMin(iconRect.x, iconRect.y);
                const TEVector2 iconMax(iconMin.x + 30.0f, iconMin.y + 30.0f);
                if (!AssetEditorRegistry::DrawAssetIcon(ed.AssetType, iconMin, iconMax) && ed.DrawIconFn)
                {
                    UIDrawList dl = TimeGUI::GetDrawList();
                    ed.DrawIconFn(dl, iconMin, iconMax);
                }

                TimeGUI::BeginColumn(2.0f);
                const TEString rowLabel = TEString::Format("%s (%s)##AssetPickerItem", ed.AssetType.c_str(),
                                                           ed.Category.c_str());
                if (TimeGUI::Selectable(rowLabel, isSelected))
                {
                    s_SelectedAssetPickerIndex = idx;
                    s_AssetPickerNewName = "New" + ed.AssetType;
                }
                TimeGUI::TextMuted(ed.Description);
                TimeGUI::EndColumn();
                TimeGUI::EndRow();

                TimeGUI::PopID();
            }
            TimeGUI::EndPanel();

            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::BeginRow(6.0f);
            TimeGUI::Text("Asset File Name:");
            TimeGUI::InputText("##NewAssetFileNameInput", s_AssetPickerNewName, UIDimension::Px(440.0f));

            if (EditorUtils::SuccessButton("Create Asset", TEVector2(118.0f, 0.0f)))
            {
                if (s_SelectedAssetPickerIndex >= 0 &&
                    s_SelectedAssetPickerIndex < TECast<int>(descriptors.Num()) && !s_AssetPickerNewName.empty())
                {
                    const auto &ed = descriptors[s_SelectedAssetPickerIndex];
                    const TEString ext = ed.Extension;
                    TEString finalName = s_AssetPickerNewName;
                    if (!ext.empty() && !finalName.EndsWith(ext))
                        finalName += ext;

                    if (!TEFileSystem::Exists(s_AssetPickerTargetDirectory))
                        TEFileSystem::CreateDirectories(s_AssetPickerTargetDirectory);

                    const TEString fullPath = s_AssetPickerTargetDirectory / finalName;
                    TEString content = ed.CreateDefaultTemplateFn ? ed.CreateDefaultTemplateFn(s_AssetPickerNewName)
                                                                  : TEString("");
                    const TEString assetType = ed.AssetType;
                    if (ext.Equals(".teasset", ESearchCase::IgnoreCase) && !assetType.IsEmpty())
                    {
                        const TEString headerPrefix = assetType + ":";
                        if (!content.StartsWith(headerPrefix) && !content.StartsWith("// AssetType:") &&
                            !content.StartsWith("// @AssetType:"))
                        {
                            content = "// AssetType: " + assetType + "\n" + content;
                        }
                    }

                    TEFileSystem::WriteAllText(fullPath, content);
                    AssetEditorRegistry::OpenAsset(fullPath, assetType);
                    s_ShowAssetPickerModal = false;
                }
            }

            if (TimeGUI::Button("Cancel", TEVector2(80.0f, 0.0f)))
                s_ShowAssetPickerModal = false;
            TimeGUI::EndRow();

            TimeGUI::EndModal();
        }
}

static void DrawImportAssetModal()
{
    if (!s_ShowImportModal)
        return;

    if (TimeGUI::BeginModal("Import Asset Settings", &s_ShowImportModal, TEVector2(660.0f, 580.0f)))
        {
            AssetEditorDescriptorComponent *importDesc = AssetEditorRegistry::FindDescriptor(s_ActiveImportAssetType);
            TEString headerText;
            if (importDesc && !importDesc->ImportHeaderLabel.IsEmpty())
                headerText = importDesc->ImportHeaderLabel;
            else if (importDesc && !importDesc->AssetType.IsEmpty())
                headerText = importDesc->Category.IsEmpty()
                                 ? ("Import " + importDesc->AssetType + " into Project")
                                 : ("Import " + importDesc->AssetType + " (" + importDesc->Category + ") into Project");
            else if (!s_ActiveImportAssetType.IsEmpty())
                headerText = "Import " + s_ActiveImportAssetType + " into Project";
            else
                headerText = "Import Asset into Project";
            TimeGUI::TextColored(TimeGUI::GetTheme().Success, headerText);
            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::BeginRow(6.0f);
            TimeGUI::TextMuted("Source File:");
            TimeGUI::TextWrapped(s_ActiveImportConfig.SourceFilePath, 500.0f);
            TimeGUI::EndRow();

            TimeGUI::BeginRow(6.0f);
            TimeGUI::TextMuted("Destination Directory:");
            TimeGUI::TextWrapped(s_ActiveImportConfig.TargetDirectory, 450.0f);
            TimeGUI::EndRow();

            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::Text("Target Asset Name:");
            TimeGUI::BeginRow(6.0f);
            TimeGUI::InputText("##ImportTargetAssetNameInput", s_ActiveImportConfig.TargetAssetName,
                               UIDimension::Px(480.0f));
            TimeGUI::TextMuted(s_ActiveImportConfig.TargetExtension);
            TimeGUI::EndRow();

            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            if (importDesc && importDesc->DrawImportSettingsFn)
            {
                TimeGUI::Text("Asset Specific Settings:");
                TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                importDesc->DrawImportSettingsFn(s_ActiveImportConfig);
            }

            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::BeginRow(6.0f);
            const bool importClicked = EditorUtils::SuccessButton("Import", TEVector2(120.0f, 0.0f));
            if (TimeGUI::Button("Cancel", TEVector2(80.0f, 0.0f)))
                s_ShowImportModal = false;
            TimeGUI::EndRow();

            if (importClicked)
            {
                TEString outCreatedPath;
                if (AssetManager::ImportAsset(s_ActiveImportConfig, outCreatedPath))
                {
                    AssetEditorRegistry::OpenAsset(outCreatedPath);
                    s_ShowImportModal = false;
                }
            }

            TimeGUI::EndModal();
        }
}

static void DrawBatchImportModal()
{
    if (!s_ShowBatchModal)
        return;

    if (TimeGUI::BeginModal("Batch Import Assets", &s_ShowBatchModal, TEVector2(640.0f, 480.0f)))
        {
            TimeGUI::TextColored(TEColor(0.20f, 0.85f, 0.40f, 1.0f), "Batch Import Candidate Assets");
            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::TextMuted(
                TEString::Format("Discovered %zu candidate(s) ready for import:", s_BatchCandidates.Num()));
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::BeginRow(6.0f);
            if (TimeGUI::Button("Select All", TEVector2(90.0f, 0.0f)))
            {
                for (auto &c : s_BatchCandidates)
                    c.Selected = true;
            }
            if (TimeGUI::Button("Deselect All", TEVector2(100.0f, 0.0f)))
            {
                for (auto &c : s_BatchCandidates)
                    c.Selected = false;
            }
            TimeGUI::EndRow();

            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
            TimeGUI::BeginPanel("##BatchCandidatesList", TEVector2(0.0f, 260.0f), true);
            for (size_t i = 0; i < s_BatchCandidates.Num(); ++i)
            {
                auto &c = s_BatchCandidates[i];
                const TEString label = c.Config.SourceFilePath.GetFilename() + " -> " + c.Config.TargetAssetName +
                                       c.Config.TargetExtension + " [" + c.Config.AssetType + "]";
                TimeGUI::BeginRow(6.0f);
                TimeGUI::Checkbox(("##BatchCand_" + TEString::FromInt64(TECast<int64>(i))).c_str(), &c.Selected);
                TimeGUI::Text(label);
                TimeGUI::EndRow();
            }
            TimeGUI::EndPanel();

            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
            TimeGUI::Separator();
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

            TimeGUI::BeginRow(6.0f);
            if (EditorUtils::SuccessButton("Import Selected", TEVector2(140.0f, 0.0f)))
            {
                for (const auto &c : s_BatchCandidates)
                {
                    if (c.Selected)
                    {
                        TEString outCreatedPath;
                        AssetManager::ImportAsset(c.Config, outCreatedPath);
                    }
                }
                s_ShowBatchModal = false;
                s_BatchCandidates.Clear();
            }
            if (TimeGUI::Button("Cancel", TEVector2(80.0f, 0.0f)))
            {
                s_ShowBatchModal = false;
                s_BatchCandidates.Clear();
            }
            TimeGUI::EndRow();

            TimeGUI::EndModal();
        }
}

static EditorModalComponent BuildAssetPickerModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "asset_picker";
    m.Title = "Asset Picker";
    m.Priority = 150;
    m.IsOpenFn = []() { return s_ShowAssetPickerModal; };
    m.DrawFn = DrawAssetPickerModal;
    m.OpenForCaptureFn = [](const TEString &)
    { AssetEditorRegistry::OpenAssetPicker(Project::GetAssetDirectory()); };
    m.CloseForCaptureFn = []() { s_ShowAssetPickerModal = false; };
    return m;
}

static EditorModalComponent BuildImportAssetModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "import_asset";
    m.Title = "Import Asset Settings";
    m.Priority = 160;
    m.IsOpenFn = []() { return s_ShowImportModal; };
    m.DrawFn = DrawImportAssetModal;
    m.OpenForCaptureFn = [](const TEString &)
    {
        s_ActiveImportConfig = AssetImportConfig();
        s_ActiveImportConfig.SourceFilePath = "SampleTexture.png";
        s_ActiveImportConfig.TargetDirectory = Project::GetAssetDirectory();
        s_ActiveImportConfig.TargetAssetName = "SampleTexture";
        s_ActiveImportConfig.TargetExtension = ".teasset";
        s_ActiveImportAssetType = "Texture2D";
        s_ShowImportModal = true;
    };
    m.CloseForCaptureFn = []() { s_ShowImportModal = false; };
    return m;
}

static EditorModalComponent BuildBatchImportModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "batch_import";
    m.Title = "Batch Import Assets";
    m.Priority = 170;
    m.IsOpenFn = []() { return s_ShowBatchModal; };
    m.DrawFn = DrawBatchImportModal;
    m.OpenForCaptureFn = [](const TEString &) { s_ShowBatchModal = true; };
    m.CloseForCaptureFn = []() { s_ShowBatchModal = false; };
    return m;
}

TE_REGISTER_EDITOR_MODAL(AssetPickerModal, BuildAssetPickerModalDesc);
TE_REGISTER_EDITOR_MODAL(ImportAssetModal, BuildImportAssetModalDesc);
TE_REGISTER_EDITOR_MODAL(BatchImportModal, BuildBatchImportModalDesc);

TEString AssetEditorRegistry::BuildImportFileDialogFilter()
{
    TEArray<TEString> allExts;
    const auto &descs = EditorWorld::GetAssetEditors();
    for (size_t i = 0; i < descs.Num(); ++i)
    {
        for (const auto &ext : descs[i].ImportExtensions)
        {
            if (!allExts.Contains(ext))
                allExts.Add(ext);
        }
    }

    if (allExts.IsEmpty())
        return "Image Files (*.png;*.jpg;*.jpeg;*.tga;*.bmp)\0*.png;*.jpg;*.jpeg;*.tga;*.bmp\0All Files (*.*)\0*.*\0";

    TEString patterns;
    for (size_t i = 0; i < allExts.Num(); ++i)
    {
        patterns += "*" + allExts[i];
        if (i + 1 < allExts.Num())
            patterns += ";";
    }

    return "Supported Asset Files (" + patterns + ")\0" + patterns + "\0All Files (*.*)\0*.*\0";
}

void AssetEditorRegistry::OpenImportDialog(const TEString &targetDirectory, const TEString &sourceFilePath)
{
    TEString source = sourceFilePath;
    if (source.IsEmpty())
    {
        const TEString filter = BuildImportFileDialogFilter();
        source = PlatformUtils::OpenFile(filter.c_str());
    }

    if (source.IsEmpty() || !TEFileSystem::Exists(source))
        return;

    const TEString ext = source.GetExtension();
    AssetEditorDescriptorComponent *desc = FindDescriptorForImportExtension(ext);
    if (!desc)
    {
        TE_CORE_WARN("AssetEditorRegistry::OpenImportDialog: No AssetEditor registered that supports importing '{0}'",
                     ext.c_str());
        return;
    }

    AssetImportConfig config;
    config.SourceFilePath = source;
    config.TargetDirectory = targetDirectory.IsEmpty() ? "Assets" : targetDirectory;
    config.TargetAssetName = source.GetStem();
    config.TargetExtension = desc->ImportTargetExtensionFn ? desc->ImportTargetExtensionFn(ext) : desc->Extension;
    config.AssetType = desc->AssetType;
    if (desc->InitImportConfigFn)
        desc->InitImportConfigFn(config);

    s_ActiveImportConfig = config;
    s_ActiveImportAssetType = desc->AssetType;
    s_ShowImportModal = true;
}

void AssetEditorRegistry::OpenBatchImportDialog(const TEString &targetDirectory,
                                                const TEArray<TEString> &sourceFilePaths)
{
    s_BatchCandidates.Clear();
    for (const auto &source : sourceFilePaths)
    {
        if (source.IsEmpty() || !TEFileSystem::Exists(source))
            continue;
        const TEString ext = source.GetExtension();
        AssetEditorDescriptorComponent *desc = FindDescriptorForImportExtension(ext);
        if (!desc)
            continue;

        BatchCandidate cand;
        cand.Config.SourceFilePath = source;
        cand.Config.TargetDirectory = targetDirectory.IsEmpty() ? "Assets" : targetDirectory;
        cand.Config.TargetAssetName = source.GetStem();
        cand.Config.TargetExtension =
            desc->ImportTargetExtensionFn ? desc->ImportTargetExtensionFn(ext) : desc->Extension;
        cand.Config.AssetType = desc->AssetType;
        if (desc->InitImportConfigFn)
            desc->InitImportConfigFn(cand.Config);
        cand.AssetType = desc->AssetType;
        cand.Selected = true;
        s_BatchCandidates.Add(cand);
    }

    if (!s_BatchCandidates.IsEmpty())
        s_ShowBatchModal = true;
}

void AssetEditorRegistry::Clear()
{
    AssetEditorSystem::FlushPendingCloses();
    auto &openTabs = EditorWorld::GetOpenAssetTabs();
    for (size_t i = 0; i < openTabs.Num(); ++i)
    {
        if (AssetEditorDescriptorComponent *desc = EditorWorld::FindAssetEditor(openTabs[i].AssetType);
            desc && desc->OnCloseTabFn)
        {
            desc->OnCloseTabFn(openTabs[i].AssetPath);
        }
        EditorWorld::UnregisterSavable(openTabs[i].AssetPath);
    }
    openTabs.Clear();
    auto &descriptors = EditorWorld::GetAssetEditors();
    for (size_t i = 0; i < descriptors.Num(); ++i)
    {
        if (descriptors[i].OnShutdownFn)
            descriptors[i].OnShutdownFn();
    }
    DataAssetTrait::ClearAllStates();
    CurveCanvasTrait::ClearAllStates();
    DualViewTrait::ClearAllStates();
    s_ActiveImportAssetType.Clear();
    s_BatchCandidates.Clear();
    s_AssetPickerSearchBar.reset();
}
