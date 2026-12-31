#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "EngineTypes/TEMap.hpp"
#include "PCGAsset.hpp"
#include "TimeGUI.hpp"

struct PCGTabState
{
    PCGAsset Asset;
    bool HasGenerated = false;
};

static TEMap<TEString, TERef<PCGTabState>> &GetPCGTabStates()
{
    static TEMap<TEString, TERef<PCGTabState>> s_States;
    return s_States;
}

static TEMap<TEString, int32> &GetPCGModuleCategories()
{
    static TEMap<TEString, int32> s_Categories;
    return s_Categories;
}

static PCGTabState &GetOrCreatePCGTabState(const TEString &assetPath)
{
    TEMap<TEString, TERef<PCGTabState>> &map = GetPCGTabStates();
    if (TERef<PCGTabState> *found = map.Find(assetPath); found && *found)
        return **found;
    TERef<PCGTabState> st = CreateRef<PCGTabState>();
    map[assetPath] = st;
    return *st;
}

static TEString CreatePCGAssetDefaultTemplate(const TEString &assetName)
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

static void PCGOnDrawPreview(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    PCGTabState &ps = GetOrCreatePCGTabState(tab.AssetPath);

    PCGAssetConfig &m_PreviewCfg = ps.Asset.GetConfig();
    PCGExecutionResult &m_PreviewResult = ps.Asset.GetResult();

    if (!ps.HasGenerated)
    {
        ps.Asset.Execute();
        ps.HasGenerated = true;
    }

    // Studio Toolbar
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Regenerate"))
    {
        PCGEngine::Execute(m_PreviewCfg, m_PreviewResult);
    }
    if (TimeGUI::Button("Randomize Seed"))
    {
        m_PreviewCfg.Seed = PCGNoise::Hash(m_PreviewCfg.Seed, 7919u, 1337u);
        PCGEngine::Execute(m_PreviewCfg, m_PreviewResult);
    }
    if (TimeGUI::Button("Clear"))
    {
        m_PreviewResult.Points.Clear();
        m_PreviewResult.Grid.Clear();
        m_PreviewResult.Rooms.Clear();
    }
    TimeGUI::EndRow();

    TEString statsStr = "Points: " + TEString::FromInt(static_cast<int32>(m_PreviewResult.Points.GetCount())) +
                        "  |  Grid: " + TEString::FromInt(m_PreviewResult.Grid.GetWidth()) + "x" +
                        TEString::FromInt(m_PreviewResult.Grid.GetHeight()) +
                        "  |  Rooms: " + TEString::FromInt(static_cast<int32>(m_PreviewResult.Rooms.Size())) +
                        "  |  Seed: " + TEString::FromInt(static_cast<int32>(m_PreviewCfg.Seed));
    TimeGUI::Text(statsStr);

    // Interactive 2D Preview Canvas
    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 w = (avail.x > 64.0f) ? avail.x : 256.0f;
    float32 h = (avail.y > 64.0f) ? avail.y : 140.0f;

    TimeGUI::InvisibleButton("##PCGPreviewCanvas", TEVector2(w, h));
    TEVector4 canvasRect = TimeGUI::GetItemRect();
    TEVector2 pMin(canvasRect.x, canvasRect.y);
    TEVector2 pMax(canvasRect.x + canvasRect.z, canvasRect.y + canvasRect.w);
    w = canvasRect.z > 1.0f ? canvasRect.z : w;
    h = canvasRect.w > 1.0f ? canvasRect.w : h;

    TimeGUIDrawList dl = TimeGUI::GetDrawList();

    dl.AddRectFilled(pMin, pMax, TEColor::FromRGBA8(0x1F, 0x18, 0x15, 0xFF), 4.0f);
    dl.AddRect(pMin, pMax, TEColor::FromRGBA8(0x52, 0x42, 0x3A, 0xFF), 4.0f, 1.0f);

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
                TEColor col = TEColor::FromRGBA8(0x30, 0x24, 0x1E, 0xFF);
                if (cell.TagFlags & PCGCellFlag_Stair)
                    col = TEColor::FromRGBA8(0xF4, 0xD4, 0x42, 0xFF);
                else if (cell.TagFlags & PCGCellFlag_Cliff)
                    col = TEColor::FromRGBA8(0x46, 0x4E, 0x5A, 0xFF);
                else if (cell.TagFlags & PCGCellFlag_OneWay)
                    col = TEColor::FromRGBA8(0x71, 0xB3, 0x3C, 0xFF);
                else if (cell.TagFlags & PCGCellFlag_Liquid)
                    col = TEColor::FromRGBA8(0x1E, 0x4A, 0x8B, 0xFF);
                else if (cell.CellType != 0)
                    col = (cell.Elevation >= 2) ? TEColor::FromRGBA8(0x55, 0x8E, 0x6B, 0xFF)
                                                : TEColor::FromRGBA8(0x42, 0x6A, 0x3F, 0xFF);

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
        TEColor col = TEColor::FromRGBA8(0xCC, 0x88, 0x44, 0xCC);
        if (rm.Role == "Start")
            col = TEColor::FromRGBA8(0x66, 0xCC, 0x44, 0xCC);
        else if (rm.Role == "Boss")
            col = TEColor::FromRGBA8(0xDD, 0x44, 0x44, 0xCC);
        else if (rm.Role == "Treasure")
            col = TEColor::FromRGBA8(0xEE, 0xCC, 0x33, 0xCC);

        dl.AddRectFilled(TEVector2(c.x - rw, c.y - rh), TEVector2(c.x + rw, c.y + rh), col, 3.0f);
        if (rm.ConnectedToId >= 0 && static_cast<size_t>(rm.ConnectedToId) < m_PreviewResult.Rooms.Size())
        {
            TEVector2 prevC = toScreen(m_PreviewResult.Rooms[static_cast<size_t>(rm.ConnectedToId)].Center);
            dl.AddLine(prevC, c, TEColor::FromRGBA8(0xDD, 0xDD, 0xDD, 0xFF), 2.0f);
        }
    }

    // Draw Scattered Points
    const TEArray<PCGPoint> &pts = m_PreviewResult.Points.GetPoints();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        TEVector2 sp = toScreen(pts[i].Position);
        dl.AddCircleFilled(sp, 3.0f * pts[i].Scale, TEColor::FromRGBA8(0x8B, 0xE0, 0x7B, 0xFF));
    }
}

static void PCGOnDrawInspector(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    PCGTabState &ps = GetOrCreatePCGTabState(tab.AssetPath);

    PCGAssetConfig &m_PreviewCfg = ps.Asset.GetConfig();
    PCGExecutionResult &m_PreviewResult = ps.Asset.GetResult();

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

static AssetEditorDescriptorComponent BuildPCGAssetEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "PCGAsset";
    cfg.Category = "PCG";
    cfg.Description = "Procedural Content Generation asset (.teasset)";
    cfg.HasPreview = true;
    cfg.CreateDefaultTemplateFn = &CreatePCGAssetDefaultTemplate;
    cfg.OnDrawPreviewFn = &PCGOnDrawPreview;
    cfg.OnDrawInspectorFn = &PCGOnDrawInspector;

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        DualViewTrait::DrawVariableContainer(tab, state, varCfg);
        TimeGUI::Separator();
        if (TimeGUI::CollapsingHeader("PCG Generator Parameters"))
            PCGOnDrawInspector(tab, state);
    };
    cfg.OnGetStatusMetricsFn = [](AssetEditorTabComponent &tab, DualViewTabState &) -> TEArray<TEPair<TEString, TEString>>
    {
        TEArray<TEPair<TEString, TEString>> out;
        TEMap<TEString, TERef<PCGTabState>> &map = GetPCGTabStates();
        if (TERef<PCGTabState> *found = map.Find(tab.AssetPath); found && *found)
        {
            const PCGTabState &ps = **found;
            out.Add(TEPair<TEString, TEString>("Seed", TEString::Format("%u", ps.Asset.GetConfig().Seed)));
            out.Add(TEPair<TEString, TEString>("Points", TEString::FromInt(ps.Asset.GetPointCount())));
        }
        return out;
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetPCGTabStates().Remove(assetPath);
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildPCGModuleEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "PCGModule";
    cfg.Category = "PCG";
    cfg.Description = "Reusable TScript PCG filter/topology rule module";
    cfg.CreateDefaultTemplateFn = [](const TEString &assetName) -> TEString
    {
        TEString tmpl = "PCGModule: " + assetName + "\n";
        tmpl += "Description: Reusable TScript PCG filter/topology rule module\n";
        tmpl += "---TSCRIPT---\n";
        tmpl += "// Reusable PCGModule TScript\n";
        tmpl += "on_apply(int seed) {\n";
        tmpl += "    var val = PCGUtils.EvaluateNoise2D(0.0, 0.0, seed, 2);\n";
        tmpl += "}\n";
        return tmpl;
    };

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        int32 &catIdx = GetPCGModuleCategories()[tab.AssetPath];
        TimeGUI::TextColored(TEColor(0.45f, 0.88f, 0.55f, 1.0f), "PCG Module");
        TEArray<TEString> categories = {"Filter", "Topology", "Scatter", "Noise", "Biome"};
        TimeGUI::Combo("Category", &catIdx, categories);
        TimeGUI::Separator();
        DualViewTrait::DrawVariableContainer(tab, state, varCfg);
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetPCGModuleCategories().Remove(assetPath);
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildPCGParamCollectionEditorDesc()
{
    DataAssetTraitConfig cfg;
    cfg.AssetType = "PCGParamCollection";
    cfg.Category = "PCG";
    cfg.Description = "Shared global PCG parameters & triggers (.teasset)";
    cfg.TypeFilter.KindFlags = TETypeFilter_Primitive;
    cfg.TypeFilter.ContainerMask = TEContainerMask_Single;
    cfg.TypeFilter.AllowedTypes = {"Float", "Int", "Bool", "String", "Vector2"};
    cfg.CreateDefaultTemplateFn = [](const TEString &assetName) -> TEString
    {
        TEString tmpl = "PCGParamCollection: " + assetName + "\n";
        tmpl += "Type: PCGParamCollection\n";
        tmpl += "PropertyCount: 3\n";
        tmpl += "Property: GlobalSeed|Int|Single|1337\n";
        tmpl += "Property: BiomeMoisture|Float|Single|0.5500\n";
        tmpl += "Property: TreeDensity|Float|Single|0.6500\n";
        tmpl += "Trigger: OnRegenerateWorld\n";
        return tmpl;
    };
    return DataAssetTrait::BuildDescriptor(cfg);
}

TE_REGISTER_ASSET_EDITOR_EXT(PCGAsset, BuildPCGAssetEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(PCGModule, BuildPCGModuleEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(PCGParamCollection, BuildPCGParamCollectionEditorDesc)
