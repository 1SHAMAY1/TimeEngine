#include "PreRequisites.h"
#include "Editor/Panels/UIAssetEditor.hpp"
#include "Editor/DualViewDSLParser.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Project/Project.hpp"
#include "TextureSerializer.hpp"
#include "TEViewModel.hpp"
#include "UIWidgetRegistry.hpp"
#include "Widgets/UICoreWidgets.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

UIAssetEditor::UIAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    m_WorkingAsset = CreateRef<UIAsset>("PreviewUIAsset");
    m_CodeEditor.OnTextChanged = [this](const TEString &)
    {
        m_ScriptIsDirty = true;
        if (!m_LastLoadedPath.IsEmpty())
            AssetEditorRegistry::MarkAssetDirty(m_LastLoadedPath, true);
    };
}

TEString UIAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "ui_canvas \"" + name + "\" {\n"
           "    root: UIBorder {\n"
           "        size = [400.0, 280.0]\n"
           "        color = [0.14, 0.17, 0.24, 0.96]\n"
           "        button \"ActionBtn\" {\n"
           "            text = \"Click Me\"\n"
           "            size = [140.0, 36.0]\n"
           "        }\n"
           "    }\n"
           "}\n"
           "---EndTScript---\n\n"
           "---BeginMetadata---\n"
           "AssetType: UIAsset\n"
           "---EndMetadata---\n";
}

void UIAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/UIAssetIcon", min, max);
}

static TEString NormalizeUIWidgetType(const TEString &keyword)
{
    if (keyword.Equals("label", ESearchCase::IgnoreCase))
        return "UIText";
    if (keyword.Equals("toggle", ESearchCase::IgnoreCase))
        return "UIToggleSwitch";
    if (keyword.Equals("canvas", ESearchCase::IgnoreCase))
        return "UICanvasPanel";
    if (keyword.Equals("grid", ESearchCase::IgnoreCase))
        return "UIGridPanel";
    if (keyword.Equals("subwidget", ESearchCase::IgnoreCase) || keyword.Equals("userwidget", ESearchCase::IgnoreCase))
        return "UISubWidget";

    const auto &all = UIWidgetRegistry::Get().GetAll();
    for (size_t i = 0; i < all.Num(); ++i)
    {
        const TEString &t = all[i].TypeName;
        if (t.Equals(keyword, ESearchCase::IgnoreCase))
            return t;
        if (t.StartsWith("UI") && t.Mid(2).Equals(keyword, ESearchCase::IgnoreCase))
            return t;
    }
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
            def.Size = TEVector2(140.0f, 36.0f);
            def.Color = TEVector4(0.18f, 0.48f, 0.88f, 1.0f);
            def.Text = def.ID;
        }
        else if (def.Type == "UIBorder")
        {
            def.Size = TEVector2(400.0f, 280.0f);
            def.Color = TEVector4(0.14f, 0.17f, 0.24f, 0.96f);
        }
        else if (def.Type == "UIText")
        {
            def.Size = TEVector2(140.0f, 24.0f);
            def.Color = TEVector4(0.95f, 0.96f, 0.98f, 1.0f);
            def.Text = def.ID;
        }
        else if (def.Type == "UISlider")
        {
            def.Size = TEVector2(160.0f, 24.0f);
            def.Color = TEVector4(0.24f, 0.72f, 0.96f, 1.0f);
            def.Value = 0.5f;
        }
        else if (def.Type == "UIProgressBar")
        {
            def.Size = TEVector2(200.0f, 18.0f);
            def.Color = TEVector4(0.20f, 0.78f, 0.52f, 1.0f);
            def.Value = 0.65f;
        }

        if (auto *txt = block.Properties.Find("text"))
            def.Text = DualViewDSLParser::Unquote(*txt);
        if (auto *sz = block.Properties.Find("size"))
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*sz, vals) && vals.Num() >= 2)
                def.Size = TEVector2(vals[0], vals[1]);
        }
        def.CanvasSlot.Offsets.Right = def.Size.x;
        def.CanvasSlot.Offsets.Bottom = def.Size.y;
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
        if (auto *sw = block.Properties.Find("subwidget"))
            def.SubWidgetAssetPath = DualViewDSLParser::Unquote(*sw);

        const TEString *sliceProp = block.Properties.Find("nine_slice");
        if (!sliceProp)
            sliceProp = block.Properties.Find("margins");
        if (sliceProp)
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*sliceProp, vals))
            {
                if (vals.Num() >= 4)
                    def.NineSliceMargins = UIMargin(vals[0], vals[1], vals[2], vals[3]);
                else if (vals.Num() >= 1)
                    def.NineSliceMargins = UIMargin(vals[0], vals[0], vals[0], vals[0]);
            }
        }
        if (auto *padProp = block.Properties.Find("padding"))
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*padProp, vals))
            {
                if (vals.Num() >= 4)
                    def.Padding = UIMargin(vals[0], vals[1], vals[2], vals[3]);
                else if (vals.Num() >= 2)
                    def.Padding = UIMargin(vals[0], vals[1], vals[0], vals[1]);
                else if (vals.Num() >= 1)
                    def.Padding = UIMargin(vals[0]);
            }
        }
        if (auto *ancProp = block.Properties.Find("anchors"))
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*ancProp, vals) && vals.Num() >= 4)
            {
                def.CanvasSlot.Anchors.Minimum = TEVector2(vals[0], vals[1]);
                def.CanvasSlot.Anchors.Maximum = TEVector2(vals[2], vals[3]);
            }
        }
        if (auto *offProp = block.Properties.Find("offsets"))
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*offProp, vals) && vals.Num() >= 4)
                def.CanvasSlot.Offsets = UIMargin(vals[0], vals[1], vals[2], vals[3]);
        }
        if (auto *aliProp = block.Properties.Find("alignment"))
        {
            TEArray<float> vals;
            if (DualViewDSLParser::ParseFloatArray(*aliProp, vals) && vals.Num() >= 2)
                def.CanvasSlot.Alignment = TEVector2(vals[0], vals[1]);
        }
        if (auto *zProp = block.Properties.Find("zorder"))
            def.CanvasSlot.ZOrder = zProp->ToInt();
        if (auto *asProp = block.Properties.Find("autosize"))
            def.CanvasSlot.bAutoSize = asProp->Equals("true", ESearchCase::IgnoreCase) || *asProp == "1";

        myIndex = static_cast<int>(m_PreviewNodes.Num());
        m_PreviewNodes.Add(def);
    }

    for (size_t i = 0; i < block.Children.Num(); ++i)
        CollectPreviewNodes(block.Children[i], myIndex);
}

void UIAssetEditor::RebuildPreviewTree()
{
    if (!m_WorkingAsset)
        m_WorkingAsset = CreateRef<UIAsset>("PreviewUIAsset");

    m_WorkingAsset->ClearNodes();
    for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
    {
        UIWidgetNodeDef def = m_PreviewNodes[i];
        if (!def.TexturePath.IsEmpty() && def.TexturePath.EndsWith(".tetexture"))
        {
            TERef<Texture> tex = nullptr;
            if (auto *found = m_TextureCache.Find(def.TexturePath))
                tex = *found;
            else if (TEFileSystem::Exists(def.TexturePath))
            {
                auto loaded = CreateRef<Texture>();
                TextureSerializer ser(loaded);
                if (ser.Deserialize(def.TexturePath))
                {
                    m_TextureCache[def.TexturePath] = loaded;
                    tex = loaded;
                }
            }
            if (tex)
                def.TextureID = static_cast<uint32_t>(tex->GetRendererID());
        }
        m_WorkingAsset->AddNode(def);
    }
    m_PreviewRoot = m_WorkingAsset->InstantiateWidgetTree();
}

void UIAssetEditor::SyncNodesToScript(EditorTab &tab)
{
    TEString out = "ui_canvas \"" + tab.Title + "\" {\n";
    TEFunction<void(int, int)> writeRec = [&](int idx, int depth)
    {
        const auto &n = m_PreviewNodes[static_cast<size_t>(idx)];
        TEString indent;
        for (int d = 0; d < depth; ++d)
            indent += "    ";
        out += indent + n.Type + " \"" + n.ID + "\" {\n";
        out += indent + "    size = [" + TEString::FromFloat(n.Size.x) + ", " + TEString::FromFloat(n.Size.y) + "]\n";
        if (n.Position.x != 0.0f || n.Position.y != 0.0f)
            out += indent + "    position = [" + TEString::FromFloat(n.Position.x) + ", " + TEString::FromFloat(n.Position.y) + "]\n";
        out += indent + "    color = [" + TEString::FromFloat(n.Color.x) + ", " + TEString::FromFloat(n.Color.y) + ", " +
               TEString::FromFloat(n.Color.z) + ", " + TEString::FromFloat(n.Color.w) + "]\n";
        if (!n.Text.IsEmpty())
            out += indent + "    text = \"" + n.Text + "\"\n";
        if (!n.TexturePath.IsEmpty())
            out += indent + "    texture = \"" + n.TexturePath + "\"\n";
        if (!n.SubWidgetAssetPath.IsEmpty())
            out += indent + "    subwidget = \"" + n.SubWidgetAssetPath + "\"\n";
        if (n.NineSliceMargins.Left != 0.0f || n.NineSliceMargins.Top != 0.0f ||
            n.NineSliceMargins.Right != 0.0f || n.NineSliceMargins.Bottom != 0.0f)
        {
            out += indent + "    nine_slice = [" + TEString::FromFloat(n.NineSliceMargins.Left) + ", " +
                   TEString::FromFloat(n.NineSliceMargins.Top) + ", " +
                   TEString::FromFloat(n.NineSliceMargins.Right) + ", " +
                   TEString::FromFloat(n.NineSliceMargins.Bottom) + "]\n";
        }
        if (n.Padding.Left != 8.0f || n.Padding.Top != 8.0f ||
            n.Padding.Right != 8.0f || n.Padding.Bottom != 8.0f)
        {
            out += indent + "    padding = [" + TEString::FromFloat(n.Padding.Left) + ", " +
                   TEString::FromFloat(n.Padding.Top) + ", " +
                   TEString::FromFloat(n.Padding.Right) + ", " +
                   TEString::FromFloat(n.Padding.Bottom) + "]\n";
        }
        if (n.ParentIndex >= 0)
        {
            const auto &sl = n.CanvasSlot;
            bool hasCustomAnchors = (sl.Anchors.Minimum.x != 0.0f || sl.Anchors.Minimum.y != 0.0f ||
                                     sl.Anchors.Maximum.x != 0.0f || sl.Anchors.Maximum.y != 0.0f);
            if (hasCustomAnchors)
            {
                out += indent + "    anchors = [" + TEString::FromFloat(sl.Anchors.Minimum.x) + ", " +
                       TEString::FromFloat(sl.Anchors.Minimum.y) + ", " +
                       TEString::FromFloat(sl.Anchors.Maximum.x) + ", " +
                       TEString::FromFloat(sl.Anchors.Maximum.y) + "]\n";
            }
            bool hasCustomOffsets = (sl.Offsets.Left != 0.0f || sl.Offsets.Top != 0.0f ||
                                     sl.Offsets.Right != n.Size.x || sl.Offsets.Bottom != n.Size.y);
            if (hasCustomOffsets)
            {
                out += indent + "    offsets = [" + TEString::FromFloat(sl.Offsets.Left) + ", " +
                       TEString::FromFloat(sl.Offsets.Top) + ", " +
                       TEString::FromFloat(sl.Offsets.Right) + ", " +
                       TEString::FromFloat(sl.Offsets.Bottom) + "]\n";
            }
            if (sl.Alignment.x != 0.0f || sl.Alignment.y != 0.0f)
            {
                out += indent + "    alignment = [" + TEString::FromFloat(sl.Alignment.x) + ", " +
                       TEString::FromFloat(sl.Alignment.y) + "]\n";
            }
            if (sl.ZOrder != 0)
                out += indent + "    zorder = " + TEString::FromInt(sl.ZOrder) + "\n";
            if (sl.bAutoSize)
                out += indent + "    autosize = true\n";
        }
        for (size_t c = 0; c < m_PreviewNodes.Num(); ++c)
        {
            if (m_PreviewNodes[c].ParentIndex == idx)
                writeRec(static_cast<int>(c), depth + 1);
        }
        out += indent + "}\n";
    };

    for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
    {
        if (m_PreviewNodes[i].ParentIndex < 0)
            writeRec(static_cast<int>(i), 1);
    }
    out += "}\n";
    m_CodeEditor.SetText(out);
    RebuildPreviewTree();
    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

void UIAssetEditor::DrawEditor(EditorTab &tab)
{
    if (!m_WorkingAsset)
        m_WorkingAsset = CreateRef<UIAsset>(tab.Title);

    if (m_LastLoadedPath != tab.AssetPath)
    {
        TEString loadedScript;
        if (OnLoadTab(tab, loadedScript, m_WorkingGraph))
        {
            m_CodeEditor.SetText(loadedScript);
            m_LastLoadedPath = tab.AssetPath;
            TEString err;
            OnScriptToGraph(loadedScript, m_WorkingGraph, err);
        }
    }

    // ── Top Toolbar ──────────────────────────────────────────────────────────
    auto drawToolbarIcon = [](const char *iconName, const TEVector2 &bMin, const TEVector2 &bMax, float xOffset)
    {
        TEVector2 c(bMin.x + xOffset, (bMin.y + bMax.y) * 0.5f);
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        UIIconAtlas::Get().DrawIcon(dl, iconName, TEVector2(c.x - 7.0f, c.y - 7.0f),
                                    TEVector2(c.x + 7.0f, c.y + 7.0f), TIMEGUI_COL32(255, 255, 255, 235));
    };

    TimeGUI::TextColored(TEColor(0.32f, 0.85f, 1.0f, 1.0f), "%s", tab.Title.c_str());
    TimeGUI::SameLine(Max(180.0f, TimeGUI::GetWindowWidth() - 520.0f));

    if (m_DebugOverlay)
        TimeGUI::PushButtonTint(TEVector4(0.18f, 0.56f, 0.90f, 1.0f));
    if (TimeGUI::Button(m_DebugOverlay ? "Debug: ON" : "Debug: OFF", TEVector2(102.0f, 26.0f)))
        m_DebugOverlay = !m_DebugOverlay;
    if (m_DebugOverlay)
        TimeGUI::PopButtonTint();

    TimeGUI::SameLine();
    if (m_FullViewPreview)
        TimeGUI::PushButtonTint(TEVector4(0.18f, 0.56f, 0.90f, 1.0f));
    if (TimeGUI::Button(m_FullViewPreview ? "   Exit Full View" : "   Full Preview", TEVector2(126.0f, 26.0f)))
        m_FullViewPreview = !m_FullViewPreview;
    drawToolbarIcon("UI/StandaloneIcon", TimeGUI::GetItemRectMin(), TimeGUI::GetItemRectMax(), 14.0f);
    if (m_FullViewPreview)
        TimeGUI::PopButtonTint();

    TimeGUI::SameLine();
    if (TimeGUI::Button("   Compile / Check", TEVector2(142.0f, 26.0f)))
    {
        TEString err;
        OnScriptToGraph(m_CodeEditor.GetText(), m_WorkingGraph, err);
        m_CompileError = err;
    }
    drawToolbarIcon("UI/CompileIcon", TimeGUI::GetItemRectMin(), TimeGUI::GetItemRectMax(), 14.0f);

    TimeGUI::SameLine();
    TimeGUI::PushButtonTint(TEVector4(0.18f, 0.62f, 0.42f, 1.0f));
    if (TimeGUI::Button("   Save", TEVector2(90.0f, 26.0f)))
    {
        SaveTab(tab);
    }
    drawToolbarIcon("UI/SaveIcon", TimeGUI::GetItemRectMin(), TimeGUI::GetItemRectMax(), 16.0f);
    TimeGUI::PopButtonTint();
    TimeGUI::Separator();

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    if (m_FullViewPreview)
    {
        OnDrawViewport(tab, avail);
        return;
    }

    // ── Exact UE5-Style 3-Column Layout: Left | Middle | Right ───────────────
    float leftW = Max(290.0f, avail.x * 0.28f);
    float midW = Max(250.0f, avail.x * 0.34f);
    float rightW = Max(240.0f, avail.x - leftW - midW - 12.0f);

    // LEFT: Palette (+ Add Widget) + Hierarchy Tree + Details / ECS Tabs
    if (TimeGUI::BeginChild("##UILeftPane", TEVector2(leftW, avail.y), true))
    {
        TimeGUI::PushButtonTint(TEVector4(0.18f, 0.62f, 0.42f, 1.0f));
        bool addClicked = TimeGUI::Button("   Add Widget", TEVector2(-1.0f, 26.0f));
        TimeGUI::PopButtonTint();
        {
            TEVector2 bMin = TimeGUI::GetItemRectMin();
            TEVector2 bMax = TimeGUI::GetItemRectMax();
            TEVector2 c((bMin.x + bMax.x) * 0.5f - 42.0f, (bMin.y + bMax.y) * 0.5f);
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(c.x - 7.0f, c.y - 7.0f),
                                        TEVector2(c.x + 7.0f, c.y + 7.0f), TIMEGUI_COL32(255, 255, 255, 245));
        }
        if (addClicked)
            TimeGUI::OpenPopup("UIWidgetPalettePopup");

        if (TimeGUI::BeginPopup("UIWidgetPalettePopup"))
        {
            TimeGUI::InputTextWithHint("##PaletteSearch", "Search widgets...", m_PaletteFilter);
            TimeGUI::Separator();
            TEArray<TEString> cats = UIWidgetRegistry::Get().GetCategories();
            const auto &allWidgets = UIWidgetRegistry::Get().GetAll();
            for (size_t c = 0; c < cats.Num(); ++c)
            {
                if (TimeGUI::BeginMenu(cats[c].c_str()))
                {
                    for (size_t w = 0; w < allWidgets.Num(); ++w)
                    {
                        const auto &info = allWidgets[w];
                        if (info.Category != cats[c])
                            continue;
                        if (!m_PaletteFilter.IsEmpty() &&
                            !info.DisplayName.Contains(m_PaletteFilter, ESearchCase::IgnoreCase) &&
                            !info.TypeName.Contains(m_PaletteFilter, ESearchCase::IgnoreCase))
                            continue;
                        if (TimeGUI::MenuItem(info.DisplayName.c_str()))
                        {
                            UIWidgetNodeDef nd;
                            nd.Type = info.TypeName;
                            nd.ID = info.TypeName + "_" + TEString::FromInt(static_cast<int>(m_PreviewNodes.Num()));
                            nd.ParentIndex = (m_SelectedNodeIndex >= 0) ? m_SelectedNodeIndex : (m_PreviewNodes.IsEmpty() ? -1 : 0);
                            nd.Text = info.DisplayName;
                            nd.Size = (nd.Type == "UIBorder" || nd.Type == "UICanvasPanel") ? TEVector2(300.0f, 200.0f) : TEVector2(140.0f, 34.0f);
                            nd.CanvasSlot.Offsets.Right = nd.Size.x;
                            nd.CanvasSlot.Offsets.Bottom = nd.Size.y;
                            nd.Color = (nd.Type == "UIBorder") ? TEVector4(0.14f, 0.17f, 0.24f, 0.96f) : TEVector4(0.20f, 0.52f, 0.90f, 1.0f);
                            m_SelectedNodeIndex = static_cast<int>(m_PreviewNodes.Num());
                            m_PreviewNodes.Add(nd);
                            SyncNodesToScript(tab);
                        }
                    }
                    TimeGUI::EndMenu();
                }
            }
            if (TimeGUI::BeginMenu("User Created (.teui)"))
            {
                TEArray<TEPair<AssetHandle, TEString>> uiAssets = AssetRegistry::GetAssetsByExtensions({".teui"});
                int addedCount = 0;
                for (size_t u = 0; u < uiAssets.Num(); ++u)
                {
                    const TEString &path = uiAssets[u].Value;
                    if (path == tab.AssetPath)
                        continue; // Prevent self-recursion
                    TEString assetName = path.GetStem();
                    if (!m_PaletteFilter.IsEmpty() && !assetName.Contains(m_PaletteFilter, ESearchCase::IgnoreCase))
                        continue;
                    addedCount++;
                    if (TimeGUI::MenuItem(assetName.c_str()))
                    {
                        UIWidgetNodeDef nd;
                        nd.Type = "UISubWidget";
                        nd.ID = assetName + "_" + TEString::FromInt(static_cast<int>(m_PreviewNodes.Num()));
                        nd.ParentIndex = (m_SelectedNodeIndex >= 0) ? m_SelectedNodeIndex : (m_PreviewNodes.IsEmpty() ? -1 : 0);
                        nd.SubWidgetAssetPath = path;
                        nd.Size = TEVector2(220.0f, 80.0f);
                        nd.CanvasSlot.Offsets.Right = nd.Size.x;
                        nd.CanvasSlot.Offsets.Bottom = nd.Size.y;

                        // Seed instance overrides with the child UserWidget's CDO variables
                        UIAsset subCDO;
                        if (subCDO.LoadFromFile(path))
                        {
                            nd.InstanceOverrides = subCDO.GetVariables();
                        }

                        m_SelectedNodeIndex = static_cast<int>(m_PreviewNodes.Num());
                        m_PreviewNodes.Add(nd);
                        SyncNodesToScript(tab);
                    }
                }
                if (addedCount == 0)
                    TimeGUI::TextDisabled("(No other .teui assets registered)");
                TimeGUI::EndMenu();
            }
            TimeGUI::EndPopup();
        }

        TimeGUI::Spacing();
        TimeGUI::TextColored(TEColor(0.65f, 0.85f, 1.0f, 1.0f), "Hierarchy");
        TimeGUI::Separator();
        if (TimeGUI::BeginChild("##UIHierarchyBox", TEVector2(0.0f, 165.0f), true))
        {
            for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
            {
                if (m_PreviewNodes[i].ParentIndex < 0)
                    DrawHierarchyNodeRecursive(static_cast<int>(i), tab);
            }
        }
        TimeGUI::EndChild();

        TimeGUI::Spacing();
        TimeGUI::TextColored(TEColor(0.65f, 0.85f, 1.0f, 1.0f), "Widget Details");
        TimeGUI::Separator();
        DrawSelectedWidgetDetails(tab);
    }
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    // MIDDLE: Current Code Editor + Output / Logs
    if (TimeGUI::BeginChild("##UIMiddlePane", TEVector2(midW, avail.y), true))
    {
        TimeGUI::TextColored(TEColor(0.75f, 0.82f, 0.95f, 1.0f), "TScript / Code");
        float codeH = Max(160.0f, avail.y - 125.0f);
        m_CodeEditor.SetSize(TEVector2(0.0f, codeH));
        m_CodeEditor.Draw();
        TimeGUI::Separator();
        if (TimeGUI::CollapsingHeader("Output / Logs", TimeGUITreeNodeFlags_DefaultOpen))
        {
            if (!m_PreviewError.IsEmpty())
                TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f), "%s", m_PreviewError.c_str());
            else
                TimeGUI::TextColored(TEColor(0.35f, 0.90f, 0.55f, 1.0f), "Ready (%d widgets)", static_cast<int>(m_PreviewNodes.Num()));
        }
    }
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    // RIGHT: Real Live Preview Viewport + UI Asset Variables Container
    if (TimeGUI::BeginChild("##UIRightPane", TEVector2(rightW, avail.y), true))
    {
        float previewH = Max(200.0f, avail.y * 0.58f);
        OnDrawViewport(tab, TEVector2(0.0f, previewH));
        TimeGUI::Spacing();
        DrawVariablesContainer(tab);
    }
    TimeGUI::EndChild();
}

void UIAssetEditor::DrawHierarchyNodeRecursive(int index, EditorTab &tab)
{
    const auto &node = m_PreviewNodes[static_cast<size_t>(index)];
    bool hasChildren = false;
    for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
    {
        if (m_PreviewNodes[i].ParentIndex == index)
        {
            hasChildren = true;
            break;
        }
    }

    int flags = TimeGUITreeNodeFlags_OpenOnArrow | TimeGUITreeNodeFlags_DefaultOpen | TimeGUITreeNodeFlags_SpanAvailWidth;
    if (!hasChildren)
        flags |= TimeGUITreeNodeFlags_Leaf;
    if (m_SelectedNodeIndex == index)
        flags |= TimeGUITreeNodeFlags_Selected;

    TEString label = node.ID + " (" + node.Type + ")##UINode_" + TEString::FromInt(index);
    bool open = TimeGUI::TreeNodeEx(label.c_str(), flags);
    if (TimeGUI::IsItemClicked())
        m_SelectedNodeIndex = index;

    if (index > 0)
    {
        TEVector2 rMin = TimeGUI::GetItemRectMin();
        TEVector2 rMax = TimeGUI::GetItemRectMax();
        float sz = Max(16.0f, (rMax.y - rMin.y) - 2.0f);
        float bx = rMax.x - sz - 2.0f;
        float by = rMin.y + (rMax.y - rMin.y - sz) * 0.5f;
        TEVector2 mouse = TimeGUI::GetMousePos();
        bool hov = (mouse.x >= bx && mouse.x <= bx + sz && mouse.y >= by && mouse.y <= by + sz);
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(bx + 2.0f, by + 2.0f),
                                    TEVector2(bx + sz - 2.0f, by + sz - 2.0f),
                                    hov ? TIMEGUI_COL32(255, 80, 80, 255) : TIMEGUI_COL32(200, 120, 120, 200));
        if (hov && TimeGUI::IsMouseClicked(0))
        {
            int removeIdx = index;
            // Remove subtree or re-parent children safely
            for (int c = static_cast<int>(m_PreviewNodes.Num()) - 1; c >= 0; --c)
            {
                if (m_PreviewNodes[static_cast<size_t>(c)].ParentIndex == removeIdx)
                    m_PreviewNodes[static_cast<size_t>(c)].ParentIndex = node.ParentIndex;
                else if (m_PreviewNodes[static_cast<size_t>(c)].ParentIndex > removeIdx)
                    m_PreviewNodes[static_cast<size_t>(c)].ParentIndex--;
            }
            m_PreviewNodes.RemoveAt(static_cast<size_t>(removeIdx));
            if (m_SelectedNodeIndex >= static_cast<int>(m_PreviewNodes.Num()))
                m_SelectedNodeIndex = m_PreviewNodes.IsEmpty() ? -1 : 0;
            SyncNodesToScript(tab);
            if (open)
                TimeGUI::TreePop();
            return;
        }
    }

    if (open)
    {
        for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
        {
            if (m_PreviewNodes[i].ParentIndex == index)
                DrawHierarchyNodeRecursive(static_cast<int>(i), tab);
        }
        TimeGUI::TreePop();
    }
}

void UIAssetEditor::DrawSelectedWidgetDetails(EditorTab &tab)
{
    if (m_SelectedNodeIndex < 0 || m_SelectedNodeIndex >= static_cast<int>(m_PreviewNodes.Num()))
    {
        TimeGUI::TextDisabled("Select a widget in the hierarchy.");
        return;
    }

    UIWidgetNodeDef &node = m_PreviewNodes[static_cast<size_t>(m_SelectedNodeIndex)];
    bool changed = false;
    bool isRoot = (node.ParentIndex < 0);
    bool isContainer = (node.Type == "UIBorder" || node.Type == "UICanvasPanel" || node.Type == "UIScrollBox" ||
                        node.Type == "UIStackBox" || node.Type == "UISizeBox" || node.Type == "UIGridPanel" ||
                        node.Type == "UISpacer");

    TimeGUI::TextColored(TEColor(1.0f, 0.82f, 0.35f, 1.0f), "%s (%s)", node.ID.c_str(), node.Type.c_str());
    TimeGUI::TextDisabled(isRoot ? "CDO / Root Defaults (saved to .teui)" : "CDO / Child Defaults (saved to .teui)");
    if (!node.SubWidgetAssetPath.IsEmpty())
    {
        TimeGUI::TextColored(TEColor(0.45f, 0.85f, 1.0f, 1.0f), "UserWidget CDO: %s", node.SubWidgetAssetPath.c_str());
        if (node.InstanceOverrides.Num() > 0)
        {
            TimeGUI::TextDisabled("Instance Overrides (does not modify CDO):");
            for (size_t ov = 0; ov < node.InstanceOverrides.Num(); ++ov)
            {
                TimeGUI::PushID(static_cast<int>(ov) + 10000);
                bool ovDirty = false;
                if (EditorUtils::DrawPropertyValueEditor(node.InstanceOverrides[ov].Name, node.InstanceOverrides[ov].Value, &ovDirty) || ovDirty)
                    changed = true;
                TimeGUI::PopID();
            }
        }
    }
    TimeGUI::Separator();

    changed |= TimeGUI::InputText("ID", node.ID);
    if (!isContainer)
        changed |= TimeGUI::InputText("Text", node.Text);

    if (TimeGUI::DrawVec2Control("Size", node.Size, 100.0f))
    {
        node.Size.x = Max(1.0f, node.Size.x);
        node.Size.y = Max(1.0f, node.Size.y);
        if (!isRoot && node.CanvasSlot.Anchors.Minimum.x == node.CanvasSlot.Anchors.Maximum.x)
            node.CanvasSlot.Offsets.Right = node.Size.x;
        if (!isRoot && node.CanvasSlot.Anchors.Minimum.y == node.CanvasSlot.Anchors.Maximum.y)
            node.CanvasSlot.Offsets.Bottom = node.Size.y;
        changed = true;
    }

    if (!isRoot)
    {
        if (TimeGUI::DrawVec2Control("Position", node.Position, 0.0f))
        {
            node.CanvasSlot.Offsets.Left = node.Position.x;
            node.CanvasSlot.Offsets.Top = node.Position.y;
            changed = true;
        }
    }

    TEColor col(node.Color.x, node.Color.y, node.Color.z, node.Color.w);
    if (TimeGUI::DrawColorControl("Color", col))
    {
        node.Color = col.ToVector4();
        changed = true;
    }

    TimeGUI::TextDisabled("Texture (.tetexture)");
    changed |= TimeGUI::InputText("##WidgetTexPath", node.TexturePath);

    // Compact 2-row 9-slice margins (no horizontal clipping)
    TimeGUI::TextDisabled("9-Slice Margins [L/T, R/B]");
    TEVector2 nsLT(node.NineSliceMargins.Left, node.NineSliceMargins.Top);
    TEVector2 nsRB(node.NineSliceMargins.Right, node.NineSliceMargins.Bottom);
    if (TimeGUI::DrawVec2Control("L / T##NS", nsLT, 0.0f) | TimeGUI::DrawVec2Control("R / B##NS", nsRB, 0.0f))
    {
        node.NineSliceMargins = UIMargin(Max(0.0f, nsLT.x), Max(0.0f, nsLT.y),
                                         Max(0.0f, nsRB.x), Max(0.0f, nsRB.y));
        changed = true;
    }

    if (isContainer)
    {
        TimeGUI::TextDisabled("Padding [L/T, R/B]");
        TEVector2 pLT(node.Padding.Left, node.Padding.Top);
        TEVector2 pRB(node.Padding.Right, node.Padding.Bottom);
        if (TimeGUI::DrawVec2Control("L / T##Pad", pLT, 8.0f) | TimeGUI::DrawVec2Control("R / B##Pad", pRB, 8.0f))
        {
            node.Padding = UIMargin(Max(0.0f, pLT.x), Max(0.0f, pLT.y),
                                    Max(0.0f, pRB.x), Max(0.0f, pRB.y));
            changed = true;
        }
    }

    // Canvas Slot ONLY applies to child widgets (root has no parent container)
    if (!isRoot && TimeGUI::CollapsingHeader("Canvas Slot", TimeGUITreeNodeFlags_DefaultOpen))
    {
        UICanvasSlot &slot = node.CanvasSlot;

        auto anchorBtn = [&](const char *label, const UIAnchor &target, float w, bool sameLine)
        {
            bool active = (Abs(slot.Anchors.Minimum.x - target.Minimum.x) < 0.001f &&
                           Abs(slot.Anchors.Minimum.y - target.Minimum.y) < 0.001f &&
                           Abs(slot.Anchors.Maximum.x - target.Maximum.x) < 0.001f &&
                           Abs(slot.Anchors.Maximum.y - target.Maximum.y) < 0.001f);
            if (active)
                TimeGUI::PushButtonTint(TEVector4(0.18f, 0.56f, 0.90f, 1.0f));
            if (TimeGUI::Button(label, TEVector2(w, 24.0f)))
            {
                slot.Anchors = target;
                changed = true;
            }
            if (active)
                TimeGUI::PopButtonTint();
            if (sameLine)
                TimeGUI::SameLine();
        };

        anchorBtn("TL", UIAnchor::TopLeft(), 36.0f, true);
        anchorBtn("TC", UIAnchor::TopCenter(), 36.0f, true);
        anchorBtn("TR", UIAnchor::TopRight(), 36.0f, true);
        anchorBtn("Ctr", UIAnchor::Center(), 42.0f, false);
        anchorBtn("Full", UIAnchor::StretchFull(), 48.0f, true);
        anchorBtn("H-Str", UIAnchor::StretchHoriz(), 56.0f, true);
        anchorBtn("V-Str", UIAnchor::StretchVert(), 56.0f, false);

        changed |= TimeGUI::DrawVec2Control("Min", slot.Anchors.Minimum, 0.0f);
        changed |= TimeGUI::DrawVec2Control("Max", slot.Anchors.Maximum, 0.0f);

        TimeGUI::TextDisabled("Offsets [Pos/L,T | Size/R,B]");
        TEVector2 oLT(slot.Offsets.Left, slot.Offsets.Top);
        TEVector2 oRB(slot.Offsets.Right, slot.Offsets.Bottom);
        if (TimeGUI::DrawVec2Control("L / T##Off", oLT, 0.0f) | TimeGUI::DrawVec2Control("R / B##Off", oRB, 0.0f))
        {
            slot.Offsets = UIMargin(oLT.x, oLT.y, oRB.x, oRB.y);
            node.Position = TEVector2(oLT.x, oLT.y);
            if (slot.Anchors.Minimum.x == slot.Anchors.Maximum.x)
                node.Size.x = Max(1.0f, oRB.x);
            if (slot.Anchors.Minimum.y == slot.Anchors.Maximum.y)
                node.Size.y = Max(1.0f, oRB.y);
            changed = true;
        }
        changed |= TimeGUI::DrawVec2Control("Alignment", slot.Alignment, 0.0f);
        changed |= TimeGUI::DragInt("Z-Order", &slot.ZOrder, 1.0f, -100, 100);
        changed |= TimeGUI::Checkbox("Auto Size", &slot.bAutoSize);
    }

    TimeGUI::Spacing();
    TimeGUI::TextColored(TEColor(0.60f, 0.88f, 0.72f, 1.0f), "MVVM Bindings");
    for (size_t b = 0; b < node.Bindings.Num(); ++b)
    {
        TimeGUI::Text("• %s ← %s", node.Bindings[b].TargetProperty.c_str(), node.Bindings[b].SourceField.c_str());
    }
    TimeGUI::InputTextWithHint("##BindProp", "Target Prop (Text/Value/Visible)", m_NewBindProp);
    TimeGUI::InputTextWithHint("##BindSrc", "ViewModel Field / Variable", m_NewBindSource);
    if (TimeGUI::Button("+ Add Binding", TEVector2(-1.0f, 22.0f)) && !m_NewBindProp.IsEmpty() && !m_NewBindSource.IsEmpty())
    {
        node.Bindings.Add({m_NewBindProp, m_NewBindSource, false});
        m_NewBindSource = "";
        changed = true;
    }

    if (changed)
        SyncNodesToScript(tab);
}

void UIAssetEditor::DrawVariablesContainer(EditorTab &tab)
{
    if (!m_WorkingAsset)
        return;

    TimeGUI::TextColored(TEColor(1.0f, 0.82f, 0.35f, 1.0f), "Variables & ViewModel");
    TimeGUI::Separator();

    // Default ViewModel picker
    TEString curVM = m_WorkingAsset->GetDefaultViewModelType();
    if (TimeGUI::BeginCombo("ViewModel", curVM.c_str()))
    {
        TEArray<TEString> vmTypes = TEViewModelRegistry::Get().GetRegisteredTypes();
        for (size_t i = 0; i < vmTypes.Num(); ++i)
        {
            if (TimeGUI::Selectable(vmTypes[i].c_str(), vmTypes[i] == curVM))
            {
                m_WorkingAsset->SetDefaultViewModelType(vmTypes[i]);
                RebuildPreviewTree();
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndCombo();
    }

    // Add new typed variable (unified reflection picker)
    TimeGUI::InputTextWithHint("##NewUIVarName", "Var Name", m_NewVarName);
    EditorUtils::DrawTypePicker("##NewUIVarType", m_NewVarType);
    if (TimeGUI::Button("+ Add Variable", TEVector2(-1.0f, 22.0f)) && !m_NewVarName.IsEmpty())
    {
        UIAssetVariableDef vdef;
        vdef.Name = m_NewVarName;
        vdef.Value.SetTypeName(m_NewVarType);
        m_WorkingAsset->GetVariablesMutable().Add(vdef);
        m_NewVarName = "Var_" + TEString::FromInt(static_cast<int>(m_WorkingAsset->GetVariables().Num()));
        RebuildPreviewTree();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Spacing();
    auto &vars = m_WorkingAsset->GetVariablesMutable();
    int removeIdx = -1;
    for (size_t i = 0; i < vars.Num(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        bool dirty = false;
        if (EditorUtils::DrawPropertyValueEditor(vars[i].Name, vars[i].Value, &dirty) || dirty)
        {
            RebuildPreviewTree();
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::SameLine();
        if (TimeGUI::SmallButton("X"))
            removeIdx = static_cast<int>(i);
        TimeGUI::PopID();
    }
    if (removeIdx >= 0)
    {
        vars.RemoveAt(static_cast<size_t>(removeIdx));
        RebuildPreviewTree();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void UIAssetEditor::DrawWidgetDebugRecursive(TimeGUI::TimeGUIDrawList &dl, const TERef<UIWidget> &widget,
                                             const TEVector2 &origin)
{
    if (!widget)
        return;
    TEVector2 wMin = origin + widget->GetPosition();
    TEVector2 sz = widget->GetSize();
    if (sz.x < 10.0f) sz.x = 120.0f;
    if (sz.y < 10.0f) sz.y = 32.0f;
    TEVector2 wMax = wMin + sz;
    widget->DrawDebugOverlay(dl, wMin, wMax);
    const auto &children = widget->GetChildren();
    for (size_t i = 0; i < children.Num(); ++i)
        DrawWidgetDebugRecursive(dl, children[i], wMin);
}

void UIAssetEditor::OnDrawViewport(EditorTab &tab, const TEVector2 &size)
{
    TimeGUI::BeginChild("UIViewportBox", size, true);
    TimeGUI::TextColored(TEColor(0.24f, 0.88f, 0.56f, 1.0f), "[ Live Runtime Preview Instance ]");

    if (!m_PreviewError.IsEmpty())
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.35f, 0.35f, 1.0f), "Script Error: %s", m_PreviewError.c_str());
        TimeGUI::EndChild();
        return;
    }

    if (!m_PreviewRoot)
        RebuildPreviewTree();

    if (!m_PreviewRoot)
    {
        TimeGUI::TextDisabled("(No UI widgets — click + Add Widget on the left)");
        TimeGUI::EndChild();
        return;
    }

    TEVector2 baseOrigin = TimeGUI::GetCursorScreenPos();
    TEVector2 availPreview = TimeGUI::GetContentRegionAvail();
    TEVector2 rootSz = m_PreviewRoot->GetSize();
    TEVector2 origin = baseOrigin;
    if (availPreview.x > rootSz.x + 8.0f)
        origin.x += (availPreview.x - rootSz.x) * 0.5f;
    if (availPreview.y > rootSz.y + 8.0f)
        origin.y += (availPreview.y - rootSz.y) * 0.5f;
    TimeGUI::SetCursorScreenPos(origin);
    m_LastPreviewOrigin = origin;
    m_PreviewRoot->Draw();
    TimeGUI::SetCursorScreenPos(baseOrigin);
    TimeGUI::Dummy(TEVector2(0.0f, 0.0f));

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    TEFunction<bool(int, TEVector2 &, TEVector2 &)> computeNodeRect = [&](int idx, TEVector2 &outMin, TEVector2 &outMax) -> bool
    {
        if (idx < 0 || idx >= static_cast<int>(m_PreviewNodes.Num()))
            return false;
        const auto &n = m_PreviewNodes[static_cast<size_t>(idx)];
        if (n.ParentIndex < 0)
        {
            outMin = origin + n.Position;
            outMax = outMin + TEVector2(Max(20.0f, n.Size.x), Max(20.0f, n.Size.y));
            return true;
        }
        TEVector2 pMin(0.0f, 0.0f), pMax(0.0f, 0.0f);
        if (!computeNodeRect(n.ParentIndex, pMin, pMax))
            return false;
        const auto &pNode = m_PreviewNodes[static_cast<size_t>(n.ParentIndex)];
        TEVector2 innerOrigin(pMin.x + pNode.Padding.Left, pMin.y + pNode.Padding.Top);
        TEVector2 innerSize(Max(0.0f, (pMax.x - pMin.x) - pNode.Padding.Left - pNode.Padding.Right),
                            Max(0.0f, (pMax.y - pMin.y) - pNode.Padding.Top - pNode.Padding.Bottom));

        const UICanvasSlot &slot = n.CanvasSlot;
        bool hasAnchor = (slot.Anchors.Minimum.x != 0.0f || slot.Anchors.Minimum.y != 0.0f ||
                          slot.Anchors.Maximum.x != 0.0f || slot.Anchors.Maximum.y != 0.0f);
        TEVector2 drawPos = n.Position;
        TEVector2 drawSize(Max(20.0f, n.Size.x), Max(20.0f, n.Size.y));
        if (hasAnchor)
        {
            UICanvasSlot eff = slot;
            if (eff.Anchors.Minimum.x == eff.Anchors.Maximum.x && n.Size.x > 0.0f)
                eff.Offsets.Right = n.Size.x;
            if (eff.Anchors.Minimum.y == eff.Anchors.Maximum.y && n.Size.y > 0.0f)
                eff.Offsets.Bottom = n.Size.y;
            TEVector4 r = eff.ResolveRect(innerSize);
            drawPos = TEVector2(r.x, r.y);
            drawSize = TEVector2(Max(20.0f, r.z), Max(20.0f, r.w));
        }
        outMin = innerOrigin + drawPos;
        outMax = outMin + drawSize;
        return true;
    };

    if (m_DebugOverlay)
    {
        for (size_t i = 0; i < m_PreviewNodes.Num(); ++i)
        {
            TEVector2 dMin(0.0f, 0.0f), dMax(0.0f, 0.0f);
            if (!computeNodeRect(static_cast<int>(i), dMin, dMax))
                continue;
            const auto &dbgNode = m_PreviewNodes[i];
            dl.AddRect(dMin, dMax, TIMEGUI_COL32(80, 210, 255, 200), 0.0f, 0, 1.1f);
            TEString tag = dbgNode.ID + " [" + dbgNode.Type + "] " +
                           TEString::FromInt(static_cast<int>(dMax.x - dMin.x)) + "x" +
                           TEString::FromInt(static_cast<int>(dMax.y - dMin.y));
            dl.AddText(TEVector2(dMin.x + 3.0f, dMin.y + 2.0f), TIMEGUI_COL32(130, 235, 255, 240), tag.c_str());

            const auto &pad = dbgNode.Padding;
            if (i == static_cast<size_t>(m_SelectedNodeIndex) &&
                (pad.Left > 0.0f || pad.Top > 0.0f || pad.Right > 0.0f || pad.Bottom > 0.0f))
            {
                dl.AddRect(TEVector2(dMin.x + pad.Left, dMin.y + pad.Top),
                           TEVector2(dMax.x - pad.Right, dMax.y - pad.Bottom),
                           TIMEGUI_COL32(80, 235, 130, 175), 0.0f, 0, 1.0f);
            }
            const auto &ns = dbgNode.NineSliceMargins;
            if (i == static_cast<size_t>(m_SelectedNodeIndex) &&
                (ns.Left > 0.0f || ns.Top > 0.0f || ns.Right > 0.0f || ns.Bottom > 0.0f))
            {
                uint32_t nsCol = TIMEGUI_COL32(190, 120, 255, 200);
                if (ns.Left > 0.0f)
                    dl.AddLine(TEVector2(dMin.x + ns.Left, dMin.y), TEVector2(dMin.x + ns.Left, dMax.y), nsCol, 1.0f);
                if (ns.Right > 0.0f)
                    dl.AddLine(TEVector2(dMax.x - ns.Right, dMin.y), TEVector2(dMax.x - ns.Right, dMax.y), nsCol, 1.0f);
                if (ns.Top > 0.0f)
                    dl.AddLine(TEVector2(dMin.x, dMin.y + ns.Top), TEVector2(dMax.x, dMin.y + ns.Top), nsCol, 1.0f);
                if (ns.Bottom > 0.0f)
                    dl.AddLine(TEVector2(dMin.x, dMax.y - ns.Bottom), TEVector2(dMax.x, dMax.y - ns.Bottom), nsCol, 1.0f);
            }
        }
    }

    // Interactive Drag-to-Move + Selection Box for the selected widget
    if (m_SelectedNodeIndex >= 0 && m_SelectedNodeIndex < static_cast<int>(m_PreviewNodes.Num()))
    {
        UIWidgetNodeDef &sel = m_PreviewNodes[static_cast<size_t>(m_SelectedNodeIndex)];
        TEVector2 wMin(0.0f, 0.0f), wMax(0.0f, 0.0f);
        if (computeNodeRect(m_SelectedNodeIndex, wMin, wMax))
        {
            dl.AddRect(wMin, wMax, TIMEGUI_COL32(255, 195, 55, 220), 2.0f, 0, 1.5f);

            TEVector2 mouse = TimeGUI::GetMousePos();
            bool insideSel = (mouse.x >= wMin.x && mouse.x <= wMax.x && mouse.y >= wMin.y && mouse.y <= wMax.y);
            if (sel.ParentIndex >= 0 && !m_IsDraggingPreviewNode && insideSel && TimeGUI::IsWindowHovered() && TimeGUI::IsMouseClicked(0))
            {
                m_IsDraggingPreviewNode = true;
                m_DragStartMouse = mouse;
                m_DragStartPos = sel.Position;
            }
            if (m_IsDraggingPreviewNode)
            {
                if (TimeGUI::IsMouseDown(0))
                {
                    TEVector2 delta = mouse - m_DragStartMouse;
                    sel.Position = m_DragStartPos + delta;
                    sel.CanvasSlot.Offsets.Left = sel.Position.x;
                    sel.CanvasSlot.Offsets.Top = sel.Position.y;
                    RebuildPreviewTree();
                }
                else
                {
                    m_IsDraggingPreviewNode = false;
                    SyncNodesToScript(tab);
                }
            }
        }
    }

    TimeGUI::EndChild();
}

void UIAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    DrawVariablesContainer(tab);
}

void UIAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "ui_canvas \"" + graph.GetName() + "\" {\n"
                    "    root: UIBorder {\n"
                    "        size = [400.0, 280.0]\n"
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
    if (m_SelectedNodeIndex < 0 && !m_PreviewNodes.IsEmpty())
        m_SelectedNodeIndex = 0;
    else if (m_SelectedNodeIndex >= static_cast<int>(m_PreviewNodes.Num()))
        m_SelectedNodeIndex = m_PreviewNodes.IsEmpty() ? -1 : 0;
    RebuildPreviewTree();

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
