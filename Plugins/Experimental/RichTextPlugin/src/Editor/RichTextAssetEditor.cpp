#include "Editor/RichTextAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
static void SeedDefaultRichTextStyles(RichTextTable &table)
{
    RichTextStyle defStyle;
    defStyle.StyleName = "Default";
    defStyle.FontSize = 16.0f;
    defStyle.TextColor = TEColor(0.92f, 0.94f, 0.98f, 1.0f);
    table.SetStyle("Default", defStyle);

    RichTextStyle headerStyle;
    headerStyle.StyleName = "Header";
    headerStyle.FontSize = 22.0f;
    headerStyle.Scale = 1.25f;
    headerStyle.Bold = true;
    headerStyle.TextColor = TEColor(1.0f, 0.84f, 0.25f, 1.0f);
    table.SetStyle("Header", headerStyle);

    RichTextStyle dmgStyle;
    dmgStyle.StyleName = "Damage";
    dmgStyle.FontSize = 18.0f;
    dmgStyle.Bold = true;
    dmgStyle.TextColor = TEColor(1.0f, 0.30f, 0.25f, 1.0f);
    dmgStyle.Effect = ERichTextEffect::Shake;
    dmgStyle.EffectParams = TEVector4(3.0f, 2.5f, 2.0f, 1.0f);
    table.SetStyle("Damage", dmgStyle);

    RichTextStyle hiStyle;
    hiStyle.StyleName = "Highlight";
    hiStyle.FontSize = 16.0f;
    hiStyle.Bold = true;
    hiStyle.TextColor = TEColor(0.15f, 0.90f, 1.0f, 1.0f);
    hiStyle.Effect = ERichTextEffect::Wave;
    hiStyle.EffectParams = TEVector4(2.5f, 3.0f, 2.0f, 1.0f);
    table.SetStyle("Highlight", hiStyle);

    RichTextStyle linkStyle;
    linkStyle.StyleName = "Link";
    linkStyle.FontSize = 16.0f;
    linkStyle.Underline = true;
    linkStyle.TextColor = TEColor(0.40f, 0.75f, 1.0f, 1.0f);
    linkStyle.LinkID = "doc_link";
    table.SetStyle("Link", linkStyle);
}

static unsigned int RichColorToU32(const TEColor &c)
{
    uint8_t r = static_cast<uint8_t>(Clamp(c.r, 0.0f, 1.0f) * 255.0f);
    uint8_t g = static_cast<uint8_t>(Clamp(c.g, 0.0f, 1.0f) * 255.0f);
    uint8_t b = static_cast<uint8_t>(Clamp(c.b, 0.0f, 1.0f) * 255.0f);
    uint8_t a = static_cast<uint8_t>(Clamp(c.a, 0.0f, 1.0f) * 255.0f);
    return TIMEGUI_COL32(r, g, b, a);
}

static TEColor RichHSVToRGB(float h, float s, float v)
{
    float r = 1.0f, g = 1.0f, b = 1.0f;
    int i = static_cast<int>(h * 6.0f);
    float f = h * 6.0f - static_cast<float>(i);
    float p = v * (1.0f - s);
    float q = v * (1.0f - f * s);
    float t = v * (1.0f - (1.0f - f) * s);
    switch (i % 6)
    {
    case 0:
        r = v;
        g = t;
        b = p;
        break;
    case 1:
        r = q;
        g = v;
        b = p;
        break;
    case 2:
        r = p;
        g = v;
        b = t;
        break;
    case 3:
        r = p;
        g = q;
        b = v;
        break;
    case 4:
        r = t;
        g = p;
        b = v;
        break;
    case 5:
        r = v;
        g = p;
        b = q;
        break;
    }
    return TEColor(r, g, b, 1.0f);
}

struct ResolvedPreviewSpan
{
    TEString Text;
    RichTextStyle Style;
};

static TEArray<ResolvedPreviewSpan> ParseWithStyleTable(const TEString &markup, const RichTextTable &table)
{
    TEArray<ResolvedPreviewSpan> out;
    RichTextStyle defaultStyle = table.HasStyle("Default") ? table.GetStyle("Default") : RichTextStyle{};
    TEArray<RichTextStyle> stack;
    stack.Add(defaultStyle);

    size_t i = 0;
    TEString accum;
    auto flushAccum = [&]()
    {
        if (!accum.IsEmpty())
        {
            out.Add({accum, stack.Back()});
            accum = "";
        }
    };

    while (i < markup.Length())
    {
        if (markup[i] == '<')
        {
            int closeIdx = markup.Find(">", TECast<int>(i + 1));
            if (closeIdx > static_cast<int>(i))
            {
                TEString tag = markup.Mid(i + 1, static_cast<size_t>(closeIdx) - i - 1).Trim();
                if (tag.StartsWith("/"))
                {
                    flushAccum();
                    if (stack.Size() > 1)
                        stack.PopBack();
                    i = static_cast<size_t>(closeIdx) + 1;
                    continue;
                }
                else if (table.HasStyle(tag))
                {
                    flushAccum();
                    stack.Add(table.GetStyle(tag, defaultStyle));
                    i = static_cast<size_t>(closeIdx) + 1;
                    continue;
                }
            }
        }
        accum += markup[i];
        ++i;
    }
    flushAccum();
    return out;
}
} // namespace

RichTextAssetEditor::RichTextAssetEditor() = default;

TEString RichTextAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "RichTextTable: " + name + "\nRowDataType: RichTextDataAsset\nRowCount: 0\n";
}

void RichTextAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &assetWorld = AssetWorld::Get();
    auto table = (tab.LoadedAssetHandle != 0) ? assetWorld.GetPayloadRef<RichTextTable>(tab.LoadedAssetHandle) : nullptr;
    if (!table)
    {
        table = CreateRef<RichTextTable>(tab.Title);
        if (TEFileSystem::Exists(tab.AssetPath))
            table->LoadFromFile(tab.AssetPath);
        if (table->GetRowCount() == 0)
            SeedDefaultRichTextStyles(*table);
        if (tab.LoadedAssetHandle != 0)
            assetWorld.SetPayloadRef<RichTextTable>(tab.LoadedAssetHandle, table);

        TEArray<TEString> rows = table->GetRowNames();
        if (!rows.IsEmpty())
            m_SelectedStyleName = rows[0];
    }

    if (!table)
        return;

    float dt = TimeGUI::GetIO().DeltaTime;
    if (m_EnableAnim)
        m_TotalTime += dt;

    // Top Header Toolbar
    TimeGUI::TextColored(TEColor(0.25f, 0.85f, 1.0f, 1.0f), "RichText Style DataTable: %s",
                         tab.AssetPath.GetFilename().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%zu Styles)", table->GetRowCount());

    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 135.0f);
    if (EditorUtils::SuccessButton("Save (Ctrl+S)", TEVector2(120.0f, 24.0f)))
    {
        if (table->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::Separator();

    TimeGUI::Columns(2, "RichTextTableCols", true);
    static bool s_SetInitialColW = false;
    if (!s_SetInitialColW)
    {
        TimeGUI::SetColumnWidth(0, 270.0f);
        s_SetInitialColW = true;
    }

    // ── Left Column: Style Rows Table ────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Style Rows");

    TimeGUI::SetNextItemWidth(Max(110.0f, TimeGUI::GetContentRegionAvail().x - 36.0f));
    TimeGUI::InputTextWithHint("##NewRichStyleName", "New Style Key", m_NewStyleName);
    TimeGUI::SameLine();
    TimeGUI::PushID("AddRichStyleBtn");
    if (TimeGUI::InvisibleButton("##AddStyle", TEVector2(24.0f, 22.0f)))
    {
        TEString cleanKey = m_NewStyleName.Trim();
        if (!cleanKey.IsEmpty() && !table->HasStyle(cleanKey))
        {
            RichTextStyle newStyle;
            newStyle.StyleName = cleanKey;
            table->SetStyle(cleanKey, newStyle);
            m_SelectedStyleName = cleanKey;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    {
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 rMin = TimeGUI::GetItemRectMin();
        TEVector2 rMax = TimeGUI::GetItemRectMax();
        EditorUtils::DrawAddIcon(dl, (rMin + rMax) * 0.5f, 10.0f, TIMEGUI_COL32(70, 210, 110, 255));
    }
    TimeGUI::PopID();

    TimeGUI::Spacing();
    TimeGUI::BeginChild("StyleRowsList", TEVector2(0.0f, 0.0f), true);
    TEArray<TEString> rowNames = table->GetRowNames();
    TEString pendingDelete;

    for (const auto &rowName : rowNames)
    {
        RichTextStyle rowStyle = table->GetStyle(rowName);
        bool isSelected = (m_SelectedStyleName == rowName);

        TimeGUI::PushID(rowName.c_str());

        // Color swatch dot
        TEVector2 p = TimeGUI::GetCursorScreenPos();
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        dl.AddCircleFilled(TEVector2(p.x + 8.0f, p.y + 11.0f), 5.0f, RichColorToU32(rowStyle.TextColor));
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + 20.0f);

        float rowSelectableW = Max(80.0f, TimeGUI::GetContentRegionAvail().x - 28.0f);
        if (TimeGUI::Selectable(rowName.c_str(), isSelected, 0, TEVector2(rowSelectableW, 22.0f)))
        {
            m_SelectedStyleName = rowName;
        }

        if (rowNames.Size() > 1)
        {
            TimeGUI::SameLine();
            if (TimeGUI::InvisibleButton("##DelStyle", TEVector2(20.0f, 20.0f)))
                pendingDelete = rowName;
            TEVector2 dMin = TimeGUI::GetItemRectMin();
            TEVector2 dMax = TimeGUI::GetItemRectMax();
            EditorUtils::DrawCrossIcon(dl, (dMin + dMax) * 0.5f, 8.0f, TIMEGUI_COL32(230, 85, 85, 255));
        }

        TimeGUI::PopID();
    }

    if (!pendingDelete.IsEmpty())
    {
        table->RemoveRow(pendingDelete);
        if (m_SelectedStyleName == pendingDelete)
        {
            TEArray<TEString> remaining = table->GetRowNames();
            m_SelectedStyleName = remaining.IsEmpty() ? TEString("") : remaining[0];
        }
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::EndChild();

    // ── Right Column: Style Inspector & Live Tag Preview ─────────────────────
    TimeGUI::NextColumn();

    if (m_SelectedStyleName.IsEmpty() || !table->HasStyle(m_SelectedStyleName))
    {
        TEArray<TEString> rows = table->GetRowNames();
        if (!rows.IsEmpty())
            m_SelectedStyleName = rows[0];
    }

    if (!m_SelectedStyleName.IsEmpty() && table->HasStyle(m_SelectedStyleName))
    {
        RichTextStyle style = table->GetStyle(m_SelectedStyleName);
        bool styleChanged = false;

        EditorUtils::DrawSectionHeader(("Style Properties: " + m_SelectedStyleName).c_str());

        const float labelW = 135.0f;
        const float fieldX = TimeGUI::GetCursorPosX() + labelW;
        const float fieldW = Max(140.0f, TimeGUI::GetContentRegionAvail().x - labelW - 12.0f);

        TimeGUI::Text("Font Size");
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldX);
        TimeGUI::SetNextItemWidth(fieldW);
        if (TimeGUI::DragFloat("##FontSize", &style.FontSize, 0.5f, 8.0f, 72.0f, "%.0f px"))
            styleChanged = true;

        TimeGUI::Text("Scale");
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldX);
        TimeGUI::SetNextItemWidth(fieldW);
        if (TimeGUI::DragFloat("##Scale", &style.Scale, 0.05f, 0.25f, 4.0f, "%.2fx"))
            styleChanged = true;

        TimeGUI::Text("Text Color");
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldX);
        TimeGUI::SetNextItemWidth(fieldW);
        TEVector4 tc(style.TextColor.r, style.TextColor.g, style.TextColor.b, style.TextColor.a);
        if (TimeGUI::ColorEdit4("##TextColor", &tc.x))
        {
            style.TextColor = TEColor(tc.x, tc.y, tc.z, tc.w);
            styleChanged = true;
        }

        TimeGUI::Text("Formatting");
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldX);
        if (TimeGUI::Checkbox("Bold", &style.Bold))
            styleChanged = true;
        TimeGUI::SameLine();
        if (TimeGUI::Checkbox("Italic", &style.Italic))
            styleChanged = true;
        TimeGUI::SameLine();
        if (TimeGUI::Checkbox("Underline", &style.Underline))
            styleChanged = true;
        TimeGUI::SameLine();
        if (TimeGUI::Checkbox("Strike", &style.Strikethrough))
            styleChanged = true;

        TimeGUI::Text("Animation Effect");
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldX);
        TimeGUI::SetNextItemWidth(fieldW);
        const char *effectNames[] = {"None", "Wave", "Shake", "Rainbow", "Typewriter", "Fade"};
        int effectIdx = TECast<int>(style.Effect);
        if (TimeGUI::Combo("##Effect", &effectIdx, effectNames, 6))
        {
            style.Effect = TECast<ERichTextEffect>(effectIdx);
            styleChanged = true;
        }

        if (style.Effect != ERichTextEffect::None)
        {
            TimeGUI::Text("Effect Speed");
            TimeGUI::SameLine();
            TimeGUI::SetCursorPosX(fieldX);
            TimeGUI::SetNextItemWidth(fieldW);
            if (TimeGUI::SliderFloat("##EffSpeed", &style.EffectParams.x, 0.25f, 10.0f, "%.2f"))
                styleChanged = true;

            TimeGUI::Text("Amplitude / Int.");
            TimeGUI::SameLine();
            TimeGUI::SetCursorPosX(fieldX);
            TimeGUI::SetNextItemWidth(fieldW);
            if (TimeGUI::SliderFloat("##EffAmp", &style.EffectParams.y, 0.25f, 12.0f, "%.2f"))
                styleChanged = true;
        }

        TimeGUI::Text("Link Action ID");
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(fieldX);
        TimeGUI::SetNextItemWidth(fieldW);
        if (TimeGUI::InputTextWithHint("##LinkID", "Optional click action id", style.LinkID))
            styleChanged = true;

        if (styleChanged)
        {
            style.StyleName = m_SelectedStyleName;
            table->SetStyle(m_SelectedStyleName, style);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    TimeGUI::Spacing();
    EditorUtils::DrawSectionHeader("Live Style Table Preview");

    TimeGUI::Checkbox("Animate Effects", &m_EnableAnim);
    TimeGUI::SetNextItemWidth(-1.0f);
    TimeGUI::InputTextMultiline("##TestMarkup", m_TestMarkup, TEVector2(-1.0f, 70.0f));

    TEVector2 canvasP0 = TimeGUI::GetCursorScreenPos();
    TEVector2 canvasSz(Max(180.0f, TimeGUI::GetContentRegionAvail().x - 4.0f),
                       Max(140.0f, TimeGUI::GetContentRegionAvail().y - 6.0f));
    TEVector2 canvasP1(canvasP0.x + canvasSz.x, canvasP0.y + canvasSz.y);

    TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();
    drawList.AddRectFilled(canvasP0, canvasP1, TIMEGUI_COL32(18, 22, 28, 255), 4.0f);
    drawList.AddRect(canvasP0, canvasP1, TIMEGUI_COL32(50, 60, 75, 255), 4.0f);
    drawList.PushClipRect(canvasP0, canvasP1, true);

    TEArray<ResolvedPreviewSpan> spans = ParseWithStyleTable(m_TestMarkup, *table);
    const float pad = 12.0f;
    const float maxX = canvasP0.x + canvasSz.x - pad;
    float curX = canvasP0.x + pad;
    float curY = canvasP0.y + pad;
    const float lineStep = 22.0f;
    size_t drawnChars = 0;

    for (const auto &sp : spans)
    {
        for (size_t cIdx = 0; cIdx < sp.Text.Length(); ++cIdx)
        {
            char ch = sp.Text[cIdx];
            if (ch == '\r')
                continue;
            if (ch == '\n')
            {
                curX = canvasP0.x + pad;
                curY += lineStep;
                drawnChars++;
                continue;
            }

            TEString glyphStr = sp.Text.Mid(cIdx, 1);
            TEVector2 gSz = TimeGUI::CalcTextSize(glyphStr.c_str());
            if (curX + gSz.x > maxX && curX > canvasP0.x + pad)
            {
                curX = canvasP0.x + pad;
                curY += lineStep;
            }

            float ox = 0.0f;
            float oy = 0.0f;
            TEColor col = sp.Style.TextColor;

            if (m_EnableAnim)
            {
                if (sp.Style.Effect == ERichTextEffect::Wave)
                {
                    float speed = sp.Style.EffectParams.x > 0.0f ? sp.Style.EffectParams.x : 2.5f;
                    float amp = sp.Style.EffectParams.y > 0.0f ? sp.Style.EffectParams.y : 3.0f;
                    oy = Sin(m_TotalTime * speed * 2.0f + TECast<float>(drawnChars) * 0.45f) * amp;
                }
                else if (sp.Style.Effect == ERichTextEffect::Shake)
                {
                    float intensity = sp.Style.EffectParams.y > 0.0f ? sp.Style.EffectParams.y : 2.0f;
                    ox = Sin(m_TotalTime * 47.0f + TECast<float>(drawnChars) * 3.1f) * intensity;
                    oy = Cos(m_TotalTime * 53.0f + TECast<float>(drawnChars) * 2.7f) * intensity;
                }
                else if (sp.Style.Effect == ERichTextEffect::Rainbow)
                {
                    float speed = sp.Style.EffectParams.x > 0.0f ? sp.Style.EffectParams.x : 2.0f;
                    float rawHue = m_TotalTime * speed * 0.25f + TECast<float>(drawnChars) * 0.05f;
                    float hue = rawHue - Floor(rawHue);
                    col = RichHSVToRGB(hue, 0.85f, 1.0f);
                }
                else if (sp.Style.Effect == ERichTextEffect::Fade)
                {
                    float speed = sp.Style.EffectParams.x > 0.0f ? sp.Style.EffectParams.x : 2.0f;
                    col.a *= 0.35f + 0.65f * (0.5f + 0.5f * Sin(m_TotalTime * speed * 2.0f));
                }
            }

            TEVector2 drawPos(curX + ox, curY + oy);
            unsigned int colU32 = RichColorToU32(col);
            drawList.AddText(drawPos, colU32, glyphStr.c_str());
            if (sp.Style.Bold)
                drawList.AddText(TEVector2(drawPos.x + 1.0f, drawPos.y), colU32, glyphStr.c_str());
            if (sp.Style.Underline)
                drawList.AddLine(TEVector2(curX, curY + gSz.y), TEVector2(curX + gSz.x, curY + gSz.y), colU32, 1.2f);
            if (sp.Style.Strikethrough)
                drawList.AddLine(TEVector2(curX, curY + gSz.y * 0.5f), TEVector2(curX + gSz.x, curY + gSz.y * 0.5f),
                                 colU32, 1.2f);

            curX += gSz.x;
            drawnChars++;
        }
    }

    drawList.PopClipRect();
    TimeGUI::Dummy(canvasSz);
    TimeGUI::Columns(1);
}

void RichTextAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "RichTextPlugin/PluginIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(RichTextAssetEditor);
