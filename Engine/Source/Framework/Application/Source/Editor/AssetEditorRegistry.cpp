#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "Project/Project.hpp"
#include "EditorSaveManager.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "ISavable.hpp"
#include "Editor/Panels/ContentBrowserPanel.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Widgets/UISearchBar.hpp"
#include "TimeGUI.hpp"

static void DrawFolderTreeNodes(const TEString &currentDir, TEString &selectedDir)
{
    auto dirs = TEFileSystem::GetDirectories(currentDir);
    for (const auto &subDir : dirs)
    {
        TEString dirName = subDir.GetFilename();
        if (dirName.StartsWith("."))
            continue;

        bool hasSubDirs = !TEFileSystem::GetDirectories(subDir).IsEmpty();
        TimeGUITreeNodeFlags flags = TimeGUITreeNodeFlags_OpenOnArrow | TimeGUITreeNodeFlags_SpanAvailWidth;
        if (!hasSubDirs)
            flags |= TimeGUITreeNodeFlags_Leaf;
        if (selectedDir == subDir)
            flags |= TimeGUITreeNodeFlags_Selected;

        bool nodeOpen = TimeGUI::TreeNodeEx(dirName.c_str(), flags);
        if (TimeGUI::IsItemClicked())
        {
            selectedDir = subDir;
        }

        if (nodeOpen)
        {
            if (hasSubDirs)
                DrawFolderTreeNodes(subDir, selectedDir);
            TimeGUI::TreePop();
        }
    }
}

static TEMutex s_AssetEditorRegistryMutex;

TEMap<TEString, TERef<AssetEditor>> &AssetEditorRegistry::GetEditorsMap()
{
    static TEMap<TEString, TERef<AssetEditor>> s_Editors;
    return s_Editors;
}

TEArray<EditorTab> &AssetEditorRegistry::GetOpenTabs()
{
    static TEArray<EditorTab> s_OpenTabs;
    return s_OpenTabs;
}

void AssetEditorRegistry::Init()
{
    // Decentralized auto-registration via TE_REGISTER_ASSET_EDITOR in respective asset editor files
}

void AssetEditorRegistry::Register(TERef<AssetEditor> editor)
{
    if (editor)
    {
        TELockGuard<TEMutex> lock(s_AssetEditorRegistryMutex);
        GetEditorsMap()[editor->GetAssetType()] = editor;
    }
}

TERef<AssetEditor> AssetEditorRegistry::GetEditor(const TEString &assetType)
{
    TELockGuard<TEMutex> lock(s_AssetEditorRegistryMutex);
    auto *found = GetEditorsMap().Find(assetType);
    if (found)
        return *found;
    return nullptr;
}

TEString AssetEditorRegistry::ReadAssetTypeHeader(const TEString &path)
{
    if (path.IsEmpty() || !TEFileSystem::Exists(path))
        return "";

    TEString detectedType;
    TEFileSystem::ForEachLine(path,
                              [&detectedType](const TEString &rawLine) -> bool
                              {
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty())
                                      return true; // skip leading blank lines

                                  // 1. TScript comment header: // @AssetType: <Type> or // AssetType: <Type>
                                  if (line.StartsWith("//"))
                                  {
                                      int32 tagIdx = line.Find("AssetType:");
                                      if (tagIdx != -1)
                                      {
                                          detectedType = line.Substr(tagIdx + 10).Trim();
                                      }
                                      return false; // O(1): stop after first non-empty line
                                  }

                                  // 2. Native TimeEngine Key: Value header: <AssetType>: <Name>
                                  int32 colonIdx = line.Find(":");
                                  if (colonIdx > 0)
                                  {
                                      TEString key = line.Substr(0, colonIdx).Trim();
                                      if (!key.IsEmpty() && !key.StartsWith("{") && !key.StartsWith("\""))
                                      {
                                          detectedType = key;
                                      }
                                  }
                                  return false; // O(1): stop after first non-empty line
                              });

    return detectedType;
}

TERef<AssetEditor> AssetEditorRegistry::GetEditorForPath(const TEString &path)
{
    TEString ext = path.GetExtension();
    if (ext.Equals(".teasset", ESearchCase::IgnoreCase))
    {
        TEString assetType = ReadAssetTypeHeader(path);
        if (!assetType.IsEmpty())
        {
            if (auto ed = GetEditor(assetType))
                return ed;
        }
        return nullptr;
    }

    for (auto &pair : GetEditorsMap())
    {
        if (!pair.second)
            continue;
        if (pair.second->GetAssetExtension().Equals(ext, ESearchCase::IgnoreCase))
            return pair.second;
    }
    return nullptr;
}

TEArray<TERef<AssetEditor>> AssetEditorRegistry::GetRegisteredEditors()
{
    TEArray<TERef<AssetEditor>> editors;
    for (auto &pair : GetEditorsMap())
    {
        if (pair.second)
            editors.Add(pair.second);
    }
    return editors;
}

static const char *ResolveAssetIconKey(const TEString &assetTypeOrPath)
{
    struct AssetIconMapping
    {
        const char *Match;
        const char *IconKey;
    };
    static constexpr AssetIconMapping s_Mappings[] = {
        {"Audio", "Assets/Core/AudioIcon"},
        {"TEAudioClip", "Assets/Core/AudioIcon"},
        {"Markdown", "Assets/Core/MarkdownIcon"},
        {"Material", "MaterialSystemPlugin/MaterialIcon"},
        {"Scene", "Assets/Core/SceneIcon"},
        {"Shader", "Assets/Core/ShaderIcon"},
        {"FlipBook", "Assets/2D/FlipBookIcon"},
        {"Font", "Assets/2D/FontIcon"},
        {"SpriteSheet", "Assets/2D/SpriteSheetIcon"},
        {"Sprite", "Assets/2D/SpriteIcon"},
        {"Texture", "Assets/2D/TextureIcon"},
        {"TileSet", "Assets/2D/TileSetIcon"},
        {"UIAsset", "Assets/2D/UIAssetIcon"},
        {"DataTable", "Assets/Data/DataTableIcon"},
        {"DataAsset", "Assets/Data/DataAssetIcon"},
        {"StringTable", "Assets/Data/StringTableIcon"},
        {"TScript", "Assets/Data/TScriptIcon"},
        {"AnimationStateMachine", "Assets/Gameplay/AnimationStateMachineIcon"},
        {"teanimstate", "Assets/Gameplay/AnimationStateMachineIcon"},
        {"AnimState", "Assets/Gameplay/AnimationStateMachineIcon"},
        {"GameManager", "Assets/Gameplay/GameManagerIcon"},
        {"InputMapping", "Assets/Gameplay/InputMappingIcon"},
        {"MovementMode", "Assets/Gameplay/MovementModeIcon"},
        {"PlayerController", "Assets/Gameplay/PlayerControllerIcon"},
        {"Player", "Assets/Gameplay/PlayerIcon"},
        {"SaveGame", "Assets/Gameplay/SaveGameIcon"},
        {"StateTree", "Assets/Gameplay/StateTreeIcon"},
        {"Particle", "ParticleFXPlugin/PluginIcon"},
        {"PCG", "PCGPlugin/PluginIcon"},
        {"RichText", "RichTextPlugin/PluginIcon"},
        {"Skeletal", "Skeletal2DPlugin/PluginIcon"},
        {"SoundGraph", "SoundSynthesizerPlugin/PluginIcon"},
        {"Sound", "SoundSynthesizerPlugin/PluginIcon"},
        {"TTS", "TextToAudioPlugin/PluginIcon"},
        {"Dialogue", "DialogueRunnerPlugin/PluginIcon"},
    };

    for (const auto &m : s_Mappings)
    {
        if (assetTypeOrPath.Contains(m.Match, ESearchCase::IgnoreCase))
            return m.IconKey;
    }
    return nullptr;
}

bool AssetEditorRegistry::DrawAssetIcon(const TEString &assetType, const TEVector2 &min, const TEVector2 &max)
{
    if (const char *iconKey = ResolveAssetIconKey(assetType))
    {
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        if (UIIconAtlas::Get().DrawIcon(dl, iconKey, min, max))
            return true;
    }

    auto editor = GetEditor(assetType);
    if (!editor)
        editor = GetEditorForPath(assetType);
    if (editor)
    {
        editor->DrawIcon(min, max);
        return true;
    }
    return false;
}

static TEMap<TEString, TERef<Asset>> s_InMemoryAssetCache;

class AssetTabSavable : public ISavable
{
public:
    AssetTabSavable(const TEString &path, const TEString &type, const TEString &displayName)
        : m_Path(path), m_Type(type), m_DisplayName(displayName), m_IsDirty(false)
    {
    }

    TEString GetSavableID() const override { return m_Path; }
    TEString GetSavableDisplayName() const override
    {
        return m_DisplayName.empty() ? m_Path.GetFilename() : m_DisplayName;
    }
    TEString GetSavableType() const override { return m_Type; }
    TEString GetSavablePath() const override { return m_Path; }
    bool IsDirty() const override { return m_IsDirty; }
    void MarkDirty(bool dirty = true) override { m_IsDirty = dirty; }

    bool Save() override
    {
        auto editor = AssetEditorRegistry::GetEditor(m_Type);
        if (!editor)
            editor = AssetEditorRegistry::GetEditorForPath(m_Path);

        if (editor)
        {
            auto &openTabs = AssetEditorRegistry::GetOpenTabs();
            for (size_t i = 0; i < openTabs.Num(); ++i)
            {
                if (openTabs[i].AssetPath == m_Path)
                {
                    if (editor->SaveTab(openTabs[i]))
                    {
                        m_IsDirty = false;
                        return true;
                    }
                    break;
                }
            }

            EditorTab fallbackTab;
            fallbackTab.Title = GetSavableDisplayName();
            fallbackTab.AssetPath = m_Path;
            fallbackTab.Type = m_Type;
            if (auto *cached = s_InMemoryAssetCache.Find(m_Path); cached && *cached)
                fallbackTab.LoadedAsset = *cached;

            if (editor->SaveTab(fallbackTab))
            {
                m_IsDirty = false;
                return true;
            }
        }

        auto *cached = s_InMemoryAssetCache.Find(m_Path);
        if (cached && *cached)
        {
            (*cached)->SaveToFile(m_Path);
        }
        m_IsDirty = false;
        return true;
    }

private:
    TEString m_Path;
    TEString m_Type;
    TEString m_DisplayName;
    bool m_IsDirty;
};

void AssetEditorRegistry::OpenAsset(const TEString &assetPath, const TEString &explicitAssetType)
{
    auto &openTabs = GetOpenTabs();
    for (size_t i = 0; i < openTabs.Num(); ++i)
    {
        if (openTabs[i].AssetPath == assetPath)
            return;
    }

    auto editor = !explicitAssetType.IsEmpty() ? GetEditor(explicitAssetType) : nullptr;
    if (!editor)
        editor = GetEditorForPath(assetPath);
    TEString assetType = !explicitAssetType.IsEmpty()
                             ? explicitAssetType
                             : (editor ? editor->GetAssetType() : EditorUtils::GetAssetTypeLabel(assetPath));
    TEString filename = assetPath.GetFilename();

    EditorTab tab;
    tab.Title = filename;
    tab.AssetPath = assetPath;
    tab.Type = assetType;

    // Check if an in-memory modified version is already cached
    auto *cached = s_InMemoryAssetCache.Find(assetPath);
    if (cached && *cached)
    {
        tab.LoadedAsset = *cached;
    }

    auto savable = EditorSaveManager::FindSavable(assetPath);
    if (!savable)
    {
        savable = CreateRef<AssetTabSavable>(assetPath, assetType, filename);
        EditorSaveManager::RegisterSavable(savable);
    }

    openTabs.Add(tab);
}

void AssetEditorRegistry::CloseAsset(const TEString &assetPath)
{
    auto &openTabs = GetOpenTabs();
    for (size_t i = 0; i < openTabs.Num(); ++i)
    {
        if (openTabs[i].AssetPath == assetPath)
        {
            openTabs.RemoveAt(i);
            break;
        }
    }

    // Only unregister and evict from cache if NOT dirty
    if (!IsAssetDirty(assetPath))
    {
        s_InMemoryAssetCache.Remove(assetPath);
        EditorSaveManager::UnregisterSavable(assetPath);
    }
}

void AssetEditorRegistry::MarkAssetDirty(const TEString &assetPath, bool dirty)
{
    auto savable = EditorSaveManager::FindSavable(assetPath);
    if (savable)
    {
        savable->MarkDirty(dirty);
    }
    else
    {
        auto editor = GetEditorForPath(assetPath);
        TEString assetType = editor ? editor->GetAssetType() : EditorUtils::GetAssetTypeLabel(assetPath);
        auto newSavable = CreateRef<AssetTabSavable>(assetPath, assetType, assetPath.GetFilename());
        newSavable->MarkDirty(dirty);
        EditorSaveManager::RegisterSavable(newSavable);
    }

    if (!dirty)
    {
        // Check if tab is currently closed, if so, clean up from cache
        bool isTabOpen = false;
        for (const auto &t : GetOpenTabs())
        {
            if (t.AssetPath == assetPath)
            {
                isTabOpen = true;
                break;
            }
        }
        if (!isTabOpen)
        {
            s_InMemoryAssetCache.Remove(assetPath);
            EditorSaveManager::UnregisterSavable(assetPath);
        }
    }
}

bool AssetEditorRegistry::IsAssetDirty(const TEString &assetPath)
{
    auto savable = EditorSaveManager::FindSavable(assetPath);
    if (savable)
    {
        return savable->IsDirty();
    }
    return false;
}

static bool s_ShowAssetPickerModal = false;
static bool s_OpenAssetPickerPopupTriggered = false;
static TEString s_AssetPickerTargetDirectory = "";
static TEString s_AssetPickerNewName = "NewAsset";
static int s_SelectedAssetPickerIndex = 0;
static TERef<UISearchBar> s_AssetPickerSearchBar;

static bool s_ShowImportModal = false;
static bool s_OpenImportPopupTriggered = false;
static AssetImportConfig s_ActiveImportConfig;
static TERef<AssetEditor> s_ActiveImportEditor = nullptr;

struct BatchCandidate
{
    AssetImportConfig Config;
    TERef<AssetEditor> Editor;
    bool Selected = true;
};
static TEArray<BatchCandidate> s_BatchCandidates;
static bool s_ShowBatchModal = false;
static bool s_OpenBatchPopupTriggered = false;

void AssetEditorRegistry::OpenAssetPicker(const TEString &targetDirectory)
{
    s_ShowAssetPickerModal = true;
    s_OpenAssetPickerPopupTriggered = true;
    s_AssetPickerTargetDirectory = targetDirectory;
    s_AssetPickerNewName = "NewAsset";
    s_SelectedAssetPickerIndex = 0;
    if (!s_AssetPickerSearchBar)
        s_AssetPickerSearchBar = CreateRef<UISearchBar>("Search asset types...", "##AssetPickerModalSearch");
    s_AssetPickerSearchBar->Clear();
}

static uint32 s_DefaultDockID = 0;

void AssetEditorRegistry::SetDefaultDockID(uint32 dockId) { s_DefaultDockID = dockId; }

void AssetEditorRegistry::OnRender()
{
    TEArray<EditorTab> tabsSnapshot;
    {
        TELockGuard<TEMutex> lock(s_AssetEditorRegistryMutex);
        tabsSnapshot = GetOpenTabs();
    }

    for (size_t i = 0; i < tabsSnapshot.Num(); ++i)
    {
        EditorTab &tab = tabsSnapshot[i];
        auto editor = GetEditor(tab.Type);
        if (!editor)
            editor = GetEditorForPath(tab.AssetPath);
        if (editor)
        {
            editor->OnRender(tab);
        }
    }
}

void AssetEditorRegistry::OnTimeGUIRender()
{
    auto &openTabs = GetOpenTabs();
    TEArray<size_t> tabsToClose;

    for (size_t i = 0; i < openTabs.Num(); ++i)
    {
        auto &tab = openTabs[i];
        bool isOpen = true;
        bool isDirty = IsAssetDirty(tab.AssetPath);

        TEString winTitle = (isDirty ? "* " : "") + tab.AssetPath.GetFilename() + "###AssetEditor_" + tab.AssetPath;
        if (s_DefaultDockID != 0)
        {
            TimeGUI::SetNextWindowDockID(s_DefaultDockID, TimeGUICond_Appearing);
        }
        else
        {
            TimeGUI::SetNextWindowSize(TEVector2(1080.0f, 700.0f), TimeGUICond_FirstUseEver);
        }
        if (TimeGUI::Begin(winTitle.c_str(), &isOpen))
        {
            if (TimeGUI::IsWindowFocused(TimeGUIFocusedFlags_RootAndChildWindows))
            {
                auto savable = EditorSaveManager::FindSavable(tab.AssetPath);
                if (savable)
                {
                    EditorSaveManager::SetActiveSavable(savable);
                }
                else if (tab.LoadedAsset)
                {
                    EditorSaveManager::SetActiveSavable(tab.LoadedAsset);
                }
            }

            if (isDirty)
            {
                // Render bright amber dirty badge dot in the corner
                auto dl = TimeGUI::GetWindowDrawList();
                TEVector2 winPos = TimeGUI::GetWindowPos();
                float dotRadius = 4.0f;
                TEVector2 dotCenter(winPos.x + 14.0f, winPos.y + 14.0f);
                dl.AddCircleFilled(dotCenter, dotRadius + 1.0f, TIMEGUI_COL32(0, 0, 0, 200));
                dl.AddCircleFilled(dotCenter, dotRadius, TIMEGUI_COL32(255, 175, 25, 255));
            }

            auto editor = GetEditor(tab.Type);
            if (!editor)
                editor = GetEditorForPath(tab.AssetPath);

            if (editor)
            {
                editor->DrawEditor(tab);
                if (tab.LoadedAsset)
                {
                    s_InMemoryAssetCache[tab.AssetPath] = tab.LoadedAsset;
                }
            }
            else
            {
                TimeGUI::TextDisabled("No dedicated Asset Editor registered for extension: %s",
                                      tab.AssetPath.GetExtension().c_str());
            }
        }
        TimeGUI::End();

        if (!isOpen)
            tabsToClose.Add(i);
    }

    for (int i = (int)tabsToClose.Num() - 1; i >= 0; --i)
    {
        CloseAsset(openTabs[tabsToClose[i]].AssetPath);
    }

    // Dynamic Asset Picker Modal (Populated directly from registered Asset Editors)
    if (s_ShowAssetPickerModal)
    {
        if (s_OpenAssetPickerPopupTriggered)
        {
            TimeGUI::OpenPopup("Asset Picker Context Action");
            s_OpenAssetPickerPopupTriggered = false;
        }

        TEVector2 displaySize = TimeGUI::GetIO().DisplaySize;
        TEVector2 centerPos = TEVector2(displaySize.x * 0.5f, displaySize.y * 0.5f);
        TimeGUI::SetNextWindowPos(centerPos, TimeGUICond_Appearing, TEVector2(0.5f, 0.5f));
        TimeGUI::SetNextWindowSize(TEVector2(780.0f, 560.0f), TimeGUICond_Appearing);
        if (TimeGUI::BeginPopupModal("Asset Picker Context Action", &s_ShowAssetPickerModal,
                                     TimeGUIWindowFlags_NoResize))
        {
            auto registeredEditors = GetRegisteredEditors();

            TimeGUI::TextColored(TEVector4(0.25f, 0.75f, 1.0f, 1.0f), "Asset Picker");

            // Editable Target Directory Path
            TimeGUI::Text("Target Folder:");
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(380.0f);
            TimeGUI::InputTextWithHint("##AssetPickerTargetDirInput", "Enter destination folder path...",
                                       s_AssetPickerTargetDirectory);

            TimeGUI::SameLine();
            if (TimeGUI::Button("Active Folder", TEVector2(95.0f, 0.0f)))
            {
                s_AssetPickerTargetDirectory = ContentBrowserPanel::GetActiveContentBrowserDirectory();
            }
            if (TimeGUI::IsItemHovered())
                TimeGUI::SetTooltip("Use current folder open in Content Browser");

            TimeGUI::SameLine();
            if (EditorUtils::PrimaryButton("Browse...", TEVector2(75.0f, 0.0f)))
            {
                TimeGUI::OpenPopup("AssetPickerFolderTreePopup");
            }

            TimeGUI::SameLine();
            if (TimeGUI::Button("Assets", TEVector2(65.0f, 0.0f)))
            {
                s_AssetPickerTargetDirectory = Project::GetAssetDirectory();
            }

            // In-Modal Folder Tree Popup
            TimeGUI::SetNextWindowSize(TEVector2(380.0f, 320.0f), TimeGUICond_Appearing);
            if (TimeGUI::BeginPopup("AssetPickerFolderTreePopup"))
            {
                TimeGUI::TextColored(TEVector4(0.35f, 0.70f, 1.0f, 1.0f), "Select Destination Folder");
                TimeGUI::Separator();

                TEString projDir = Project::GetProjectDirectory();
                TEString assetsDir = Project::GetAssetDirectory();

                TimeGUI::BeginChild("##AssetPickerFolderTreeScroll", TEVector2(0, 220.0f), true);

                if (TimeGUI::Selectable(" Project Root", s_AssetPickerTargetDirectory == projDir))
                {
                    s_AssetPickerTargetDirectory = projDir;
                }

                if (TimeGUI::TreeNodeEx(" Assets", TimeGUITreeNodeFlags_DefaultOpen | TimeGUITreeNodeFlags_OpenOnArrow |
                                                       TimeGUITreeNodeFlags_SpanAvailWidth))
                {
                    if (TimeGUI::IsItemClicked())
                    {
                        s_AssetPickerTargetDirectory = assetsDir;
                    }
                    DrawFolderTreeNodes(assetsDir, s_AssetPickerTargetDirectory);
                    TimeGUI::TreePop();
                }

                TimeGUI::EndChild();
                TimeGUI::Separator();

                if (EditorUtils::PrimaryButton("Select Folder", TEVector2(120.0f, 0.0f)))
                {
                    TimeGUI::CloseCurrentPopup();
                }
                TimeGUI::SameLine();
                if (TimeGUI::Button("Close", TEVector2(70.0f, 0.0f)))
                {
                    TimeGUI::CloseCurrentPopup();
                }

                TimeGUI::EndPopup();
            }

            TimeGUI::Separator();

            if (s_AssetPickerSearchBar)
            {
                s_AssetPickerSearchBar->Draw();
            }

            TimeGUI::Spacing();

            // Filtered list of registered asset editors
            TimeGUI::BeginChild("##AssetPickerOptionList", TEVector2(0.0f, 320.0f), true);
            TEArray<int> matchingIndices;

            for (size_t i = 0; i < registeredEditors.Num(); ++i)
            {
                const auto &ed = registeredEditors[i];
                if (s_AssetPickerSearchBar && !s_AssetPickerSearchBar->Matches(ed->GetAssetType()) &&
                    !s_AssetPickerSearchBar->Matches(ed->GetAssetCategory()) &&
                    !s_AssetPickerSearchBar->Matches(ed->GetAssetExtension()))
                {
                    continue;
                }
                matchingIndices.push_back((int)i);
            }

            if (s_SelectedAssetPickerIndex < 0 && !matchingIndices.IsEmpty())
                s_SelectedAssetPickerIndex = matchingIndices[0];

            for (int idx : matchingIndices)
            {
                const auto &ed = registeredEditors[idx];
                bool isSelected = (s_SelectedAssetPickerIndex == idx);

                TimeGUI::PushID(idx);
                TEVector2 rowPos = TimeGUI::GetCursorScreenPos();
                float rowWidth = TimeGUI::GetContentRegionAvail().x;
                float rowHeight = 38.0f;

                if (TimeGUI::Selectable("##AssetPickerItemSelectable", isSelected, 0, TEVector2(rowWidth, rowHeight)))
                {
                    s_SelectedAssetPickerIndex = idx;
                    s_AssetPickerNewName = "New" + ed->GetAssetType();
                }

                // Draw Asset Icon
                TEVector2 iconMin(rowPos.x + 4.0f, rowPos.y + 4.0f);
                TEVector2 iconMax(iconMin.x + 30.0f, iconMin.y + 30.0f);
                if (!AssetEditorRegistry::DrawAssetIcon(ed->GetAssetType(), iconMin, iconMax))
                    ed->DrawIcon(iconMin, iconMax);

                TimeGUI::SameLine(46.0f);
                TimeGUI::BeginGroup();
                TimeGUI::Text("%s", ed->GetAssetType().c_str());
                TimeGUI::SameLine();
                TimeGUI::TextDisabled("(%s - %s)", ed->GetAssetCategory().c_str(),
                                      ed->GetAssetExtension().empty() ? "Asset" : ed->GetAssetExtension().c_str());
                TimeGUI::TextDisabled("%s", ed->GetAssetDescription().c_str());
                TimeGUI::EndGroup();

                TimeGUI::PopID();
            }

            TimeGUI::EndChild();

            TimeGUI::Separator();
            TimeGUI::Spacing();

            // Name Input & Create Action
            TimeGUI::Text("Asset File Name:");
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(420.0f);
            bool enterPressed = TimeGUI::InputText("##NewAssetFileNameInput", s_AssetPickerNewName,
                                                   TimeGUIInputTextFlags_EnterReturnsTrue);

            TimeGUI::SameLine();
            bool createClicked = EditorUtils::SuccessButton("Create Asset", TEVector2(115.0f, 0.0f));

            if (enterPressed || createClicked)
            {
                if (s_SelectedAssetPickerIndex >= 0 && s_SelectedAssetPickerIndex < (int)registeredEditors.Num() &&
                    !s_AssetPickerNewName.empty())
                {
                    const auto &ed = registeredEditors[s_SelectedAssetPickerIndex];
                    TEString ext = ed->GetAssetExtension();
                    TEString finalName = s_AssetPickerNewName;
                    if (!ext.empty() && !finalName.EndsWith(ext))
                    {
                        finalName += ext;
                    }

                    if (!TEFileSystem::Exists(s_AssetPickerTargetDirectory))
                    {
                        TEFileSystem::CreateDirectories(s_AssetPickerTargetDirectory);
                    }

                    TEString fullPath = s_AssetPickerTargetDirectory / finalName;
                    TEString content = ed->CreateDefaultTemplate(s_AssetPickerNewName);
                    TEString assetType = ed->GetAssetType();
                    if (ext.Equals(".teasset", ESearchCase::IgnoreCase) && !assetType.IsEmpty())
                    {
                        TEString headerPrefix = assetType + ":";
                        if (!content.StartsWith(headerPrefix) && !content.StartsWith("// AssetType:") &&
                            !content.StartsWith("// @AssetType:"))
                        {
                            content = "// AssetType: " + assetType + "\n" + content;
                        }
                    }

                    TEFileSystem::WriteAllText(fullPath, content);
                    OpenAsset(fullPath, assetType);

                    s_ShowAssetPickerModal = false;
                    TimeGUI::CloseCurrentPopup();
                }
            }

            TimeGUI::SameLine();
            if (TimeGUI::Button("Cancel", TEVector2(80.0f, 0.0f)))
            {
                s_ShowAssetPickerModal = false;
                TimeGUI::CloseCurrentPopup();
            }

            TimeGUI::EndPopup();
        }
    }

    // Dynamic Import Asset Modal
    if (s_ShowImportModal)
    {
        if (s_OpenImportPopupTriggered)
        {
            TimeGUI::OpenPopup("Import Asset Settings");
            s_OpenImportPopupTriggered = false;
        }

        TEVector2 displaySize = TimeGUI::GetIO().DisplaySize;
        TEVector2 centerPos = TEVector2(displaySize.x * 0.5f, displaySize.y * 0.5f);
        TimeGUI::SetNextWindowPos(centerPos, TimeGUICond_Appearing, TEVector2(0.5f, 0.5f));
        TimeGUI::SetNextWindowSize(TEVector2(560.0f, 440.0f), TimeGUICond_Appearing);

        TimeGUIWindowFlags modalFlags = TimeGUIWindowFlags_AlwaysAutoResize | TimeGUIWindowFlags_NoCollapse;
        if (TimeGUI::BeginPopupModal("Import Asset Settings", nullptr, modalFlags))
        {
            TimeGUI::TextColored(TEVector4(0.20f, 0.85f, 0.40f, 1.0f), "Import 2D Asset into Project");
            TimeGUI::Separator();
            TimeGUI::Spacing();

            TimeGUI::TextDisabled("Source File:");
            TimeGUI::SameLine();
            TimeGUI::Text("%s", s_ActiveImportConfig.SourceFilePath.c_str());

            TimeGUI::TextDisabled("Destination Directory:");
            TimeGUI::SameLine();
            TimeGUI::Text("%s", s_ActiveImportConfig.TargetDirectory.c_str());

            TimeGUI::Spacing();
            TimeGUI::Separator();
            TimeGUI::Spacing();

            TimeGUI::Text("Target Asset Name:");
            TimeGUI::SetNextItemWidth(360.0f);
            TimeGUI::InputText("##ImportTargetAssetNameInput", s_ActiveImportConfig.TargetAssetName);

            TimeGUI::SameLine();
            TimeGUI::TextDisabled("%s", s_ActiveImportConfig.TargetExtension.c_str());

            TimeGUI::Spacing();
            TimeGUI::Separator();
            TimeGUI::Spacing();

            if (s_ActiveImportEditor)
            {
                TimeGUI::Text("Asset Specific Settings:");
                TimeGUI::Spacing();
                s_ActiveImportEditor->DrawImportSettings(s_ActiveImportConfig);
            }

            TimeGUI::Spacing();
            TimeGUI::Separator();
            TimeGUI::Spacing();

            bool importClicked = EditorUtils::SuccessButton("Import", TEVector2(120.0f, 0.0f));
            TimeGUI::SameLine();
            if (TimeGUI::Button("Cancel", TEVector2(80.0f, 0.0f)))
            {
                s_ShowImportModal = false;
                TimeGUI::CloseCurrentPopup();
            }

            if (importClicked)
            {
                TEString outCreatedPath;
                if (AssetManager::ImportAsset(s_ActiveImportConfig, outCreatedPath))
                {
                    OpenAsset(outCreatedPath);
                    s_ShowImportModal = false;
                    TimeGUI::CloseCurrentPopup();
                }
            }

            TimeGUI::EndPopup();
        }
    }

    // Dynamic Batch Import Asset Modal
    if (s_ShowBatchModal)
    {
        if (s_OpenBatchPopupTriggered)
        {
            TimeGUI::OpenPopup("Batch Import Assets");
            s_OpenBatchPopupTriggered = false;
        }

        TEVector2 displaySize = TimeGUI::GetIO().DisplaySize;
        TEVector2 centerPos = TEVector2(displaySize.x * 0.5f, displaySize.y * 0.5f);
        TimeGUI::SetNextWindowPos(centerPos, TimeGUICond_Appearing, TEVector2(0.5f, 0.5f));
        TimeGUI::SetNextWindowSize(TEVector2(640.0f, 480.0f), TimeGUICond_Appearing);

        TimeGUIWindowFlags modalFlags = TimeGUIWindowFlags_AlwaysAutoResize | TimeGUIWindowFlags_NoCollapse;
        if (TimeGUI::BeginPopupModal("Batch Import Assets", nullptr, modalFlags))
        {
            TimeGUI::TextColored(TEVector4(0.20f, 0.85f, 0.40f, 1.0f), "Batch Import Candidate Assets");
            TimeGUI::Separator();
            TimeGUI::Spacing();

            TimeGUI::TextDisabled("Discovered %zu candidate(s) ready for import:", s_BatchCandidates.Num());
            TimeGUI::Spacing();

            if (TimeGUI::Button("Select All", TEVector2(90.0f, 0.0f)))
            {
                for (auto &c : s_BatchCandidates)
                    c.Selected = true;
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("Deselect All", TEVector2(100.0f, 0.0f)))
            {
                for (auto &c : s_BatchCandidates)
                    c.Selected = false;
            }

            TimeGUI::Spacing();
            TimeGUI::BeginChild("##BatchCandidatesList", TEVector2(0.0f, 260.0f), true);
            for (size_t i = 0; i < s_BatchCandidates.Num(); ++i)
            {
                auto &c = s_BatchCandidates[i];
                TEString label = c.Config.SourceFilePath.GetFilename() + " -> " + c.Config.TargetAssetName +
                                 c.Config.TargetExtension + " [" + c.Config.AssetType + "]";
                TimeGUI::Checkbox(("##BatchCand_" + TEString::FromInt64((int64_t)i)).c_str(), &c.Selected);
                TimeGUI::SameLine();
                TimeGUI::Text("%s", label.c_str());
            }
            TimeGUI::EndChild();

            TimeGUI::Spacing();
            TimeGUI::Separator();
            TimeGUI::Spacing();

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
                TimeGUI::CloseCurrentPopup();
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("Cancel", TEVector2(80.0f, 0.0f)))
            {
                s_ShowBatchModal = false;
                s_BatchCandidates.Clear();
                TimeGUI::CloseCurrentPopup();
            }

            TimeGUI::EndPopup();
        }
    }
}

TERef<AssetEditor> AssetEditorRegistry::GetEditorForImportExtension(const TEString &sourceExt)
{
    for (auto &pair : GetEditorsMap())
    {
        if (pair.second && pair.second->CanImportExtension(sourceExt))
            return pair.second;
    }
    return nullptr;
}

TEString AssetEditorRegistry::BuildImportFileDialogFilter()
{
    TEArray<TEString> allExts;
    for (auto &pair : GetEditorsMap())
    {
        if (!pair.second)
            continue;
        for (const auto &ext : pair.second->GetSupportedImportExtensions())
        {
            if (!allExts.Contains(ext))
                allExts.Add(ext);
        }
    }

    if (allExts.IsEmpty())
    {
        return "Image Files (*.png;*.jpg;*.jpeg;*.tga;*.bmp)\0*.png;*.jpg;*.jpeg;*.tga;*.bmp\0All Files (*.*)\0*.*\0";
    }

    TEString patterns = "";
    for (size_t i = 0; i < allExts.Num(); ++i)
    {
        patterns += "*" + allExts[i];
        if (i + 1 < allExts.Num())
            patterns += ";";
    }

    TEString filter = "Supported Asset Files (" + patterns + ")\0" + patterns + "\0All Files (*.*)\0*.*\0";
    return filter;
}

void AssetEditorRegistry::OpenImportDialog(const TEString &targetDirectory, const TEString &sourceFilePath)
{
    TEString source = sourceFilePath;
    if (source.IsEmpty())
    {
        TEString filter = BuildImportFileDialogFilter();
        source = PlatformUtils::OpenFile(filter.c_str());
    }

    if (source.IsEmpty() || !TEFileSystem::Exists(source))
        return;

    TEString ext = source.GetExtension();
    auto editor = GetEditorForImportExtension(ext);
    if (!editor)
    {
        TE_CORE_WARN("AssetEditorRegistry::OpenImportDialog: No AssetEditor registered that supports importing '{0}'",
                     ext.c_str());
        return;
    }

    AssetImportConfig config;
    config.SourceFilePath = source;
    config.TargetDirectory = targetDirectory.IsEmpty() ? "Assets" : targetDirectory;
    config.TargetAssetName = source.GetStem();
    config.TargetExtension = editor->GetImportTargetExtension(ext);
    config.AssetType = editor->GetAssetType();

    editor->OnInitImportConfig(config);

    s_ActiveImportConfig = config;
    s_ActiveImportEditor = editor;
    s_ShowImportModal = true;
    s_OpenImportPopupTriggered = true;
}

void AssetEditorRegistry::OpenBatchImportDialog(const TEString &targetDirectory,
                                                const TEArray<TEString> &sourceFilePaths)
{
    s_BatchCandidates.Clear();
    for (const auto &source : sourceFilePaths)
    {
        if (source.IsEmpty() || !TEFileSystem::Exists(source))
            continue;
        TEString ext = source.GetExtension();
        auto editor = GetEditorForImportExtension(ext);
        if (!editor)
            continue;

        BatchCandidate cand;
        cand.Config.SourceFilePath = source;
        cand.Config.TargetDirectory = targetDirectory.IsEmpty() ? "Assets" : targetDirectory;
        cand.Config.TargetAssetName = source.GetStem();
        cand.Config.TargetExtension = editor->GetImportTargetExtension(ext);
        cand.Config.AssetType = editor->GetAssetType();
        editor->OnInitImportConfig(cand.Config);
        cand.Editor = editor;
        cand.Selected = true;
        s_BatchCandidates.Add(cand);
    }

    if (!s_BatchCandidates.IsEmpty())
    {
        s_ShowBatchModal = true;
        s_OpenBatchPopupTriggered = true;
    }
}

void AssetEditorRegistry::Clear()
{
    auto &openTabs = GetOpenTabs();
    for (auto &tab : openTabs)
    {
        EditorSaveManager::UnregisterSavable(tab.AssetPath);
    }
    GetEditorsMap().Clear();
    GetOpenTabs().Clear();
    s_AssetPickerSearchBar.reset();
}
