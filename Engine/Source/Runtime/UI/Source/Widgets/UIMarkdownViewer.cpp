#include "PreRequisites.h"
#include "Widgets/UIMarkdownViewer.hpp"
#include "TimeGUI.hpp"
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

    float availW = TimeGUI::GetContentRegionAvail().x;
    float curX = 0.0f;
    bool firstOnLine = true;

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

            float pieceW = TimeGUI::CalcTextSize(piece.c_str()).x;
            if (!firstOnLine && curX + pieceW > availW && availW > 40.0f)
            {
                curX = 0.0f;
                firstOnLine = true;
            }
            if (!firstOnLine)
                TimeGUI::SameLine(0.0f, 0.0f);

            TimeGUI::TextColored(span.Color, "%s", piece.c_str());
            if (!span.Tooltip.empty() && TimeGUI::IsItemHovered())
            {
                TimeGUI::SetTooltip(span.Tooltip.c_str());
            }

            curX += pieceW;
            firstOnLine = false;
        }
    }
}

void UIMarkdownViewer::RenderAlertBox(const TEString &alertType, const TEString &alertBody)
    {
        TEColor bannerColor(0.2f, 0.6f, 1.0f, 1.0f); // Default NOTE blue
        TEString title = "NOTE";

        if (alertType.Equals("TIP", ESearchCase::IgnoreCase))
        {
            bannerColor = TEColor(0.2f, 0.8f, 0.4f, 1.0f);
            title = "TIP";
        }
        else if (alertType.Equals("IMPORTANT", ESearchCase::IgnoreCase))
        {
            bannerColor = TEColor(0.6f, 0.3f, 0.9f, 1.0f);
            title = "IMPORTANT";
        }
        else if (alertType.Equals("WARNING", ESearchCase::IgnoreCase))
        {
            bannerColor = TEColor(0.95f, 0.7f, 0.1f, 1.0f);
            title = "WARNING";
        }
        else if (alertType.Equals("CAUTION", ESearchCase::IgnoreCase))
        {
            bannerColor = TEColor(0.9f, 0.2f, 0.2f, 1.0f);
            title = "CAUTION";
        }

        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 curPos = TimeGUI::GetCursorScreenPos();
        float availW = TimeGUI::GetContentRegionAvail().x;
        if (availW < 100.0f) availW = 100.0f;

        // Render box container
        TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(bannerColor.r * 0.15f, bannerColor.g * 0.15f, bannerColor.b * 0.15f, 0.4f));
        TimeGUI::BeginChild(TEString::Printf("##Alert_%s_%zu", alertType.c_str(), alertBody.length()), TEVector2(availW, 0.0f), true, TimeGUIWindowFlags_AlwaysAutoResize);
        
        TimeGUI::TextColored(bannerColor, "[!%s]", title.c_str());
        TimeGUI::TextWrapped("%s", alertBody.c_str());
        
        TimeGUI::EndChild();
        TimeGUI::PopStyleColor();

        // Accent left line
        dl.AddLine(curPos, TEVector2(curPos.x, curPos.y + TimeGUI::GetItemRectSize().y), 
                   TIMEGUI_COL32((uint8_t)(bannerColor.r * 255), (uint8_t)(bannerColor.g * 255), (uint8_t)(bannerColor.b * 255), 255), 4.0f);
    }

    void UIMarkdownViewer::RenderCodeBlock(const TEString &lang, const TEString &code)
    {
        float availW = TimeGUI::GetContentRegionAvail().x;
        TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(0.08f, 0.09f, 0.12f, 0.9f));
        TimeGUI::BeginChild(TEString::Printf("##CodeBlock_%zu", code.length()), TEVector2(availW, 0.0f), true, TimeGUIWindowFlags_AlwaysAutoResize | TimeGUIWindowFlags_HorizontalScrollbar);
        
        if (!lang.empty())
        {
            TimeGUI::TextDisabled("[%s]", lang.c_str());
            TimeGUI::Separator();
        }
        
        TimeGUI::TextUnformatted(code.c_str());
        
        TimeGUI::EndChild();
        TimeGUI::PopStyleColor();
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
                            if (n.ID == cleanId) { exists = true; break; }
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
        float availW = TimeGUI::GetContentRegionAvail().x;
        float canvasHeight = 120.0f;
        float canvasWidth = startX + (float)nodes.Num() * spacingX + 40.0f;
        if (canvasWidth < availW) canvasWidth = availW;

        TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(0.06f, 0.07f, 0.10f, 0.95f));
        TimeGUI::BeginChild("##FlowchartCanvas", TEVector2(availW, canvasHeight), true, TimeGUIWindowFlags_HorizontalScrollbar);
        
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();

        // Draw edges (bezier arrows)
        for (const auto &edge : edges)
        {
            FlowchartNode *srcNode = nullptr;
            FlowchartNode *dstNode = nullptr;
            for (auto &n : nodes)
            {
                if (n.ID == edge.FromID) srcNode = &n;
                if (n.ID == edge.ToID) dstNode = &n;
            }
            if (srcNode && dstNode)
            {
                TEVector2 p1 = canvasPos + srcNode->Position + TEVector2(srcNode->Size.x, srcNode->Size.y * 0.5f);
                TEVector2 p4 = canvasPos + dstNode->Position + TEVector2(0.0f, dstNode->Size.y * 0.5f);
                TEVector2 p2 = p1 + TEVector2(40.0f, 0.0f);
                TEVector2 p3 = p4 - TEVector2(40.0f, 0.0f);
                
                dl.AddBezierCubic(p1, p2, p3, p4, TIMEGUI_COL32(100, 180, 255, 230), 2.5f);
                // Arrowhead
                dl.AddTriangleFilled(p4, p4 + TEVector2(-8.0f, -5.0f), p4 + TEVector2(-8.0f, 5.0f), TIMEGUI_COL32(100, 180, 255, 255));
            }
        }

        // Draw nodes
        for (const auto &node : nodes)
        {
            TEVector2 nPos = canvasPos + node.Position;
            TEVector2 nMax = nPos + node.Size;

            if (node.IsDecision)
            {
                // Diamond
                TEVector2 top(nPos.x + node.Size.x * 0.5f, nPos.y);
                TEVector2 right(nMax.x, nPos.y + node.Size.y * 0.5f);
                TEVector2 bottom(nPos.x + node.Size.x * 0.5f, nMax.y);
                TEVector2 left(nPos.x, nPos.y + node.Size.y * 0.5f);

                dl.AddQuadFilled(top, right, bottom, left, TIMEGUI_COL32(50, 40, 80, 240));
                TEVector2 diamondPoints[4] = { top, right, bottom, left };
                dl.AddPolyline(diamondPoints, 4, TIMEGUI_COL32(160, 120, 240, 255), TimeGUIDrawFlags_Closed, 2.0f);
            }
            else
            {
                // Rounded Rectangle Box
                dl.AddRectFilled(nPos, nMax, TIMEGUI_COL32(25, 45, 75, 240), 6.0f);
                dl.AddRect(nPos, nMax, TIMEGUI_COL32(70, 140, 230, 255), 6.0f, 0, 1.8f);
            }

            // Node label
            TimeGUI::SetCursorScreenPos(nPos + TEVector2(10.0f, node.Size.y * 0.3f));
            TimeGUI::TextColored(TEColor(0.95f, 0.95f, 0.95f, 1.0f), "%s", node.Label.c_str());
        }

        TimeGUI::Dummy(TEVector2(canvasWidth, canvasHeight - 16.0f));
        TimeGUI::EndChild();
        TimeGUI::PopStyleColor();
    }

    void UIMarkdownViewer::RenderTable(const TEArray<TEString> &tableLines)
    {
        if (tableLines.IsEmpty()) return;

        TEArray<TEString> headers = tableLines[0].Split('|');
        TEArray<TEString> cleanHeaders;
        for (const auto &h : headers)
        {
            TEString clean = h.Trim();
            if (!clean.empty()) cleanHeaders.Add(clean);
        }

        if (cleanHeaders.IsEmpty()) return;

        if (TimeGUI::BeginTable(TEString::Printf("##MDTable_%zu", tableLines.Num()), (int)cleanHeaders.Num(), 
                               TimeGUITableFlags_Borders | TimeGUITableFlags_RowBg | TimeGUITableFlags_Resizable))
        {
            for (const auto &h : cleanHeaders)
            {
                TimeGUI::TableSetupColumn(h.c_str());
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
                    if (!clean.empty()) cleanCols.Add(clean);
                }

                TimeGUI::TableNextRow();
                for (int c = 0; c < (int)cleanHeaders.Num(); ++c)
                {
                    TimeGUI::TableNextColumn();
                    if (c < (int)cleanCols.Num())
                    {
                        TimeGUI::Text("%s", cleanCols[c].c_str());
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

    bool UIMarkdownViewer::RenderInteractive(TEString &markdownText)
    {
        return RenderInternal(markdownText, true);
    }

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
                    if (idx == -1) idx = line.Find("[X]");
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
                if (i > 0) markdownText += "\n";
                markdownText += lines[i];
            }
        }
        return modified;
    }
