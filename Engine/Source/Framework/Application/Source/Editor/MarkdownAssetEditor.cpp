#include "PreRequisites.h"
#include "MarkdownAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

TEString MarkdownAssetEditor::CreateDefaultTemplate(const TEString &name) const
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

void MarkdownAssetEditor::DrawEditor(EditorTab &tab)
{
    auto mdAsset = DynamicCastRef<MarkdownAsset>(tab.LoadedAsset);
    if (!mdAsset)
    {
        mdAsset = CreateRef<MarkdownAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            mdAsset->LoadFromFile(tab.AssetPath);
        if (mdAsset->GetContent().IsEmpty())
            mdAsset->SetContent(CreateDefaultTemplate(mdAsset->GetName()));
        tab.LoadedAsset = mdAsset;
        m_ViewMode = EMarkdownEditorMode::Preview;
    }
    if (!mdAsset)
        return;

    // --- Top Toolbar ---
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "Document: %s", mdAsset->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.c_str());

    TimeGUI::SameLine();
    TimeGUI::Spacing();
    TimeGUI::SameLine();

    // Single Edit (Split View) / Preview toggle
    bool isEditing = (m_ViewMode != EMarkdownEditorMode::Preview);
    if (EditorUtils::PrimaryButton(isEditing ? "Preview##MDToggle" : "Edit##MDToggle"))
    {
        m_ViewMode = isEditing ? EMarkdownEditorMode::Preview : EMarkdownEditorMode::Split;
    }

    TimeGUI::SameLine();
    TimeGUI::Spacing();
    TimeGUI::SameLine();

    if (EditorUtils::SuccessIconButton("Save Document", "UI/SaveIcon"))
    {
        if (mdAsset->SaveToFile(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        }
    }

    TimeGUI::Separator();

    TEString content = mdAsset->GetContent();
    float availW = TimeGUI::GetContentRegionAvail().x;
    float availH = TimeGUI::GetContentRegionAvail().y;

    if (m_ViewMode == EMarkdownEditorMode::Source)
    {
        // Fullscreen Raw Text Editor
        if (TimeGUI::InputTextMultiline("##MDSource", content, TEVector2(availW, availH)))
        {
            mdAsset->SetContent(content);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    else if (m_ViewMode == EMarkdownEditorMode::Preview)
    {
        // Fullscreen Rendered Markdown View
        TimeGUI::BeginChild("##MDPreviewFull", TEVector2(availW, availH), true);
        if (m_Viewer.RenderInteractive(content))
        {
            mdAsset->SetContent(content);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::EndChild();
    }
    else // Split View
    {
        float splitW = (availW - 10.0f) * 0.5f;

        // Left Pane: Source Editor + Helper Picks
        TimeGUI::BeginChild("##MDSplitLeft", TEVector2(splitW, availH), false);

        auto insertSnippet = [&](const TEString &snippet)
        {
            if (!content.IsEmpty() && !content.EndsWith("\n"))
                content += "\n";
            content += snippet;
            mdAsset->SetContent(content);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        };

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
        TimeGUI::SameLine();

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
        TimeGUI::SameLine();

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
        TimeGUI::SameLine();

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

        TimeGUI::Separator();
        if (TimeGUI::InputTextMultiline("##MDSourceSplit", content, TEVector2(splitW, availH - 36.0f)))
        {
            mdAsset->SetContent(content);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::EndChild();

        TimeGUI::SameLine();

        // Right Pane: Live Rendered Preview
        TimeGUI::BeginChild("##MDSplitRight", TEVector2(splitW, availH), true);
        TimeGUI::TextDisabled("Live GFM & Flowchart Preview");
        TimeGUI::Separator();
        if (m_Viewer.RenderInteractive(content))
        {
            mdAsset->SetContent(content);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::EndChild();
    }
}

void MarkdownAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MarkdownIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float h = max.y - min.y;
    float pad = w * 0.12f;

    // Document Card Background in Deep Teal/Slate
    dl.AddRectFilled(min, max, TIMEGUI_COL32(30, 110, 130, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(20, 28, 35, 255), 2.0f);

    // Document lines simulation
    float lineStep = (iMax.y - iMin.y) * 0.20f;
    for (int i = 1; i <= 3; ++i)
    {
        float y = iMin.y + i * lineStep;
        float rightPad = (i == 3) ? (iMax.x - iMin.x) * 0.4f : (iMax.x - iMin.x) * 0.15f;
        dl.AddLine(TEVector2(iMin.x + 4.0f, y), TEVector2(iMax.x - rightPad, y), TIMEGUI_COL32(120, 200, 220,
    220), 1.5f);
    }
    */
}

TE_REGISTER_ASSET_EDITOR(MarkdownAssetEditor);
