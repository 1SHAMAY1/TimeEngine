#include "PreRequisites.h"
#include "Editor/Panels/UIAssetEditor.hpp"
#include "Editor/DualViewDSLParser.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Project/Project.hpp"
#include "TextureSerializer.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

UIAssetEditor::UIAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
}

TEString UIAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "ui_canvas \"" + name + "\" {\n"
           "    root: UIBorder {\n"
           "        size = [400.0, 300.0]\n"
           "        color = [0.15, 0.18, 0.25, 0.95]\n"
           "        button \"ActionBtn\" {\n"
           "            text = \"Click Me\"\n"
           "            size = [120.0, 35.0]\n"
           "        }\n"
           "    }\n"
           "}\n"
           "---EndTScript---\n\n"
           "---BeginMetadata---\n"
           "AssetType: UIAsset\n"
           "Node: 1|UIBorderNode|RootBorder|UI|80.0 120.0|200.0 120.0|0.2 0.5 0.9 1.0\n"
           "OutPin: 101|Children\n"
           "Node: 2|UIButtonNode|ActionBtn|UI|360.0 120.0|160.0 80.0|0.3 0.8 0.4 1.0\n"
           "InPin: 201|Parent\n"
           "Conn: 1|1|101|2|201\n"
           "---EndMetadata---\n";
}

void UIAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/UIAssetIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Background in Emerald / Mint Green
    dl.AddRectFilled(min, max, TIMEGUI_COL32(35, 175, 120, 230), 4.0f);
    TEVector2 cMin(min.x + pad, min.y + pad);
    TEVector2 cMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(18, 35, 26, 255), 2.0f);

    float cx = (cMin.x + cMax.x) * 0.5f;
    float cy = (cMin.y + cMax.y) * 0.5f;

    // Window / Panel Layout Icon
    dl.AddRectFilled(TEVector2(cx - 10.0f, cy - 8.0f), TEVector2(cx + 10.0f, cy + 8.0f), TIMEGUI_COL32(45, 220, 150, 255),
                     2.0f);
    dl.AddRectFilled(TEVector2(cx - 10.0f, cy - 8.0f), TEVector2(cx + 10.0f, cy - 3.0f), TIMEGUI_COL32(20, 140, 90, 255),
                     2.0f);
    dl.AddRectFilled(TEVector2(cx - 7.0f, cy), TEVector2(cx + 7.0f, cy + 5.0f), TIMEGUI_COL32(18, 35, 26, 255), 1.0f);
    */
}

static TEString NormalizeUIWidgetType(const TEString &keyword)
{
    if (keyword.Equals("UIBorder", ESearchCase::IgnoreCase) || keyword.Equals("border", ESearchCase::IgnoreCase))
        return "UIBorder";
    if (keyword.Equals("UIButton", ESearchCase::IgnoreCase) || keyword.Equals("button", ESearchCase::IgnoreCase))
        return "UIButton";
    if (keyword.Equals("UIText", ESearchCase::IgnoreCase) || keyword.Equals("text", ESearchCase::IgnoreCase) ||
        keyword.Equals("label", ESearchCase::IgnoreCase))
        return "UIText";
    if (keyword.Equals("UISlider", ESearchCase::IgnoreCase) || keyword.Equals("slider", ESearchCase::IgnoreCase))
        return "UISlider";
    if (keyword.Equals("UIScrollBox", ESearchCase::IgnoreCase) || keyword.Equals("scrollbox", ESearchCase::IgnoreCase))
        return "UIScrollBox";
    if (keyword.Equals("UISizeBox", ESearchCase::IgnoreCase) || keyword.Equals("sizebox", ESearchCase::IgnoreCase))
        return "UISizeBox";
    if (keyword.Equals("UIStackBox", ESearchCase::IgnoreCase) || keyword.Equals("stackbox", ESearchCase::IgnoreCase))
        return "UIStackBox";
    if (keyword.Equals("UIImage", ESearchCase::IgnoreCase) || keyword.Equals("image", ESearchCase::IgnoreCase))
        return "UIImage";
    return keyword;
}

void UIAssetEditor::CollectPreviewNodes(const DSLBlock &block, int parentIndex)
{
    int myIndex = parentIndex;
    if (!block.Keyword.Equals("__root__") && !block.Keyword.Equals("ui_canvas", ESearchCase::IgnoreCase))
    {
        UIWidgetNodeDef def;
        def.Type = NormalizeUIWidgetType(block.Keyword);
        def.ID = !block.Name.IsEmpty() ? block.Name : (!block.Label.IsEmpty() ? block.Label : def.Type);
        def.ParentIndex = parentIndex;

        if (def.Type == "UIButton")
        {
            def.Size = TEVector2(120.0f, 35.0f);
            def.Color = TEVector4(0.18f, 0.47f, 0.86f, 1.0f);
            def.Text = def.ID;
        }
        else if (def.Type == "UIBorder")
        {
            def.Size = TEVector2(400.0f, 300.0f);
            def.Color = TEVector4(0.15f, 0.18f, 0.25f, 0.95f);
        }
        else if (def.Type == "UIText")
        {
            def.Size = TEVector2(140.0f, 24.0f);
            def.Color = TEVector4(1.0f, 1.0f, 1.0f, 1.0f);
            def.Text = def.ID;
        }
        else if (def.Type == "UISlider")
        {
            def.Size = TEVector2(160.0f, 22.0f);
            def.Color = TEVector4(0.25f, 0.70f, 0.95f, 1.0f);
            def.Value = 0.5f;
        }

        if (auto *txt = block.Properties.Find("text"))
            def.Text = DualViewDSLParser::Unquote(*txt);

        if (auto *sz = block.Properties.Find("size"))
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*sz, vals) && vals.Num() >= 2)
                def.Size = TEVector2(vals[0], vals[1]);
        }

        const TEString *posProp = block.Properties.Find("position");
        if (!posProp)
            posProp = block.Properties.Find("pos");
        if (posProp)
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*posProp, vals) && vals.Num() >= 2)
                def.Position = TEVector2(vals[0], vals[1]);
        }

        if (auto *col = block.Properties.Find("color"))
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*col, vals) && vals.Num() >= 3)
            {
                float a = (vals.Num() >= 4) ? vals[3] : 1.0f;
                def.Color = TEVector4(vals[0], vals[1], vals[2], a);
            }
        }

        if (auto *v = block.Properties.Find("value"))
            def.Value = v->ToFloat();
        if (auto *mn = block.Properties.Find("min"))
            def.MinValue = mn->ToFloat();
        if (auto *mx = block.Properties.Find("max"))
            def.MaxValue = mx->ToFloat();

        if (auto *tex = block.Properties.Find("texture"))
            def.TexturePath = DualViewDSLParser::Unquote(*tex);

        const TEString *sliceProp = block.Properties.Find("nine_slice");
        if (!sliceProp)
            sliceProp = block.Properties.Find("margins");
        if (sliceProp)
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*sliceProp, vals))
            {
                if (vals.Num() >= 4)
                {
                    def.NineSliceMargins = UIMargin(vals[0], vals[1], vals[2], vals[3]);
                }
                else if (vals.Num() >= 1)
                {
                    def.NineSliceMargins = UIMargin(vals[0], vals[0], vals[0], vals[0]);
                }
            }
        }

        myIndex = static_cast<int>(m_PreviewNodes.Num());
        m_PreviewNodes.Add(def);
    }

    for (size_t i = 0; i < block.Children.Num(); ++i)
    {
        CollectPreviewNodes(block.Children[i], myIndex);
    }
}

void UIAssetEditor::OnDrawViewport(EditorTab &tab, const TEVector2 &size)
{
    TimeGUI::BeginChild("UIViewportBox", size, true);
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 0.5f, 1.0f), "[ UI Canvas Viewport ]");

    if (!m_PreviewError.IsEmpty())
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f), "Script Error: %s", m_PreviewError.c_str());
        TimeGUI::EndChild();
        return;
    }

    if (m_PreviewNodes.IsEmpty())
    {
        TimeGUI::TextDisabled("(No UI widgets parsed from TScript)");
        TimeGUI::EndChild();
        return;
    }

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    TEVector2 cpMin = TimeGUI::GetCursorScreenPos();
    TEVector2 cpMax(cpMin.x + avail.x, cpMin.y + avail.y);
    dl.PushClipRect(cpMin, cpMax, true);

    TEVector2 rootSize = m_PreviewNodes[0].Size;
    if (rootSize.x <= 1.0f)
        rootSize.x = 400.0f;
    if (rootSize.y <= 1.0f)
        rootSize.y = 300.0f;

    float pad = 12.0f;
    float scaleX = (avail.x - pad * 2.0f) / rootSize.x;
    float scaleY = (avail.y - pad * 2.0f) / rootSize.y;
    float scale = Min(scaleX, scaleY);
    if (scale <= 0.05f)
        scale = 0.05f;
    if (scale > 1.0f)
        scale = 1.0f;

    TEVector2 scaledRoot(rootSize.x * scale, rootSize.y * scale);
    TEVector2 rootOrigin(cpMin.x + (avail.x - scaledRoot.x) * 0.5f, cpMin.y + (avail.y - scaledRoot.y) * 0.5f);

    TEArray<TEVector2> computedMin(m_PreviewNodes.Num());
    TEArray<TEVector2> computedSize(m_PreviewNodes.Num());

    for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
    {
        const auto &node = m_PreviewNodes[i];
        TEVector2 wSize(Max(20.0f, node.Size.x * scale), Max(14.0f, node.Size.y * scale));
        TEVector2 wMin;
        if (node.ParentIndex < 0)
        {
            wMin = rootOrigin + node.Position * scale;
        }
        else
        {
            TEVector2 pMin = computedMin[static_cast<size_t>(node.ParentIndex)];
            TEVector2 pSize = computedSize[static_cast<size_t>(node.ParentIndex)];
            if (node.Position.x != 0.0f || node.Position.y != 0.0f)
                wMin = pMin + node.Position * scale;
            else
                wMin = TEVector2(pMin.x + (pSize.x - wSize.x) * 0.5f, pMin.y + (pSize.y - wSize.y) * 0.5f);
        }

        computedMin[i] = wMin;
        computedSize[i] = wSize;
        TEVector2 wMax(wMin.x + wSize.x, wMin.y + wSize.y);

        uint8_t r = static_cast<uint8_t>(Clamp(node.Color.x, 0.0f, 1.0f) * 255.0f);
        uint8_t g = static_cast<uint8_t>(Clamp(node.Color.y, 0.0f, 1.0f) * 255.0f);
        uint8_t b = static_cast<uint8_t>(Clamp(node.Color.z, 0.0f, 1.0f) * 255.0f);
        uint8_t a = static_cast<uint8_t>(Clamp(node.Color.w, 0.0f, 1.0f) * 255.0f);
        uint32_t fillCol = TIMEGUI_COL32(r, g, b, a);

        auto getTex = [&](const TEString &path) -> TERef<Texture> {
            if (path.IsEmpty() || !path.EndsWith(".tetexture"))
                return nullptr;
            if (auto *found = m_TextureCache.Find(path))
                return *found;
            if (!TEFileSystem::Exists(path))
                return nullptr;
            auto tex = CreateRef<Texture>();
            TextureSerializer ser(tex);
            if (ser.Deserialize(path))
            {
                m_TextureCache[path] = tex;
                return tex;
            }
            return nullptr;
        };

        TERef<Texture> nodeTex = getTex(node.TexturePath);
        const bool hasNineSlice =
            (node.NineSliceMargins.Left > 0.0f || node.NineSliceMargins.Top > 0.0f ||
             node.NineSliceMargins.Right > 0.0f || node.NineSliceMargins.Bottom > 0.0f);

        if (node.Type == "UIBorder")
        {
            if (nodeTex && nodeTex->GetRendererID() != 0)
            {
                if (hasNineSlice)
                {
                    TimeGUI::DrawImageNineSlice(
                        (void *)(uintptr_t)nodeTex->GetRendererID(), wMin, wMax,
                        TEVector4(node.NineSliceMargins.Left, node.NineSliceMargins.Top,
                                  node.NineSliceMargins.Right, node.NineSliceMargins.Bottom),
                        TEVector2(TECast<float>(nodeTex->GetWidth()), TECast<float>(nodeTex->GetHeight())),
                        node.Color);
                }
                else
                {
                    dl.AddImage((void *)(uintptr_t)nodeTex->GetRendererID(), wMin, wMax, TEVector2(0, 0),
                                TEVector2(1, 1), fillCol);
                }
            }
            else
            {
                dl.AddRectFilled(wMin, wMax, fillCol, 4.0f);
                dl.AddRect(wMin, wMax, TIMEGUI_COL32(60, 180, 120, 255), 4.0f);
            }
        }
        else if (node.Type == "UIButton")
        {
            if (nodeTex && nodeTex->GetRendererID() != 0 && hasNineSlice)
            {
                TimeGUI::DrawImageNineSlice(
                    (void *)(uintptr_t)nodeTex->GetRendererID(), wMin, wMax,
                    TEVector4(node.NineSliceMargins.Left, node.NineSliceMargins.Top,
                              node.NineSliceMargins.Right, node.NineSliceMargins.Bottom),
                    TEVector2(TECast<float>(nodeTex->GetWidth()), TECast<float>(nodeTex->GetHeight())),
                    node.Color);
            }
            else if (nodeTex && nodeTex->GetRendererID() != 0)
            {
                dl.AddImage((void *)(uintptr_t)nodeTex->GetRendererID(), wMin, wMax, TEVector2(0, 0), TEVector2(1, 1),
                            fillCol);
            }
            else
            {
                dl.AddRectFilled(wMin, wMax, fillCol, 3.0f);
            }
            TEString label = node.Text.IsEmpty() ? node.ID : node.Text;
            TEVector2 txtSz = TimeGUI::CalcTextSize(label);
            TEVector2 txtPos(wMin.x + (wSize.x - txtSz.x) * 0.5f, wMin.y + (wSize.y - txtSz.y) * 0.5f);
            dl.AddText(txtPos, 0xFFFFFFFF, label.c_str());
        }
        else if (node.Type == "UIImage")
        {
            if (nodeTex && nodeTex->GetRendererID() != 0)
            {
                if (hasNineSlice)
                {
                    TimeGUI::DrawImageNineSlice(
                        (void *)(uintptr_t)nodeTex->GetRendererID(), wMin, wMax,
                        TEVector4(node.NineSliceMargins.Left, node.NineSliceMargins.Top,
                                  node.NineSliceMargins.Right, node.NineSliceMargins.Bottom),
                        TEVector2(TECast<float>(nodeTex->GetWidth()), TECast<float>(nodeTex->GetHeight())),
                        node.Color);
                }
                else
                {
                    dl.AddImage((void *)(uintptr_t)nodeTex->GetRendererID(), wMin, wMax, TEVector2(0, 0),
                                TEVector2(1, 1), fillCol);
                }
            }
            else
            {
                dl.AddRectFilled(wMin, wMax, fillCol, 2.0f);
                dl.AddText(wMin + TEVector2(6.0f, 4.0f), 0xFFFFFFFF, "[UIImage: assign .tetexture]");
            }
        }
        else if (node.Type == "UIText")
        {
            TEString label = node.Text.IsEmpty() ? node.ID : node.Text;
            dl.AddText(wMin, fillCol, label.c_str());
        }
        else if (node.Type == "UISlider")
        {
            dl.AddRectFilled(wMin, wMax, TIMEGUI_COL32(35, 42, 55, 255), 3.0f);
            float t = (node.MaxValue > node.MinValue)
                          ? Clamp((node.Value - node.MinValue) / (node.MaxValue - node.MinValue), 0.0f, 1.0f)
                          : 0.5f;
            dl.AddRectFilled(wMin, TEVector2(wMin.x + wSize.x * t, wMax.y), fillCol, 3.0f);
        }
        else
        {
            dl.AddRect(wMin, wMax, TIMEGUI_COL32(120, 180, 220, 200), 2.0f);
        }

        if (m_SelectedNodeIndex == static_cast<int>(i))
        {
            dl.AddRect(wMin, wMax, TIMEGUI_COL32(255, 205, 50, 255), 3.0f, 0, 2.0f);
        }
    }

    dl.PopClipRect();
    TimeGUI::EndChild();
}

void UIAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Widget Properties");
    TimeGUI::Separator();

    if (!m_PreviewNodes.IsEmpty())
    {
        for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
        {
            bool selected = (m_SelectedNodeIndex == static_cast<int>(i));
            TEString label = m_PreviewNodes[i].ID + " (" + m_PreviewNodes[i].Type + ")";
            if (TimeGUI::Selectable(label.c_str(), selected))
            {
                m_SelectedNodeIndex = static_cast<int>(i);
            }
        }

        if (m_SelectedNodeIndex >= 0 && m_SelectedNodeIndex < static_cast<int>(m_PreviewNodes.Num()))
        {
            const auto &node = m_PreviewNodes[static_cast<size_t>(m_SelectedNodeIndex)];
            EditorUtils::DrawSectionHeader("Selected Widget");
            TimeGUI::Text("Type: %s", node.Type.c_str());
            TimeGUI::Text("Size: %.1f x %.1f", node.Size.x, node.Size.y);
            if (!node.Text.IsEmpty())
                TimeGUI::Text("Text: %s", node.Text.c_str());
            if (!node.TexturePath.IsEmpty())
                TimeGUI::Text("Texture (.tetexture): %s", node.TexturePath.GetFilename().c_str());
            TimeGUI::Text("9-Slice Margins: [%.0f, %.0f, %.0f, %.0f]", node.NineSliceMargins.Left,
                          node.NineSliceMargins.Top, node.NineSliceMargins.Right, node.NineSliceMargins.Bottom);
        }

        // Quick .tetexture + 9-slice helper
        EditorUtils::DrawSectionHeader("Insert Modular Widget Snippet");
        if (EditorUtils::PrimaryButton("+ 9-Slice UIBorder (.tetexture)", TEVector2(-1.0f, 24.0f)))
        {
            TEString snippet =
                "\n// Example 9-Slice UIBorder\n"
                "// border \"Panel\" {\n"
                "//     size = [320.0, 180.0]\n"
                "//     texture = \"Assets/UI/Panel.tetexture\"\n"
                "//     nine_slice = [12, 12, 12, 12]\n"
                "// }\n";
            m_CodeEditor.SetText(m_CodeEditor.GetText() + snippet);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    else
    {
        TimeGUI::TextDisabled("Select a widget node to inspect properties.");
    }
}

void UIAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "ui_canvas \"" + graph.GetName() + "\" {\n"
                    "    root: UIBorder {\n"
                    "        size = [400.0, 300.0]\n"
                    "    }\n"
                    "}\n";
    }
}

bool UIAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    m_PreviewNodes.Clear();
    m_PreviewError = "";

    DSLBlock root;
    if (!DualViewDSLParser::ParseDSL(inScript, root, outError))
    {
        m_PreviewError = outError;
        return false;
    }

    CollectPreviewNodes(root, -1);
    if (m_SelectedNodeIndex >= static_cast<int>(m_PreviewNodes.Num()))
        m_SelectedNodeIndex = -1;

    outGraph.Clear();
    for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
    {
        const auto &def = m_PreviewNodes[i];
        auto gNode = CreateRef<GraphNode>();
        gNode->ID = static_cast<uint64_t>(i + 1);
        gNode->Title = def.ID;
        gNode->NodeType = def.Type + "Node";
        gNode->Position = TEVector2(80.0f + static_cast<float>(i) * 260.0f, 120.0f);
        gNode->Size = TEVector2(180.0f, 90.0f);
        outGraph.GetNodes().Add(gNode);

        if (def.ParentIndex >= 0)
        {
            outGraph.GetConnections().Add(GraphConnection(static_cast<uint64_t>(i), static_cast<uint64_t>(def.ParentIndex + 1),
                                                          101, gNode->ID, 201));
        }
    }
    return true;
}

TE_REGISTER_ASSET_EDITOR(UIAssetEditor);
