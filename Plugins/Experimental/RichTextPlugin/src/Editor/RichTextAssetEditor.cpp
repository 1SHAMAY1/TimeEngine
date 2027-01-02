#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MathUtils.hpp"
#include "RichTextAnimator.hpp"
#include "RichTextLayout.hpp"
#include "RichTextParser.hpp"
#include "RichTextRenderer.hpp"
#include "RichTextTable.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

struct RichTextTabState
{
    TEString SelectedStyleName = "Default";
    TEString NewStyleName = "CustomStyle";
    TEString TestMarkup = "<Header>TimeEngine RichText</Header>\n"
                          "<Default>Reusable style table for UI & Dialogue.</Default>\n"
                          "<Damage>-250 CRITICAL!</Damage>  <Highlight>Quest Updated</Highlight>\n"
                          "<Link>Open Docs</Link>";
    float TotalTime = 0.0f;
    bool EnableAnim = true;
};

static TEMap<TEString, RichTextTabState> &GetRichTextTabStates()
{
    static TEMap<TEString, RichTextTabState> s_States;
    return s_States;
}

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

static void DrawRichTextEditor(AssetEditorTabComponent &tab)
{
    RichTextTabState &st = GetRichTextTabStates()[tab.AssetPath];
    AssetWorld &assetWorld = AssetWorld::Get();
    auto table =
        (tab.LoadedAssetHandle != 0) ? assetWorld.GetPayloadRef<RichTextTable>(tab.LoadedAssetHandle) : nullptr;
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
            st.SelectedStyleName = rows[0];
    }

    if (!table)
        return;

    float dt = TimeGUI::GetDeltaTime();
    if (st.EnableAnim)
        st.TotalTime += dt;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.25f, 0.85f, 1.0f, 1.0f), "RichText Style DataTable: " + tab.AssetPath.GetFilename());
    TimeGUI::TextMuted(TEString::Format("(%zu Styles)", table->GetRowCount()));
    TimeGUI::Spacer(12.0f);
    if (EditorUtils::SuccessButton("Save (Ctrl+S)", TEVector2(120.0f, 24.0f)))
    {
        if (table->SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();
    TimeGUI::Separator();

    TimeGUI::BeginRow(8.0f);

    TimeGUI::BeginPanel("##RichTextLeftCol", TEVector2(270.0f, 0.0f), false);
    EditorUtils::SectionHeader("Style Rows", "Select, add, or remove named rich text style definitions.");

    TimeGUI::BeginRow(4.0f);
    TimeGUI::InputText("##NewRichStyleName", st.NewStyleName, "New Style Key");
    TimeGUI::PushID("AddRichStyleBtn");
    if (TimeGUI::InvisibleButton("##AddStyle", TEVector2(24.0f, 22.0f)))
    {
        TEString cleanKey = st.NewStyleName.Trim();
        if (!cleanKey.IsEmpty() && !table->HasStyle(cleanKey))
        {
            RichTextStyle newStyle;
            newStyle.StyleName = cleanKey;
            table->SetStyle(cleanKey, newStyle);
            st.SelectedStyleName = cleanKey;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    {
        TimeGUIDrawList dl = TimeGUI::GetDrawList();
        TEVector4 r = TimeGUI::GetItemRect();
        EditorUtils::DrawAddIcon(dl, TEVector2(r.x + r.z * 0.5f, r.y + r.w * 0.5f), 10.0f, 0xFF6ED246);
    }
    TimeGUI::PopID();
    TimeGUI::EndRow();

    TimeGUI::Spacer(6.0f);
    TimeGUI::BeginPanel("StyleRowsList", TEVector2(0.0f, 0.0f), true);
    TEArray<TEString> rowNames = table->GetRowNames();
    TEString pendingDelete;

    for (const auto &rowName : rowNames)
    {
        RichTextStyle rowStyle = table->GetStyle(rowName);
        bool isSelected = (st.SelectedStyleName == rowName);

        TimeGUI::PushID(rowName);
        TimeGUI::BeginRow(4.0f);
        TimeGUI::InvisibleButton("##Swatch", TEVector2(16.0f, 22.0f));
        {
            TEVector4 sr = TimeGUI::GetItemRect();
            TimeGUIDrawList dl = TimeGUI::GetDrawList();
            dl.AddCircleFilled(TEVector2(sr.x + 8.0f, sr.y + 11.0f), 5.0f, rowStyle.TextColor);
        }

        if (TimeGUI::Selectable(rowName, isSelected))
            st.SelectedStyleName = rowName;

        if (rowNames.Size() > 1)
        {
            if (TimeGUI::InvisibleButton("##DelStyle", TEVector2(20.0f, 20.0f)))
                pendingDelete = rowName;
            TEVector4 dr = TimeGUI::GetItemRect();
            TimeGUIDrawList dl = TimeGUI::GetDrawList();
            EditorUtils::DrawCrossIcon(dl, TEVector2(dr.x + dr.z * 0.5f, dr.y + dr.w * 0.5f), 8.0f, 0xFF5555E6);
        }

        TimeGUI::EndRow();
        TimeGUI::PopID();
    }

    if (!pendingDelete.IsEmpty())
    {
        table->RemoveRow(pendingDelete);
        if (st.SelectedStyleName == pendingDelete)
        {
            TEArray<TEString> remaining = table->GetRowNames();
            st.SelectedStyleName = remaining.IsEmpty() ? TEString("") : remaining[0];
        }
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::EndPanel();
    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("##RichTextRightCol", TEVector2(0.0f, 0.0f), false);

    if (st.SelectedStyleName.IsEmpty() || !table->HasStyle(st.SelectedStyleName))
    {
        TEArray<TEString> rows = table->GetRowNames();
        if (!rows.IsEmpty())
            st.SelectedStyleName = rows[0];
    }

    if (!st.SelectedStyleName.IsEmpty() && table->HasStyle(st.SelectedStyleName))
    {
        RichTextStyle style = table->GetStyle(st.SelectedStyleName);
        bool styleChanged = false;

        TEString styleHeader = "Style Properties: " + st.SelectedStyleName;
        EditorUtils::SectionHeader(styleHeader.c_str(),
                                   "Configure typography, color, formatting flags, and animation effects.");

        if (TimeGUI::DragFloat("Font Size##FontSize", &style.FontSize, 0.5f, 8.0f, 72.0f))
            styleChanged = true;
        if (TimeGUI::DragFloat("Scale##Scale", &style.Scale, 0.05f, 0.25f, 4.0f))
            styleChanged = true;
        if (TimeGUI::ColorEdit4("Text Color##TextColor", style.TextColor))
            styleChanged = true;

        TimeGUI::BeginRow(8.0f);
        TimeGUI::Text("Formatting");
        if (TimeGUI::Checkbox("Bold", &style.Bold))
            styleChanged = true;
        if (TimeGUI::Checkbox("Italic", &style.Italic))
            styleChanged = true;
        if (TimeGUI::Checkbox("Underline", &style.Underline))
            styleChanged = true;
        if (TimeGUI::Checkbox("Strike", &style.Strikethrough))
            styleChanged = true;
        TimeGUI::EndRow();

        TEArray<TEString> effectNames = {"None", "Wave", "Shake", "Rainbow", "Typewriter", "Fade"};
        int effectIdx = TECast<int>(style.Effect);
        if (TimeGUI::Combo("Animation Effect##Effect", &effectIdx, effectNames))
        {
            style.Effect = TECast<ERichTextEffect>(effectIdx);
            styleChanged = true;
        }

        if (style.Effect != ERichTextEffect::None)
        {
            if (TimeGUI::SliderFloat("Effect Speed##EffSpeed", &style.EffectParams.x, 0.25f, 10.0f))
                styleChanged = true;
            if (TimeGUI::SliderFloat("Amplitude / Int.##EffAmp", &style.EffectParams.y, 0.25f, 12.0f))
                styleChanged = true;
        }

        if (TimeGUI::InputText("Link Action ID##LinkID", style.LinkID, "Optional click action id"))
            styleChanged = true;

        if (styleChanged)
        {
            style.StyleName = st.SelectedStyleName;
            table->SetStyle(st.SelectedStyleName, style);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    TimeGUI::Spacer(6.0f);
    EditorUtils::SectionHeader("Live Style Table Preview",
                               "Type markup tags to preview styled and animated rich text output in real time.");

    TimeGUI::Checkbox("Animate Effects", &st.EnableAnim);
    TimeGUI::InputTextMultiline("##TestMarkup", st.TestMarkup, TEVector2(-1.0f, 70.0f));

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    TEVector2 canvasSz(Max(180.0f, avail.x - 4.0f), Max(140.0f, avail.y - 6.0f));
    TimeGUI::InvisibleButton("##RichTextPreviewCanvas", canvasSz);
    TEVector4 cr = TimeGUI::GetItemRect();
    TEVector2 canvasP0(cr.x, cr.y);
    TEVector2 canvasP1(cr.x + (cr.z > 1.0f ? cr.z : canvasSz.x), cr.y + (cr.w > 1.0f ? cr.w : canvasSz.y));

    TimeGUIDrawList drawList = TimeGUI::GetDrawList();
    drawList.AddRectFilled(canvasP0, canvasP1, TEColor::FromRGBA8(18, 22, 28, 255), 4.0f);
    drawList.AddRect(canvasP0, canvasP1, TEColor::FromRGBA8(50, 60, 75, 255), 4.0f);
    drawList.PushClipRect(canvasP0, canvasP1);

    TEArray<ResolvedPreviewSpan> spans = ParseWithStyleTable(st.TestMarkup, *table);
    const float pad = 12.0f;
    const float maxX = canvasP1.x - pad;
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
            TEVector2 gSz = TimeGUI::CalcTextSize(glyphStr);
            if (curX + gSz.x > maxX && curX > canvasP0.x + pad)
            {
                curX = canvasP0.x + pad;
                curY += lineStep;
            }

            float ox = 0.0f;
            float oy = 0.0f;
            TEColor col = sp.Style.TextColor;

            if (st.EnableAnim)
            {
                if (sp.Style.Effect == ERichTextEffect::Wave)
                {
                    float speed = sp.Style.EffectParams.x > 0.0f ? sp.Style.EffectParams.x : 2.5f;
                    float amp = sp.Style.EffectParams.y > 0.0f ? sp.Style.EffectParams.y : 3.0f;
                    oy = Sin(st.TotalTime * speed * 2.0f + TECast<float>(drawnChars) * 0.45f) * amp;
                }
                else if (sp.Style.Effect == ERichTextEffect::Shake)
                {
                    float intensity = sp.Style.EffectParams.y > 0.0f ? sp.Style.EffectParams.y : 2.0f;
                    ox = Sin(st.TotalTime * 47.0f + TECast<float>(drawnChars) * 3.1f) * intensity;
                    oy = Cos(st.TotalTime * 53.0f + TECast<float>(drawnChars) * 2.7f) * intensity;
                }
                else if (sp.Style.Effect == ERichTextEffect::Rainbow)
                {
                    float speed = sp.Style.EffectParams.x > 0.0f ? sp.Style.EffectParams.x : 2.0f;
                    float rawHue = st.TotalTime * speed * 0.25f + TECast<float>(drawnChars) * 0.05f;
                    float hue = rawHue - Floor(rawHue);
                    col = RichHSVToRGB(hue, 0.85f, 1.0f);
                }
                else if (sp.Style.Effect == ERichTextEffect::Fade)
                {
                    float speed = sp.Style.EffectParams.x > 0.0f ? sp.Style.EffectParams.x : 2.0f;
                    col.a *= 0.35f + 0.65f * (0.5f + 0.5f * Sin(st.TotalTime * speed * 2.0f));
                }
            }

            TEVector2 drawPos(curX + ox, curY + oy);
            drawList.AddText(drawPos, glyphStr, col);
            if (sp.Style.Bold)
                drawList.AddText(TEVector2(drawPos.x + 1.0f, drawPos.y), glyphStr, col);
            if (sp.Style.Underline)
                drawList.AddLine(TEVector2(curX, curY + gSz.y), TEVector2(curX + gSz.x, curY + gSz.y), col, 1.2f);
            if (sp.Style.Strikethrough)
                drawList.AddLine(TEVector2(curX, curY + gSz.y * 0.5f), TEVector2(curX + gSz.x, curY + gSz.y * 0.5f),
                                 col, 1.2f);

            curX += gSz.x;
            drawnChars++;
        }
    }

    drawList.PopClipRect();
    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

static AssetEditorDescriptorComponent BuildRichTextEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "RichTextTable";
    desc.Extension = ".teasset";
    desc.Category = "UI";
    desc.Description = "RichText Style DataTable Asset (.teasset)";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "RichTextTable: " + name + "\nRowDataType: RichTextDataAsset\nRowCount: 0\n"; };
    desc.DrawEditorFn = &DrawRichTextEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab)
    {
        if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
            return false;
        auto table = AssetWorld::Get().GetPayloadRef<RichTextTable>(tab.LoadedAssetHandle);
        if (table && table->SaveToFile(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetRichTextTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "RichTextPlugin/PluginIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(RichTextTable, BuildRichTextEditorDesc)
