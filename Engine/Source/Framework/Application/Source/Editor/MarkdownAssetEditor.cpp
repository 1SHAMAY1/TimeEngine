#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MarkdownAsset.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Widgets/UIMarkdownViewer.hpp"

enum class EMarkdownEditorMode : uint8
{
    Source = 0,
    Preview = 1,
    Split = 2
};

struct MarkdownTabState
{
    EMarkdownEditorMode ViewMode = EMarkdownEditorMode::Split;
    UIMarkdownViewer Viewer;
};

static TEMap<TEString, MarkdownTabState> &GetMarkdownTabStates()
{
    static TEMap<TEString, MarkdownTabState> s_TabStates;
    return s_TabStates;
}

static TEString CreateMarkdownDefaultBody(const TEString &name)
{
    return "# " + name +
           "\n\n"
           "> [!NOTE]\n"
           "> Created documentation asset in TimeEngine.\n\n"
           "## Features\n\n"
           "- [ ] Write documentation\n"
           "- [ ] Define architecture flow\n\n"
           "```flowchart\n"
           "Client -> Engine -> Renderer -> GPU\n"
           "```\n";
}

static TEString CreateMarkdownDefaultTemplate(const TEString &name)
{
    return "// AssetType: MarkdownAsset\n" + CreateMarkdownDefaultBody(name);
}

static void DrawMarkdownEditor(AssetEditorTabComponent &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    MarkdownTabState &state = GetMarkdownTabStates()[tab.AssetPath];
    MarkdownAsset *mdAsset = world.GetData<MarkdownAsset>(tab.LoadedAssetHandle);
    if (!mdAsset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "MarkdownAsset");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "MarkdownAsset", tab.AssetPath.GetStem(),
                                           tab.AssetPath);
        mdAsset = world.GetData<MarkdownAsset>(tab.LoadedAssetHandle);
        if (mdAsset && mdAsset->Content.IsEmpty())
            mdAsset->Content = CreateMarkdownDefaultBody(mdAsset->Name);
        state.ViewMode = EMarkdownEditorMode::Preview;
    }
    if (!mdAsset)
        return;

    TimeGUI::BeginRow(8.0f);
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "Document: " + mdAsset->Name);
    TimeGUI::TextMuted("(" + tab.AssetPath + ")");

    bool isEditing = (state.ViewMode != EMarkdownEditorMode::Preview);
    if (EditorUtils::PrimaryButton(isEditing ? "Preview##MDToggle" : "Edit##MDToggle"))
        state.ViewMode = isEditing ? EMarkdownEditorMode::Preview : EMarkdownEditorMode::Split;

    if (EditorUtils::SuccessIconButton("Save Document", "UI/SaveIcon"))
    {
        if (AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    TEString content = mdAsset->Content;
    float32 availW = TimeGUI::GetAvailableRegion().x;
    float32 availH = TimeGUI::GetAvailableRegion().y;

    if (state.ViewMode == EMarkdownEditorMode::Source)
    {
        if (TimeGUI::InputTextMultiline("##MDSource", content, TEVector2(availW, availH)))
        {
            mdAsset->Content = content;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    else if (state.ViewMode == EMarkdownEditorMode::Preview)
    {
        TimeGUI::BeginPanel("##MDPreviewFull", TEVector2(availW, availH), true);
        if (state.Viewer.RenderInteractive(content))
        {
            mdAsset->Content = content;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::EndPanel();
    }
    else
    {
        float32 splitW = (availW - 10.0f) * 0.5f;
        TimeGUI::BeginRow(8.0f);

        TimeGUI::BeginPanel("##MDSplitLeft", TEVector2(splitW, availH), false);

        auto insertSnippet = [&](const TEString &snippet)
        {
            if (!content.IsEmpty() && !content.EndsWith("\n"))
                content += "\n";
            content += snippet;
            mdAsset->Content = content;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        };

        TimeGUI::BeginRow(4.0f);
        if (TimeGUI::Button("Text v##MD"))
            TimeGUI::OpenPopup("##MDTextMenu");
        if (TimeGUI::BeginPopup("##MDTextMenu"))
        {
            if (TimeGUI::MenuItem("Heading 1 (#)"))
                insertSnippet("# Heading 1\n");
            if (TimeGUI::MenuItem("Heading 2 (##)"))
                insertSnippet("## Heading 2\n");
            if (TimeGUI::MenuItem("Heading 3 (###)"))
                insertSnippet("### Heading 3\n");
            TimeGUI::Separator();
            if (TimeGUI::MenuItem("Bold (**text**)"))
                insertSnippet("**bold text**");
            if (TimeGUI::MenuItem("Italic (*text*)"))
                insertSnippet("*italic text*");
            if (TimeGUI::MenuItem("Inline Code (`code`)"))
                insertSnippet("`code`");
            if (TimeGUI::MenuItem("Link ([title](url))"))
                insertSnippet("[Title](https://example.com)");
            if (TimeGUI::MenuItem("Divider (---)"))
                insertSnippet("\n---\n");
            TimeGUI::EndPopup();
        }

        if (TimeGUI::Button("Blocks v##MD"))
            TimeGUI::OpenPopup("##MDBlocksMenu");
        if (TimeGUI::BeginPopup("##MDBlocksMenu"))
        {
            if (TimeGUI::MenuItem("Bullet List (-)"))
                insertSnippet("- Item\n");
            if (TimeGUI::MenuItem("Task List (- [ ])"))
                insertSnippet("- [ ] Task\n");
            if (TimeGUI::MenuItem("Code Block (```cpp)"))
                insertSnippet("```cpp\n// code\n```\n");
            if (TimeGUI::MenuItem("Table (| Col |)"))
                insertSnippet("| Column A | Column B |\n|---|---|\n| Value 1 | Value 2 |\n");
            if (TimeGUI::MenuItem("Quote (>)"))
                insertSnippet("> Quote text\n");
            TimeGUI::EndPopup();
        }

        if (TimeGUI::Button("Callouts v##MD"))
            TimeGUI::OpenPopup("##MDCalloutsMenu");
        if (TimeGUI::BeginPopup("##MDCalloutsMenu"))
        {
            if (TimeGUI::MenuItem("Note [!NOTE]"))
                insertSnippet("> [!NOTE]\n> Note details.\n");
            if (TimeGUI::MenuItem("Tip [!TIP]"))
                insertSnippet("> [!TIP]\n> Helpful tip.\n");
            if (TimeGUI::MenuItem("Warning [!WARNING]"))
                insertSnippet("> [!WARNING]\n> Watch out.\n");
            if (TimeGUI::MenuItem("Caution [!CAUTION]"))
                insertSnippet("> [!CAUTION]\n> Critical warning.\n");
            TimeGUI::EndPopup();
        }

        if (TimeGUI::Button("Diagrams v##MD"))
            TimeGUI::OpenPopup("##MDDiagramsMenu");
        if (TimeGUI::BeginPopup("##MDDiagramsMenu"))
        {
            if (TimeGUI::MenuItem("Flowchart (Linear)"))
                insertSnippet("```flowchart\nInput -> Process -> Output\n```\n");
            if (TimeGUI::MenuItem("Flowchart (Decision)"))
                insertSnippet("```flowchart\nStart -> Check{Valid?} -> Done\n```\n");
            TimeGUI::EndPopup();
        }
        TimeGUI::EndRow();

        TimeGUI::Separator();
        if (TimeGUI::InputTextMultiline("##MDSourceSplit", content, TEVector2(splitW, availH - 36.0f)))
        {
            mdAsset->Content = content;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::EndPanel();

        TimeGUI::BeginPanel("##MDSplitRight", TEVector2(splitW, availH), true);
        TimeGUI::TextMuted("Live GFM & Flowchart Preview");
        TimeGUI::Separator();
        if (state.Viewer.RenderInteractive(content))
        {
            mdAsset->Content = content;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::EndPanel();
        TimeGUI::EndRow();
    }
}

static AssetEditorDescriptorComponent BuildMarkdownEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "MarkdownAsset";
    desc.Category = "Documentation";
    desc.Description = "Markdown & Flowchart Documentation Editor";
    desc.ImportHeaderLabel = "Import Markdown / Text Document";
    desc.ImportExtensions = {".md", ".markdown", ".txt"};
    desc.CanImportExtensionFn = [](const TEString &sourceExt)
    {
        return sourceExt.Equals(".md", ESearchCase::IgnoreCase) ||
               sourceExt.Equals(".markdown", ESearchCase::IgnoreCase) ||
               sourceExt.Equals(".txt", ESearchCase::IgnoreCase);
    };
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.CreateDefaultTemplateFn = &CreateMarkdownDefaultTemplate;
    desc.DrawEditorFn = &DrawMarkdownEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab) -> bool
    {
        if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
            return false;
        if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetMarkdownTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MarkdownIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(MarkdownAsset, BuildMarkdownEditorDesc)
