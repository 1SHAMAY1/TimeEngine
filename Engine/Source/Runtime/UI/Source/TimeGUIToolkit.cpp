#include "PreRequisites.h"
#include "TimeGUIToolkit.hpp"

bool TimeGUIToolkit::BeginToolWindow(const TEString &title, const WindowConfig &cfg)
{
    return TimeGUI::BeginWindow(title, cfg);
}

void TimeGUIToolkit::EndToolWindow() { TimeGUI::EndWindow(); }

bool TimeGUIToolkit::BeginCard(const TEString &title, const TEString &subtitle, const CardConfig &cfg)
{
    if (!TimeGUI::BeginCard(title, cfg))
        return false;
    if (!title.IsEmpty() && !title.StartsWith("##"))
        SectionHeader(title);
    if (!subtitle.IsEmpty())
    {
        TimeGUI::TextMuted(subtitle);
        TimeGUI::Spacing(4.0f);
    }
    return true;
}

void TimeGUIToolkit::EndCard() { TimeGUI::EndCard(); }

void TimeGUIToolkit::SectionHeader(const TEString &title, const TEString &tooltip)
{
    const UITheme theme = TimeGUI::GetTheme();
    TimeGUI::Spacing(4.0f);
    TimeGUI::Label(title, 13.5f, theme.TextPrimary);
    if (!tooltip.IsEmpty() && TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip(tooltip);
    TimeGUI::Separator();
}

void TimeGUIToolkit::BeginToolbar(float gap, float height) { TimeGUI::BeginRow(gap, height, UIAlign::Center); }

void TimeGUIToolkit::EndToolbar() { TimeGUI::EndRow(); }

bool TimeGUIToolkit::PillBar(const TEString &id, const TEArray<TEString> &labels, int32_t &activeIndex)
{
    bool changed = false;
    ScopedID scope(id);
    ScopedRow row(4.0f, 26.0f, UIAlign::Center);
    for (size_t i = 0; i < labels.Num(); ++i)
    {
        const bool isActive = (activeIndex == static_cast<int32_t>(i));
        ButtonConfig bcfg;
        bcfg.Primary = isActive;
        bcfg.Width = UIDimension::Fit();
        bcfg.Height = UIDimension::Px(24.0f);
        if (TimeGUI::Button(labels[i], bcfg))
        {
            if (!isActive)
            {
                activeIndex = static_cast<int32_t>(i);
                changed = true;
            }
        }
    }
    return changed;
}

bool TimeGUIToolkit::Dropdown(const TEString &label, int32_t &currentIndex, const TEArray<TEString> &items,
                              const TEString &tooltip)
{
    ComboConfig cfg;
    cfg.Width = UIDimension::Grow();
    cfg.Tooltip = tooltip;
    return TimeGUI::Dropdown(label, currentIndex, items, cfg);
}

bool TimeGUIToolkit::SearchBox(const TEString &id, TEString &query, const TEString &placeholder, float width)
{
    bool changed = false;
    ScopedID scope(id);
    const float avail = width > 0.0f ? width : 240.0f;
    const float clearBtnW = query.IsEmpty() ? 0.0f : 26.0f;
    const float inputW = (avail - clearBtnW - (query.IsEmpty() ? 0.0f : 4.0f) > 60.0f)
                             ? (avail - clearBtnW - (query.IsEmpty() ? 0.0f : 4.0f))
                             : 60.0f;
    if (TimeGUI::InputTextWithHint("##search", placeholder, query, UIDimension::Px(inputW)))
        changed = true;
    if (!query.IsEmpty())
    {
        if (TimeGUI::Button("x##clear", TEVector2(24.0f, 24.0f)))
        {
            query.Clear();
            changed = true;
        }
    }
    return changed;
}

bool TimeGUIToolkit::AssetSlot(const TEString &label, TEString &assetPath, const TEString &expectedPayloadType,
                               const TEString &tooltip)
{
    bool changed = false;
    if (BeginPropertyRow(label, tooltip))
    {
        const TEString display = assetPath.IsEmpty() ? TEString("<None>") : assetPath.GetFilename();
        ScopedRow row(4.0f, 24.0f, UIAlign::Center);
        ButtonConfig bcfg;
        bcfg.Align = UIButtonContentAlign::Left;
        bcfg.Width = UIDimension::Grow();
        bcfg.Height = UIDimension::Px(24.0f);
        bcfg.Tooltip = assetPath.IsEmpty() ? tooltip : assetPath;
        TimeGUI::Button(display + "##asset_slot_" + label, bcfg);

        if (TimeGUI::BeginDragDropTarget())
        {
            const UIDragDropPayload payload = TimeGUI::AcceptDragDropPayload(expectedPayloadType);
            if (payload.Active && payload.Data && payload.DataSize > 0)
            {
                assetPath = TEString(static_cast<const char *>(payload.Data), payload.DataSize);
                changed = true;
            }
            TimeGUI::EndDragDropTarget();
        }

        if (!assetPath.IsEmpty())
        {
            if (TimeGUI::Button("x##clear_" + label, TEVector2(22.0f, 24.0f)))
            {
                assetPath.Clear();
                changed = true;
            }
        }
        EndPropertyRow();
    }
    return changed;
}

bool TimeGUIToolkit::BeginPropertyRow(const TEString &label, const TEString &tooltip, float labelRatio)
{
    TEString cleanLabel = label;
    int hashPos = cleanLabel.Find("###");
    if (hashPos >= 0)
        cleanLabel = cleanLabel.Mid(0, static_cast<size_t>(hashPos));
    hashPos = cleanLabel.Find("##");
    if (hashPos >= 0)
        cleanLabel = cleanLabel.Mid(0, static_cast<size_t>(hashPos));

    TimeGUI::BeginRow(8.0f, 0.0f, UIAlign::Center);
    TimeGUI::PushID(label);
    if (!cleanLabel.IsEmpty())
    {
        const float availW = TimeGUI::GetContentWidth();
        const float clampedRatio = (labelRatio < 0.15f) ? 0.15f : (labelRatio > 0.75f ? 0.75f : labelRatio);
        float labelW = (availW > 80.0f) ? (availW * clampedRatio) : 70.0f;
        if (labelW < 68.0f)
            labelW = 68.0f;
        if (labelW > 145.0f)
            labelW = 145.0f;
        if (availW > 120.0f && labelW > availW * 0.45f)
            labelW = availW * 0.45f;

        TEString drawnLabel = cleanLabel;
        TEVector2 textSz = TimeGUI::CalcTextSize(drawnLabel, 13.0f);
        bool truncated = false;
        if (textSz.x > labelW && drawnLabel.Length() > 4u)
        {
            truncated = true;
            while (drawnLabel.Length() > 3u)
            {
                drawnLabel = drawnLabel.Left(drawnLabel.Length() - 1u);
                const TEString cand = drawnLabel + "...";
                textSz = TimeGUI::CalcTextSize(cand, 13.0f);
                if (textSz.x <= labelW)
                {
                    drawnLabel = cand;
                    break;
                }
            }
        }

        const UITheme theme = TimeGUI::GetTheme();
        TimeGUI::Label(drawnLabel, 13.0f, theme.TextMuted);
        if (TimeGUI::IsItemHovered())
        {
            if (!tooltip.IsEmpty())
                TimeGUI::SetTooltip(tooltip);
            else if (truncated)
                TimeGUI::SetTooltip(cleanLabel);
        }
        if (textSz.x < labelW)
            TimeGUI::Spacer(TEVector2(labelW - textSz.x, 1.0f));
    }
    return true;
}

void TimeGUIToolkit::EndPropertyRow()
{
    TimeGUI::PopID();
    TimeGUI::EndRow();
}

bool TimeGUIToolkit::BeginDataTable(const TEString &id, const TEArray<TEString> &headers, const TEArray<float> &weights,
                                    float outerWidth)
{
    if (headers.IsEmpty())
        return false;
    if (!TimeGUI::BeginTable(id, static_cast<int32_t>(headers.Num()), outerWidth))
        return false;
    for (size_t i = 0; i < headers.Num(); ++i)
    {
        const float w = (i < weights.Num()) ? weights[i] : 0.0f;
        TimeGUI::TableSetupColumn(headers[i], w);
    }
    TimeGUI::TableHeadersRow();
    return true;
}

void TimeGUIToolkit::EndDataTable() { TimeGUI::EndTable(); }

void TimeGUIToolkit::DrawDragGhost(const TEString &title, const TEString &subtitle)
{
    const UITheme theme = TimeGUI::GetTheme();
    const TEVector2 mp = TimeGUI::GetMousePos();
    const TEVector2 titleSz = TimeGUI::CalcTextSize(title, 12.5f);
    const TEVector2 subSz = subtitle.IsEmpty() ? TEVector2(0.0f, 0.0f) : TimeGUI::CalcTextSize(subtitle, 11.0f);
    const float w = ((titleSz.x > subSz.x ? titleSz.x : subSz.x) + 24.0f);
    const float h = subtitle.IsEmpty() ? 28.0f : 44.0f;
    const TEVector2 pMin(mp.x + 14.0f, mp.y + 14.0f);
    const TEVector2 pMax(pMin.x + w, pMin.y + h);

    const UIDrawList dl = TimeGUI::GetDrawList();
    dl.AddShadow(pMin, pMax, theme.WidgetRounding, 12.0f, TEColor(0.0f, 0.0f, 0.0f, 0.55f));
    dl.AddRoundedRectWithBorder(pMin, pMax, theme.WidgetRounding, theme.PanelBg, 1.0f, theme.Accent);
    dl.AddText(TEVector2(pMin.x + 12.0f, pMin.y + 6.0f), title, theme.TextPrimary, 12.5f);
    if (!subtitle.IsEmpty())
        dl.AddText(TEVector2(pMin.x + 12.0f, pMin.y + 23.0f), subtitle, theme.TextMuted, 11.0f);
}
