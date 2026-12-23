#include "PCGAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "TimeGUI.hpp"
#include <stdio.h>

TE_REGISTER_ASSET_EDITOR(PCGAssetEditor)
TE_REGISTER_ASSET_EDITOR(PCGModuleAssetEditor)
TE_REGISTER_ASSET_EDITOR(PCGParamCollectionAssetEditor)

TEString PCGAssetEditor::CreateDefaultTemplate(const TEString &assetName) const
{
    TEString tmpl = "PCGAsset: " + assetName + "\n";
    tmpl += "ModeId: OpenWorldChunk\n";
    tmpl += "GeneratorMode: 2\n";
    tmpl += "QualityTier: 2\n";
    tmpl += "Seed: 1337\n";
    tmpl += "Chunk: 0|0\n";
    tmpl += "Bounds: -256.00|-256.00|256.00|256.00\n";
    tmpl += "Spacing: 36.00\n";
    tmpl += "TargetCount: 180\n";
    tmpl += "Noise: 0.00800|3|0.350\n";
    tmpl += "Grid: 32|32\n";
    tmpl += "RoomCount: 6\n";
    tmpl += "Param: TreeDensity|0.6500|0.0000|1.0000\n";
    tmpl += "Param: CliffThreshold|0.6200|0.2000|0.9000\n";
    tmpl += "---TSCRIPT---\n";
    tmpl += "// PCG Generator Pipeline (TScript)\n";
    tmpl += "var seed = 1337\n";
    tmpl += "on_ready() {\n";
    tmpl += "    var n = PCGUtils.EvaluateNoise2D(12.0, 24.0, seed, 3);\n";
    tmpl += "}\n";
    return tmpl;
}

void PCGAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)tab;
    (void)state;

    PCGAssetConfig &m_PreviewCfg = m_Asset.GetConfig();
    PCGExecutionResult &m_PreviewResult = m_Asset.GetResult();

    if (!m_HasGenerated)
    {
        m_Asset.Execute();
        m_HasGenerated = true;
    }

    // Studio Toolbar
    if (TimeGUI::Button("Regenerate"))
    {
        PCGEngine::Execute(m_PreviewCfg, m_PreviewResult);
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Randomize Seed"))
    {
        m_PreviewCfg.Seed = PCGNoise::Hash(m_PreviewCfg.Seed, 7919u, 1337u);
        PCGEngine::Execute(m_PreviewCfg, m_PreviewResult);
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Clear"))
    {
        m_PreviewResult.Points.Clear();
        m_PreviewResult.Grid.Clear();
        m_PreviewResult.Rooms.Clear();
    }

    TEString statsStr = "Points: " + TEString::FromInt(static_cast<int32>(m_PreviewResult.Points.GetCount())) +
                        "  |  Grid: " + TEString::FromInt(m_PreviewResult.Grid.GetWidth()) + "x" +
                        TEString::FromInt(m_PreviewResult.Grid.GetHeight()) +
                        "  |  Rooms: " + TEString::FromInt(static_cast<int32>(m_PreviewResult.Rooms.Size())) +
                        "  |  Seed: " + TEString::FromInt(static_cast<int32>(m_PreviewCfg.Seed));
    TimeGUI::Text(statsStr.c_str());

    // Interactive 2D Preview Canvas
    TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 w = (avail.x > 64.0f) ? avail.x : 256.0f;
    float32 h = (avail.y > 64.0f) ? avail.y : 140.0f;

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 pMin = canvasPos;
    TEVector2 pMax(canvasPos.x + w, canvasPos.y + h);

    dl.AddRectFilled(pMin, pMax, 0xFF15181Fu, 4.0f);
    dl.AddRect(pMin, pMax, 0xFF3A4252u, 4.0f, 1.0f);

    // Draw Grid / Elevation / Auto-Tiles if present
    int32 gw = m_PreviewResult.Grid.GetWidth();
    int32 gh = m_PreviewResult.Grid.GetHeight();
    if (gw > 0 && gh > 0)
    {
        float32 cw = w / static_cast<float32>(gw);
        float32 ch = h / static_cast<float32>(gh);
        for (int32 y = 0; y < gh; ++y)
        {
            for (int32 x = 0; x < gw; ++x)
            {
                const PCGCell &cell = m_PreviewResult.Grid.At(x, y);
                uint32 col = 0xFF1E2430u;
                if (cell.TagFlags & PCGCellFlag_Stair)
                    col = 0xFF42D4F4u;
                else if (cell.TagFlags & PCGCellFlag_Cliff)
                    col = 0xFF5A4E46u;
                else if (cell.TagFlags & PCGCellFlag_OneWay)
                    col = 0xFF3CB371u;
                else if (cell.TagFlags & PCGCellFlag_Liquid)
                    col = 0xFF8B4A1Eu;
                else if (cell.CellType != 0)
                    col = (cell.Elevation >= 2) ? 0xFF6B8E55u : 0xFF3F6A42u;

                TEVector2 c0(pMin.x + static_cast<float32>(x) * cw, pMin.y + static_cast<float32>(y) * ch);
                TEVector2 c1(c0.x + cw - 1.0f, c0.y + ch - 1.0f);
                dl.AddRectFilled(c0, c1, col, 0.0f);
            }
        }
    }

    // Draw Rooms & Corridors if present
    float32 bw = m_PreviewCfg.BoundsMax.x - m_PreviewCfg.BoundsMin.x;
    float32 bh = m_PreviewCfg.BoundsMax.y - m_PreviewCfg.BoundsMin.y;
    if (bw < 1.0f)
        bw = 512.0f;
    if (bh < 1.0f)
        bh = 512.0f;

    auto toScreen = [&](const TEVector2 &world) -> TEVector2
    {
        float32 nx = (world.x - m_PreviewCfg.BoundsMin.x) / bw;
        float32 ny = (world.y - m_PreviewCfg.BoundsMin.y) / bh;
        return TEVector2(pMin.x + nx * w, pMin.y + ny * h);
    };

    for (size_t i = 0; i < m_PreviewResult.Rooms.Size(); ++i)
    {
        const PCGRoomDef &rm = m_PreviewResult.Rooms[i];
        TEVector2 c = toScreen(rm.Center);
        float32 rw = (rm.Size.x / bw) * w * 0.5f;
        float32 rh = (rm.Size.y / bh) * h * 0.5f;
        uint32 col = 0xCC4488CCu;
        if (rm.Role == "Start")
            col = 0xCC44CC66u;
        else if (rm.Role == "Boss")
            col = 0xCC4444DDu;
        else if (rm.Role == "Treasure")
            col = 0xCC33CCEEu;

        dl.AddRectFilled(TEVector2(c.x - rw, c.y - rh), TEVector2(c.x + rw, c.y + rh), col, 3.0f);
        if (rm.ConnectedToId >= 0 && static_cast<size_t>(rm.ConnectedToId) < m_PreviewResult.Rooms.Size())
        {
            TEVector2 prevC = toScreen(m_PreviewResult.Rooms[static_cast<size_t>(rm.ConnectedToId)].Center);
            dl.AddLine(prevC, c, 0xFFDDDDDDu, 2.0f);
        }
    }

    // Draw Scattered Points
    const TEArray<PCGPoint> &pts = m_PreviewResult.Points.GetPoints();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        TEVector2 sp = toScreen(pts[i].Position);
        dl.AddCircleFilled(sp, 3.0f * pts[i].Scale, 0xFF7BE08Bu, 8);
    }

    TimeGUI::Dummy(TEVector2(w, h));
}

void PCGAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    DrawVariableContainer(tab, state);
    TimeGUI::Separator();
    if (TimeGUI::CollapsingHeader("PCG Generator Parameters"))
    {
        OnDrawInspector(tab, state);
    }
}

void PCGAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    (void)tab;
    (void)state;

    PCGAssetConfig &m_PreviewCfg = m_Asset.GetConfig();
    PCGExecutionResult &m_PreviewResult = m_Asset.GetResult();

    bool dirty = false;
    TEArray<TEString> modes = PCGModeRegistry::Get().GetRegisteredModes();
    int32 currentModeIdx = 0;
    for (size_t i = 0; i < modes.Size(); ++i)
    {
        if (modes[i] == m_PreviewCfg.ModeId)
        {
            currentModeIdx = static_cast<int32>(i);
            break;
        }
    }
    if (modes.Size() > 0 &&
        TimeGUI::SliderInt("Registered Mode Index", &currentModeIdx, 0, static_cast<int32>(modes.Size() - 1)))
    {
        m_PreviewCfg.ModeId = modes[static_cast<size_t>(currentModeIdx)];
        dirty = true;
    }
    TimeGUI::Text(("Active Mode: " + m_PreviewCfg.ModeId).c_str());

    if (TimeGUI::Checkbox("Use Noise Texture Mask", &m_PreviewCfg.UseNoiseTextureMask))
        dirty = true;
    if (m_PreviewCfg.UseNoiseTextureMask &&
        TimeGUI::DragFloat("Alpha Mask Threshold", &m_PreviewCfg.AlphaMaskThreshold, 0.01f, 0.0f, 1.0f))
        dirty = true;

    int32 genMode = static_cast<int32>(m_PreviewCfg.GeneratorMode);
    if (TimeGUI::SliderInt("Generator (0=Grid,1=Rand,2=Poisson)", &genMode, 0, 2))
    {
        m_PreviewCfg.GeneratorMode = static_cast<EPCGGeneratorMode>(genMode);
        dirty = true;
    }

    int32 tier = static_cast<int32>(m_PreviewCfg.QualityTier);
    if (TimeGUI::SliderInt("Quality Tier (0=Potato..3=Ultra)", &tier, 0, 3))
    {
        m_PreviewCfg.QualityTier = static_cast<EPCGQualityTier>(tier);
        dirty = true;
    }

    int32 seed = static_cast<int32>(m_PreviewCfg.Seed);
    if (TimeGUI::DragInt("Seed", &seed, 1.0f, 0, 999999))
    {
        m_PreviewCfg.Seed = static_cast<uint32>(seed);
        dirty = true;
    }

    if (TimeGUI::DragFloat("Spacing", &m_PreviewCfg.Spacing, 1.0f, 8.0f, 128.0f))
        dirty = true;
    if (TimeGUI::DragInt("Target Count", &m_PreviewCfg.TargetCount, 5.0f, 10, 4096))
        dirty = true;
    if (TimeGUI::DragFloat("Noise Threshold", &m_PreviewCfg.NoiseThreshold, 0.01f, 0.0f, 0.95f))
        dirty = true;

    if (dirty)
    {
        PCGEngine::Execute(m_PreviewCfg, m_PreviewResult);
    }
}

TEString PCGModuleAssetEditor::CreateDefaultTemplate(const TEString &assetName) const
{
    TEString tmpl = "PCGModule: " + assetName + "\n";
    tmpl += "Description: Reusable TScript PCG filter/topology rule module\n";
    tmpl += "---TSCRIPT---\n";
    tmpl += "// Reusable PCGModule TScript\n";
    tmpl += "on_apply(int seed) {\n";
    tmpl += "    var val = PCGUtils.EvaluateNoise2D(0.0, 0.0, seed, 2);\n";
    tmpl += "}\n";
    return tmpl;
}

void PCGModuleAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::TextColored(TEColor(0.45f, 0.88f, 0.55f, 1.0f), "PCG Module");
    const char *categories[] = {"Filter", "Topology", "Scatter", "Noise", "Biome"};
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::Combo("Category", &m_CategoryIdx, categories, 5);
    TimeGUI::Separator();
    DrawVariableContainer(tab, state);
}

TEString PCGParamCollectionAssetEditor::CreateDefaultTemplate(const TEString &assetName) const
{
    TEString tmpl = "PCGParamCollection: " + assetName + "\n";
    tmpl += "Param: GlobalSeed|1337.0000|0.0000|999999.0000\n";
    tmpl += "Param: BiomeMoisture|0.5500|0.0000|1.0000\n";
    tmpl += "Param: TreeDensity|0.6500|0.0000|1.0000\n";
    tmpl += "Trigger: OnRegenerateWorld\n";
    return tmpl;
}
