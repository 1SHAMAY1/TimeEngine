#pragma once

#include "AssetEditor.hpp"
#include "RichTextAnimator.hpp"
#include "RichTextLayout.hpp"
#include "RichTextParser.hpp"
#include "RichTextRenderer.hpp"
#include "RichTextTable.hpp"

class RichTextAssetEditor : public AssetEditor
{
public:
    RichTextAssetEditor();
    virtual ~RichTextAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "RichText"; }
    virtual TEString GetAssetExtension() const override { return ".terichtext"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".terichtext"}; }
    virtual TEString GetAssetCategory() const override { return "UI"; }
    virtual TEString GetAssetDescription() const override { return "RichText Style DataTable Asset (.terichtext)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    TEString m_SelectedStyleName = "Default";
    TEString m_NewStyleName = "CustomStyle";
    TEString m_TestMarkup = "<Header>TimeEngine RichText</Header>\n"
                            "<Default>Reusable style table for UI & Dialogue.</Default>\n"
                            "<Damage>-250 CRITICAL!</Damage>  <Highlight>Quest Updated</Highlight>\n"
                            "<Link>Open Docs</Link>";
    float m_TotalTime = 0.0f;
    bool m_EnableAnim = true;
};
