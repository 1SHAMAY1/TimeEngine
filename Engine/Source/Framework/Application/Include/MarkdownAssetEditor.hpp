#pragma once
#include "DataAssetEditor.hpp"
#include "MarkdownAsset.hpp"
#include "Widgets/UIMarkdownViewer.hpp"
#include "TimeGUI.hpp"

enum class EMarkdownEditorMode
{
    Source,
    Preview,
    Split
};

class TE_API MarkdownAssetEditor : public DataAssetEditor
{
public:
    MarkdownAssetEditor() = default;
    virtual ~MarkdownAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "MarkdownAsset"; }
    virtual TEString GetAssetCategory() const override { return "Documentation"; }
    virtual TEString GetAssetDescription() const override { return "Markdown & Flowchart Documentation Editor"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    EMarkdownEditorMode m_ViewMode = EMarkdownEditorMode::Split;
    UIMarkdownViewer m_Viewer;
};
