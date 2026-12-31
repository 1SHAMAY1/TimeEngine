#include "PreRequisites.h"
#include "Widgets/UIMarkdownViewer.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include <md4c.h>

static void RenderInlineText(const TEString &text, const TEColor &baseColor = TEColor(0.90f, 0.92f, 0.95f, 1.0f))
{
    if (text.empty())
        return;

    struct InlineSpan
    {
        TEString Text;
        TEColor Color;
        TEString Tooltip;
        bool IsCode = false;
    };

    const TEColor boldColor(1.0f, 1.0f, 1.0f, 1.0f);
    const TEColor italicColor(0.84f, 0.88f, 0.96f, 1.0f);
    const TEColor codeColor(0.98f, 0.82f, 0.50f, 1.0f);
    const TEColor linkColor(0.36f, 0.78f, 1.0f, 1.0f);

    TEArray<InlineSpan> spans;
    const size_t len = text.length();
    size_t i = 0;

    auto pushPlain = [&](const TEString &s)
    {
        if (!s.empty())
            spans.Add({s, baseColor, "", false});
    };

    TEString plain;
    while (i < len)
    {
        // Inline code: `...`
        if (text[i] == '`')
        {
            size_t end = text.find('`', i + 1);
            if (end != TEString::npos)
            {
                pushPlain(plain);
                plain.Clear();
                spans.Add({text.substr(i + 1, end - i - 1), codeColor, "", true});
                i = end + 1;
                continue;
            }
        }

        // Link: [label](url)
        if (text[i] == '[')
        {
            size_t closeBracket = text.find(']', i + 1);
            if (closeBracket != TEString::npos && closeBracket + 1 < len && text[closeBracket + 1] == '(')
            {
                size_t closeParen = text.find(')', closeBracket + 2);
                if (closeParen != TEString::npos)
                {
                    pushPlain(plain);
                    plain.Clear();
                    TEString label = text.substr(i + 1, closeBracket - i - 1);
                    TEString url = text.substr(closeBracket + 2, closeParen - closeBracket - 2);
                    // Strip backticks inside link label if present
                    label = label.Replace("`", "");
                    spans.Add({label, linkColor, url, false});
                    i = closeParen + 1;
                    continue;
                }
            }
        }

        // Bold: **...**
        if (i + 1 < len && text[i] == '*' && text[i + 1] == '*')
        {
            size_t end = text.find("**", i + 2);
            if (end != TEString::npos)
            {
                pushPlain(plain);
                plain.Clear();
                TEString inner = text.substr(i + 2, end - i - 2);
                // Handle **[label](url)** cleanly
                if (inner.StartsWith("[") && inner.Contains("](") && inner.EndsWith(")"))
                {
                    int cb = inner.Find("](");
                    TEString label = inner.Mid(1, (size_t)cb - 1).Replace("`", "");
                    TEString url = inner.Mid((size_t)cb + 2, inner.length() - (size_t)cb - 3);
                    spans.Add({label, linkColor, url, false});
                }
                else
                {
                    inner = inner.Replace("`", "");
                    spans.Add({inner, boldColor, "", false});
                }
                i = end + 2;
                continue;
            }
        }

        // Italic: *...*
        if (text[i] == '*')
        {
            size_t end = text.find('*', i + 1);
            if (end != TEString::npos && end > i + 1)
            {
                pushPlain(plain);
                plain.Clear();
                spans.Add({text.substr(i + 1, end - i - 1), italicColor, "", false});
                i = end + 1;
                continue;
            }
        }

        plain += text[i];
        ++i;
    }
    pushPlain(plain);

    const float availW = TimeGUI::GetContentWidth();
    float curX = 0.0f;
    bool inRow = false;

    for (const auto &span : spans)
    {
        if (span.Text.empty())
            continue;

        // Split span into words for clean wrapping
        TEArray<TEString> words = span.Text.Split(' ');
        for (size_t w = 0; w < words.Num(); ++w)
        {
            TEString piece = words[w];
            if (w + 1 < words.Num())
                piece += " ";

            if (piece.empty())
                continue;

            const float pieceW = TECast<float>(piece.Length()) * 7.5f;
            if (inRow && curX + pieceW > availW && availW > 40.0f)
            {
                TimeGUI::EndRow();
                inRow = false;
                curX = 0.0f;
            }
            if (!inRow)
            {
                TimeGUI::BeginRow(0.0f);
                inRow = true;
            }

            TimeGUI::TextColored(span.Color, piece);
            if (!span.Tooltip.empty() && TimeGUI::IsItemHovered())
            {
                TimeGUI::SetTooltip(span.Tooltip);
            }

            curX += pieceW;
        }
    }
    if (inRow)
        TimeGUI::EndRow();
}

void UIMarkdownViewer::RenderAlertBox(const TEString &alertType, const TEString &alertBody)
{
    const UITheme theme = TimeGUI::GetTheme();
    TEColor bannerColor = theme.Accent;
    TEString title = "NOTE";

    if (alertType.Equals("TIP", ESearchCase::IgnoreCase))
    {
        bannerColor = theme.Success;
        title = "TIP";
    }
    else if (alertType.Equals("IMPORTANT", ESearchCase::IgnoreCase))
    {
        bannerColor = theme.AccentHover;
        title = "IMPORTANT";
    }
    else if (alertType.Equals("WARNING", ESearchCase::IgnoreCase))
    {
        bannerColor = theme.Warning;
        title = "WARNING";
    }
    else if (alertType.Equals("CAUTION", ESearchCase::IgnoreCase))
    {
        bannerColor = theme.Error;
        title = "CAUTION";
    }

    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    float availW = TimeGUI::GetContentWidth();
    if (availW < 100.0f)
        availW = 100.0f;

    const float approxCharsPerLine = Max(16.0f, (availW - 24.0f) / 7.5f);
    size_t estLines = 1;
    size_t curLineLen = 0;
    for (size_t i = 0; i < alertBody.length(); ++i)
    {
        if (alertBody[i] == '\n')
        {
            ++estLines;
            curLineLen = 0;
        }
        else if (++curLineLen >= static_cast<size_t>(approxCharsPerLine))
        {
            ++estLines;
            curLineLen = 0;
        }
    }
    const float alertH = 26.0f + static_cast<float>(estLines) * 18.0f + 16.0f;

    {
        UITheme alertTheme = theme;
        alertTheme.PanelBg = TEColor(bannerColor.r * 0.15f, bannerColor.g * 0.15f, bannerColor.b * 0.15f, 0.4f);
        ScopedTheme alertThemeScope(alertTheme);

        PanelConfig pcfg;
        pcfg.Width = UIDimension::Px(availW);
        pcfg.Height = UIDimension::Px(alertH);
        pcfg.Border = true;
        if (ScopedPanel alertPanel{TEString::Printf("##Alert_%s_%zu", alertType.c_str(), alertBody.length()), pcfg})
        {
            TimeGUI::TextColored(bannerColor, "[!" + title + "]");
            TimeGUI::TextWrapped(alertBody, availW - 16.0f);
        }
    }

    const TimeGUIRect rect = TimeGUI::GetItemRect();
    const float barH = (rect.H > 0.0f) ? rect.H : alertH;
    dl.AddLine(TEVector2(rect.X, rect.Y), TEVector2(rect.X, rect.Y + barH), bannerColor, 4.0f);
}

void UIMarkdownViewer::RenderCodeBlock(const TEString &lang, const TEString &code)
{
    const float availW = TimeGUI::GetContentWidth();
    UITheme codeTheme = TimeGUI::GetTheme();
    codeTheme.PanelBg = codeTheme.Background;
    ScopedTheme codeThemeScope(codeTheme);

    size_t codeLines = 1;
    for (size_t i = 0; i < code.length(); ++i)
    {
        if (code[i] == '\n')
            ++codeLines;
    }
    const float codeH = (lang.empty() ? 0.0f : 26.0f) + static_cast<float>(codeLines) * 16.0f + 20.0f;

    PanelConfig pcfg;
    pcfg.Width = UIDimension::Px(availW);
    pcfg.Height = UIDimension::Px(codeH);
    pcfg.Border = true;
    if (ScopedPanel codePanel{TEString::Printf("##CodeBlock_%zu", code.length()), pcfg})
    {
        if (!lang.empty())
        {
            TimeGUI::TextDisabled("[" + lang + "]");
            TimeGUI::Separator();
        }
        TimeGUI::Text(code);
    }
}

void UIMarkdownViewer::RenderFlowchartBlock(const TEString &flowchartCode)
{
    // Parse flowchart syntax (e.g., A -> B -> C or A[Start] --> B{Decision} --> C[End])
    TEArray<FlowchartNode> nodes;
    TEArray<FlowchartEdge> edges;

    TEArray<TEString> lines = flowchartCode.Split('\n');
    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (line.empty() || line.StartsWith("flowchart") || line.StartsWith("graph"))
            continue;

        // Simple arrow connection parser: NodeA -> NodeB or NodeA --> NodeB
        TEArray<TEString> parts = line.Split("->");
        if (parts.Num() < 2)
        {
            parts = line.Split("-->");
        }

        if (parts.Num() >= 2)
        {
            for (size_t i = 0; i < parts.Num() - 1; ++i)
            {
                TEString from = parts[i].Trim();
                TEString to = parts[i + 1].Trim();

                // Check if node exists or add
                auto findOrAdd = [&](const TEString &raw) -> TEString
                {
                    TEString cleanId = raw;
                    TEString label = raw;
                    bool isDec = false;

                    if (raw.Contains("[") && raw.Contains("]"))
                    {
                        int start = raw.Find("[");
                        int end = raw.Find("]");
                        cleanId = raw.Left((size_t)start).Trim();
                        label = raw.Mid((size_t)start + 1, (size_t)(end - start - 1));
                    }
                    else if (raw.Contains("{") && raw.Contains("}"))
                    {
                        int start = raw.Find("{");
                        int end = raw.Find("}");
                        cleanId = raw.Left((size_t)start).Trim();
                        label = raw.Mid((size_t)start + 1, (size_t)(end - start - 1));
                        isDec = true;
                    }

                    bool exists = false;
                    for (const auto &n : nodes)
                    {
                        if (n.ID == cleanId)
                        {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists)
                    {
                        FlowchartNode n;
                        n.ID = cleanId;
                        n.Label = label;
                        n.IsDecision = isDec;
                        nodes.Add(n);
                    }
                    return cleanId;
                };

                TEString uFrom = findOrAdd(from);
                TEString uTo = findOrAdd(to);
                edges.Add({uFrom, uTo, ""});
            }
        }
    }

    // Layout nodes horizontally
    float startX = 40.0f;
    float startY = 30.0f;
    float spacingX = 180.0f;
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        nodes[i].Position = TEVector2(startX + (float)i * spacingX, startY);
    }

    // Draw Flowchart Canvas
    const float availW = TimeGUI::GetContentWidth();
    const float canvasHeight = 120.0f;
    float canvasWidth = startX + (float)nodes.Num() * spacingX + 40.0f;
    if (canvasWidth < availW)
        canvasWidth = availW;

    const UITheme theme = TimeGUI::GetTheme();
    UITheme canvasTheme = theme;
    canvasTheme.PanelBg = theme.Background;
    ScopedTheme canvasThemeScope(canvasTheme);

    PanelConfig pcfg;
    pcfg.Width = UIDimension::Px(availW);
    pcfg.Height = UIDimension::Px(canvasHeight);
    pcfg.Border = true;
    if (ScopedPanel canvasPanel{"##FlowchartCanvas", pcfg})
    {
        const TimeGUIDrawList dl = TimeGUI::GetDrawList();
        TimeGUI::InvisibleButton("##FlowchartSpacer", TEVector2(canvasWidth, canvasHeight - 16.0f));
        const TimeGUIRect canvasRect = TimeGUI::GetItemRect();
        const TEVector2 canvasPos(canvasRect.X, canvasRect.Y);

        // Draw edges (bezier arrows)
        const TEColor edgeColor = theme.Accent;
        for (const auto &edge : edges)
        {
            FlowchartNode *srcNode = nullptr;
            FlowchartNode *dstNode = nullptr;
            for (auto &n : nodes)
            {
                if (n.ID == edge.FromID)
                    srcNode = &n;
                if (n.ID == edge.ToID)
                    dstNode = &n;
            }
            if (srcNode && dstNode)
            {
                TEVector2 p1 = canvasPos + srcNode->Position + TEVector2(srcNode->Size.x, srcNode->Size.y * 0.5f);
                TEVector2 p4 = canvasPos + dstNode->Position + TEVector2(0.0f, dstNode->Size.y * 0.5f);
                TEVector2 p2 = p1 + TEVector2(40.0f, 0.0f);
                TEVector2 p3 = p4 - TEVector2(40.0f, 0.0f);

                dl.AddBezierCubic(p1, p2, p3, p4, edgeColor, 2.5f);
                // Arrowhead lines
                dl.AddLine(p4, p4 + TEVector2(-8.0f, -5.0f), edgeColor, 2.0f);
                dl.AddLine(p4, p4 + TEVector2(-8.0f, 5.0f), edgeColor, 2.0f);
            }
        }

        // Draw nodes
        for (const auto &node : nodes)
        {
            TEVector2 nPos = canvasPos + node.Position;
            TEVector2 nMax = nPos + node.Size;

            if (node.IsDecision)
            {
                TEVector2 top(nPos.x + node.Size.x * 0.5f, nPos.y);
                TEVector2 right(nMax.x, nPos.y + node.Size.y * 0.5f);
                TEVector2 bottom(nPos.x + node.Size.x * 0.5f, nMax.y);
                TEVector2 left(nPos.x, nPos.y + node.Size.y * 0.5f);

                TEVector2 diamondPoints[4] = {top, right, bottom, left};
                dl.AddRectFilled(nPos, nMax, theme.WidgetBase, theme.WidgetRounding);
                dl.AddPolyline(diamondPoints, 4, theme.AccentHover, 2.0f, true);
            }
            else
            {
                dl.AddRectFilled(nPos, nMax, theme.PanelBg, theme.WidgetRounding);
                dl.AddRect(nPos, nMax, theme.Accent, theme.WidgetRounding, 1.8f);
            }

            dl.AddText(nPos + TEVector2(10.0f, node.Size.y * 0.3f), node.Label, theme.TextPrimary, 13.0f);
        }
    }
}

void UIMarkdownViewer::RenderTable(const TEArray<TEString> &tableLines)
{
    if (tableLines.IsEmpty())
        return;

    TEArray<TEString> headers = tableLines[0].Split('|');
    TEArray<TEString> cleanHeaders;
    for (const auto &h : headers)
    {
        TEString clean = h.Trim();
        if (!clean.empty())
            cleanHeaders.Add(clean);
    }

    if (cleanHeaders.IsEmpty())
        return;

    if (TimeGUI::BeginTable(TEString::Printf("##MDTable_%zu", tableLines.Num()), (int32_t)cleanHeaders.Num()))
    {
        for (const auto &h : cleanHeaders)
        {
            TimeGUI::TableSetupColumn(h);
        }
        TimeGUI::TableHeadersRow();

        // Rows (skipping header and separator lines)
        for (size_t r = 1; r < tableLines.Num(); ++r)
        {
            TEString rowStr = tableLines[r].Trim();
            if (rowStr.Contains("---") || rowStr.Contains(":---"))
                continue;

            TEArray<TEString> cols = rowStr.Split('|');
            TEArray<TEString> cleanCols;
            for (const auto &c : cols)
            {
                TEString clean = c.Trim();
                if (!clean.empty())
                    cleanCols.Add(clean);
            }

            TimeGUI::TableNextRow();
            for (int c = 0; c < (int)cleanHeaders.Num(); ++c)
            {
                TimeGUI::TableNextColumn();
                if (c < (int)cleanCols.Num())
                {
                    TimeGUI::Text(cleanCols[c]);
                }
            }
        }
        TimeGUI::EndTable();
    }
}

void UIMarkdownViewer::Render(const TEString &markdownText)
{
    TEString copy = markdownText;
    RenderInternal(copy, false);
}

bool UIMarkdownViewer::RenderInteractive(TEString &markdownText) { return RenderInternal(markdownText, true); }

bool UIMarkdownViewer::RenderInternal(TEString &markdownText, bool allowEdit)
{
    if (markdownText.empty())
    {
        TimeGUI::TextDisabled("Empty document.");
        return false;
    }

    bool modified = false;
    TEArray<TEString> lines = markdownText.Split('\n');
    bool inCodeBlock = false;
    TEString codeLang = "";
    TEString codeBuffer = "";

    bool inTable = false;
    TEArray<TEString> tableBuffer;

    bool inAlert = false;
    TEString alertType = "";
    TEString alertBuffer = "";

    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i];
        TEString trimmed = line.Trim();

        // Code Block Check
        if (trimmed.StartsWith("```"))
        {
            if (!inCodeBlock)
            {
                inCodeBlock = true;
                codeLang = trimmed.Mid(3).Trim();
                codeBuffer.Clear();
            }
            else
            {
                inCodeBlock = false;
                if (codeLang.Equals("flowchart", ESearchCase::IgnoreCase) ||
                    codeLang.Equals("mermaid", ESearchCase::IgnoreCase))
                {
                    RenderFlowchartBlock(codeBuffer);
                }
                else
                {
                    RenderCodeBlock(codeLang, codeBuffer);
                }
                codeLang.Clear();
                codeBuffer.Clear();
            }
            continue;
        }

        if (inCodeBlock)
        {
            codeBuffer += line + "\n";
            continue;
        }

        // Table check
        if (trimmed.StartsWith("|") && trimmed.EndsWith("|"))
        {
            inTable = true;
            tableBuffer.Add(trimmed);
            continue;
        }
        else if (inTable)
        {
            RenderTable(tableBuffer);
            tableBuffer.Clear();
            inTable = false;
        }

        // GitHub Alert check: > [!NOTE], > [!TIP], > [!WARNING], > [!CAUTION]
        if (trimmed.StartsWith("> [!"))
        {
            inAlert = true;
            int start = trimmed.Find("[!");
            int end = trimmed.Find("]");
            if (start != -1 && end != -1)
            {
                alertType = trimmed.Mid((size_t)start + 2, (size_t)(end - start - 2));
            }
            alertBuffer.Clear();
            continue;
        }
        else if (inAlert && trimmed.StartsWith(">"))
        {
            alertBuffer += trimmed.Mid(1).Trim() + " ";
            continue;
        }
        else if (inAlert)
        {
            RenderAlertBox(alertType, alertBuffer);
            inAlert = false;
            alertBuffer.Clear();
        }

        // Headings
        if (trimmed.StartsWith("# "))
        {
            RenderInlineText(trimmed.Mid(2), TEColor(0.3f, 0.7f, 1.0f, 1.0f));
            TimeGUI::Separator();
            continue;
        }
        if (trimmed.StartsWith("## "))
        {
            RenderInlineText(trimmed.Mid(3), TEColor(0.4f, 0.8f, 0.9f, 1.0f));
            TimeGUI::Separator();
            continue;
        }
        if (trimmed.StartsWith("### "))
        {
            RenderInlineText(trimmed.Mid(4), TEColor(0.85f, 0.85f, 0.85f, 1.0f));
            continue;
        }

        // Checkboxes / Task lists
        if (trimmed.StartsWith("- [ ] "))
        {
            bool val = false;
            if (TimeGUI::Checkbox(trimmed.Mid(6).c_str(), &val) && allowEdit)
            {
                int idx = line.Find("[ ]");
                if (idx != -1)
                {
                    line = line.Left((size_t)idx) + "[x]" + line.Mid((size_t)idx + 3);
                    modified = true;
                }
            }
            continue;
        }
        if (trimmed.StartsWith("- [x] ") || trimmed.StartsWith("- [X] "))
        {
            bool val = true;
            if (TimeGUI::Checkbox(trimmed.Mid(6).c_str(), &val) && allowEdit)
            {
                int idx = line.Find("[x]");
                if (idx == -1)
                    idx = line.Find("[X]");
                if (idx != -1)
                {
                    line = line.Left((size_t)idx) + "[ ]" + line.Mid((size_t)idx + 3);
                    modified = true;
                }
            }
            continue;
        }

        // Bullet points
        if (trimmed.StartsWith("- ") || trimmed.StartsWith("* "))
        {
            RenderInlineText("- " + trimmed.Mid(2));
            continue;
        }

        // Horizontal rule
        if (trimmed == "---" || trimmed == "***" || trimmed == "___")
        {
            TimeGUI::Separator();
            continue;
        }

        // Regular paragraph text
        if (!trimmed.empty())
        {
            RenderInlineText(trimmed);
        }
        else
        {
            TimeGUI::Spacing();
        }
    }

    // Flush trailing buffers
    if (inTable)
    {
        RenderTable(tableBuffer);
    }
    if (inAlert)
    {
        RenderAlertBox(alertType, alertBuffer);
    }

    if (modified && allowEdit)
    {
        markdownText.Clear();
        for (size_t i = 0; i < lines.Num(); ++i)
        {
            if (i > 0)
                markdownText += "\n";
            markdownText += lines[i];
        }
    }
    return modified;
}
