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
    bool ShowNoiseMask = false;
    bool ShowBiomes = true;
    bool ShowRegions = true;
    bool ShowPaths = true;
    bool ShowTileTags = false;
    TEString NewModulePath;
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
    if (!assetPath.IsEmpty())
        st->Asset.LoadFromFile(assetPath);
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
    tmpl += "Jitter: 0.250\n";
    tmpl += "TargetCount: 180\n";
    tmpl += "Noise: 0.00800|3|0.000\n";
    tmpl += "Moisture: 1|0.00600|2\n";
    tmpl += "Grid: 32|32\n";
    tmpl += "RoomCount: 4\n";
    tmpl += "PlatformDensity: 0.450\n";
    tmpl += "EmbedLinearSpine: 0\n";
    tmpl += "FilterPointsByGrid: 1\n";
    tmpl += "Biome: Water|0.000|0.300|0.000|1.000|2|0|4|Wave|0.120|0.320|0.620|1.000\n";
    tmpl += "Biome: Meadow|0.300|0.700|0.000|1.000|1|1|1|Grass|0.300|0.620|0.320|1.000\n";
    tmpl += "Biome: Highland|0.700|1.000|0.000|1.000|1|2|1|Stone|0.520|0.540|0.580|1.000\n";
    tmpl += "---TSCRIPT---\n";
    tmpl += "// PCG Generator Pipeline (bound directly to this PCGAsset)\n";
    tmpl += "on_generate() {\n";
    tmpl += "    // Example: ExcludeCircle(0.0, 0.0, 48.0);\n";
    tmpl += "}\n";
    return tmpl;
}

static TEColor BiomeColorOrDefault(const PCGAssetConfig &cfg, int32 biomeIndex, const TEColor &fallback)
{
    if (biomeIndex >= 0 && TECast<size_t>(biomeIndex) < cfg.Biomes.Size())
    {
        const TEVector4 &c = cfg.Biomes[TECast<size_t>(biomeIndex)].DebugColor;
        return TEColor(c.x, c.y, c.z, c.w);
    }
    return fallback;
}

static void PCGOnDrawPreview(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    PCGTabState &ps = GetOrCreatePCGTabState(tab.AssetPath);
    PCGAssetConfig &cfg = ps.Asset.GetConfig();
    PCGExecutionResult &res = ps.Asset.GetResult();

    if (!ps.HasGenerated)
    {
        ps.Asset.Execute();
        ps.HasGenerated = true;
    }

    // Studio Toolbar
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Regenerate"))
        ps.Asset.Execute();
    if (TimeGUI::Button("Randomize Seed"))
    {
        cfg.Seed = PCGNoise::Hash(cfg.Seed, 7919u, 1337u);
        ps.Asset.Execute();
    }
    if (TimeGUI::Button("Clear"))
        ps.Asset.Clear();
    TimeGUI::Checkbox("Noise Mask", &ps.ShowNoiseMask);
    TimeGUI::Checkbox("Biomes", &ps.ShowBiomes);
    TimeGUI::Checkbox("Regions", &ps.ShowRegions);
    TimeGUI::Checkbox("Paths", &ps.ShowPaths);
    TimeGUI::Checkbox("Tile Tags", &ps.ShowTileTags);
    TimeGUI::EndRow();

    const TEString statsStr =
        "Mode: " + cfg.ModeId + "  |  Points: " + TEString::FromInt(TECast<int32>(res.Points.GetCount())) +
        "  |  Grid: " + TEString::FromInt(res.Grid.GetWidth()) + "x" + TEString::FromInt(res.Grid.GetHeight()) +
        "  |  Rooms: " + TEString::FromInt(TECast<int32>(res.Rooms.Size())) +
        "  |  Paths: " + TEString::FromInt(TECast<int32>(res.Paths.Size())) +
        "  |  Seed: " + TEString::Format("%u", cfg.Seed) + "  |  " +
        TEString::FromFloat(TECast<float32>(res.ElapsedMs), 2) + " ms";
    TimeGUI::Text(statsStr);

    // Interactive 2D Preview Canvas
    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 w = (avail.x > 64.0f) ? avail.x : 256.0f;
    float32 h = (avail.y > 88.0f) ? (avail.y - 24.0f) : 160.0f;

    TimeGUI::InvisibleButton("##PCGPreviewCanvas", TEVector2(w, h));
    const TEVector4 canvasRect = TimeGUI::GetItemRect();
    const TEVector2 pMin(canvasRect.x, canvasRect.y);
    const TEVector2 pMax(canvasRect.x + canvasRect.z, canvasRect.y + canvasRect.w);
    w = (canvasRect.z > 1.0f) ? canvasRect.z : w;
    h = (canvasRect.w > 1.0f) ? canvasRect.w : h;

    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    dl.AddRectFilled(pMin, pMax, TEColor::FromRGBA8(0x19, 0x16, 0x18, 0xFF), 4.0f);
    dl.AddRect(pMin, pMax, TEColor::FromRGBA8(0x52, 0x42, 0x3A, 0xFF), 4.0f, 1.0f);

    float32 bw = cfg.BoundsMax.x - cfg.BoundsMin.x;
    float32 bh = cfg.BoundsMax.y - cfg.BoundsMin.y;
    if (bw < 1.0f)
        bw = 512.0f;
    if (bh < 1.0f)
        bh = 512.0f;

    auto toScreen = [&](const TEVector2 &world) -> TEVector2
    {
        const float32 nx = (world.x - cfg.BoundsMin.x) / bw;
        const float32 ny = (world.y - cfg.BoundsMin.y) / bh;
        return TEVector2(pMin.x + nx * w, pMin.y + ny * h);
    };

    // Optional Noise / Alpha Mask heatmap (downsampled safely for potato PCs)
    if (ps.ShowNoiseMask && res.NoiseTexture.IsValid())
    {
        const int32 stepX = (res.NoiseTexture.Width > 64) ? (res.NoiseTexture.Width / 64) : 1;
        const int32 stepY = (res.NoiseTexture.Height > 64) ? (res.NoiseTexture.Height / 64) : 1;
        const float32 cw = (w / TECast<float32>(res.NoiseTexture.Width)) * TECast<float32>(stepX);
        const float32 ch = (h / TECast<float32>(res.NoiseTexture.Height)) * TECast<float32>(stepY);
        for (int32 y = 0; y < res.NoiseTexture.Height; y += stepY)
        {
            for (int32 x = 0; x < res.NoiseTexture.Width; x += stepX)
            {
                const float32 a = res.NoiseTexture.AlphaValues[TECast<size_t>(y * res.NoiseTexture.Width + x)];
                const TEColor gCol(a, a, a, 0.85f);
                const TEVector2 c0(pMin.x + (TECast<float32>(x) / TECast<float32>(res.NoiseTexture.Width)) * w,
                                   pMin.y + (TECast<float32>(y) / TECast<float32>(res.NoiseTexture.Height)) * h);
                dl.AddRectFilled(c0, TEVector2(c0.x + cw, c0.y + ch), gCol, 0.0f);
            }
        }
    }

    // Draw Grid / Biomes / Elevation / Auto-Tiles
    const int32 gw = res.Grid.GetWidth();
    const int32 gh = res.Grid.GetHeight();
    if (gw > 0 && gh > 0 && !ps.ShowNoiseMask)
    {
        const float32 cw = w / TECast<float32>(gw);
        const float32 ch = h / TECast<float32>(gh);
        for (int32 y = 0; y < gh; ++y)
        {
            for (int32 x = 0; x < gw; ++x)
            {
                const PCGCell &cell = res.Grid.At(x, y);
                TEColor col = TEColor::FromRGBA8(0x2A, 0x24, 0x22, 0xFF);
                if (cell.TagFlags & PCGCellFlag_Stair)
                    col = TEColor::FromRGBA8(0xF4, 0xD4, 0x42, 0xFF);
                else if (cell.TagFlags & PCGCellFlag_Road)
                    col = TEColor::FromRGBA8(0xC2, 0xA2, 0x6E, 0xFF);
                else if (cell.TagFlags & PCGCellFlag_POI)
                    col = TEColor::FromRGBA8(0xB8, 0x7A, 0x56, 0xFF);
                else if (cell.TagFlags & PCGCellFlag_Cliff)
                    col = TEColor::FromRGBA8(0x46, 0x4E, 0x5A, 0xFF);
                else if (cell.TagFlags & PCGCellFlag_OneWay)
                    col = TEColor::FromRGBA8(0x71, 0xB3, 0x3C, 0xFF);
                else if (ps.ShowBiomes && !cfg.Biomes.IsEmpty())
                    col = BiomeColorOrDefault(cfg, cell.BiomeIndex, col);
                else if (cell.TagFlags & PCGCellFlag_Liquid)
                    col = TEColor::FromRGBA8(0x1E, 0x4A, 0x8B, 0xFF);
                else if (cell.CellType != 0)
                    col = (cell.Elevation >= 2) ? TEColor::FromRGBA8(0x55, 0x8E, 0x6B, 0xFF)
                                                : TEColor::FromRGBA8(0x42, 0x6A, 0x3F, 0xFF);

                const TEVector2 c0(pMin.x + TECast<float32>(x) * cw, pMin.y + TECast<float32>(y) * ch);
                const TEVector2 c1(c0.x + cw - 0.5f, c0.y + ch - 0.5f);
                dl.AddRectFilled(c0, c1, col, 0.0f);

                if (ps.ShowTileTags && cw >= 22.0f && ch >= 14.0f && !cell.ResolvedTileTag.IsEmpty())
                    dl.AddText(TEVector2(c0.x + 2.0f, c0.y + 1.0f), cell.ResolvedTileTag.Substr(0, 4),
                               TEColor(1.0f, 1.0f, 1.0f, 0.8f), 10.0f);
            }
        }
    }

    // Draw TEPath2D paths & optional width ribbons
    if (ps.ShowPaths)
    {
        for (size_t pi = 0; pi < res.Paths.Size(); ++pi)
        {
            const TEPath2D &path = res.Paths[pi];
            const float32 total = path.GetTotalLength();
            if (total <= 1e-3f)
                continue;
            const int32 segs = (path.GetPointCount() * 10 < 128) ? (path.GetPointCount() * 10) : 128;
            TEArray<TEVector2> screenPts;
            screenPts.Reserve(TECast<size_t>(segs + 1));
            for (int32 s = 0; s <= segs; ++s)
            {
                const float32 d = (TECast<float32>(s) / TECast<float32>(segs)) * total;
                screenPts.Add(toScreen(path.EvaluateAtDistance(d)));
            }
            const float32 avgPxWidth = (path.DefaultWidth / bw) * w;
            if (avgPxWidth >= 3.0f)
                dl.AddPolyline(screenPts.Data(), TECast<int32>(screenPts.Size()), TEColor(0.95f, 0.82f, 0.45f, 0.35f),
                               avgPxWidth);
            dl.AddPolyline(screenPts.Data(), TECast<int32>(screenPts.Size()), TEColor(0.98f, 0.84f, 0.30f, 0.95f),
                           2.0f);
        }
    }

    // Draw Regions (Circle / Rect / Segment)
    if (ps.ShowRegions)
    {
        for (size_t r = 0; r < cfg.Regions.Size(); ++r)
        {
            const PCGRegionDef &reg = cfg.Regions[r];
            const TEColor rCol = reg.Exclude ? TEColor(0.95f, 0.35f, 0.35f, 0.8f) : TEColor(0.35f, 0.95f, 0.55f, 0.8f);
            if (reg.Shape == EPCGRegionShape::Circle)
            {
                const TEVector2 c = toScreen(reg.Center);
                const float32 rad = (reg.Radius / bw) * w;
                dl.AddCircle(c, rad, rCol, 28, 1.5f);
            }
            else if (reg.Shape == EPCGRegionShape::Rect)
            {
                const TEVector2 a =
                    toScreen(TEVector2(reg.Center.x - reg.HalfExtents.x, reg.Center.y - reg.HalfExtents.y));
                const TEVector2 b =
                    toScreen(TEVector2(reg.Center.x + reg.HalfExtents.x, reg.Center.y + reg.HalfExtents.y));
                dl.AddRect(a, b, rCol, 0.0f, 1.5f);
            }
            else
            {
                dl.AddLine(toScreen(reg.Center), toScreen(reg.EndPoint), rCol, (reg.Width / bw) * w);
            }
        }
    }

    // Draw Rooms / Nodes & Labels
    for (size_t i = 0; i < res.Rooms.Size(); ++i)
    {
        const PCGRoomDef &rm = res.Rooms[i];
        const TEVector2 c = toScreen(rm.Center);
        const float32 rw = (rm.Size.x / bw) * w * 0.5f;
        const float32 rh = (rm.Size.y / bh) * h * 0.5f;
        dl.AddRectFilled(TEVector2(c.x - rw, c.y - rh), TEVector2(c.x + rw, c.y + rh),
                         TEColor(0.85f, 0.56f, 0.30f, 0.55f), 3.0f);
        dl.AddRect(TEVector2(c.x - rw, c.y - rh), TEVector2(c.x + rw, c.y + rh), TEColor(0.98f, 0.84f, 0.55f, 0.9f),
                   3.0f, 1.2f);
        if (rm.ConnectedToId >= 0 && TECast<size_t>(rm.ConnectedToId) < res.Rooms.Size())
        {
            const TEVector2 prevC = toScreen(res.Rooms[TECast<size_t>(rm.ConnectedToId)].Center);
            dl.AddLine(prevC, c, TEColor(0.92f, 0.92f, 0.92f, 0.65f), 1.5f);
        }
        dl.AddText(TEVector2(c.x - rw + 3.0f, c.y - 6.0f), rm.Role, TEColor(1.0f, 1.0f, 1.0f, 0.95f), 11.0f);
    }

    // Draw Scattered Points
    const TEArray<PCGPoint> &pts = res.Points.GetPoints();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        const TEVector2 sp = toScreen(pts[i].Position);
        const TEColor ptCol =
            (ps.ShowBiomes && !cfg.Biomes.IsEmpty())
                ? BiomeColorOrDefault(cfg, pts[i].BiomeIndex, TEColor::FromRGBA8(0x8B, 0xE0, 0x7B, 0xFF))
                : TEColor::FromRGBA8(0x8B, 0xE0, 0x7B, 0xFF);
        dl.AddCircleFilled(sp, 2.8f * pts[i].Scale, ptCol);
    }

    // Hover Cell / World Readout Tooltip
    const TEVector2 mp = TimeGUI::GetMousePos();
    if (mp.x >= pMin.x && mp.x <= pMax.x && mp.y >= pMin.y && mp.y <= pMax.y)
    {
        const float32 nx = (mp.x - pMin.x) / w;
        const float32 ny = (mp.y - pMin.y) / h;
        const float32 wx = cfg.BoundsMin.x + nx * bw;
        const float32 wy = cfg.BoundsMin.y + ny * bh;
        TEString tip = "World: (" + TEString::FromFloat(wx, 1) + ", " + TEString::FromFloat(wy, 1) + ")";
        if (gw > 0 && gh > 0)
        {
            int32 gx = TECast<int32>(nx * TECast<float32>(gw));
            int32 gy = TECast<int32>(ny * TECast<float32>(gh));
            if (gx >= gw)
                gx = gw - 1;
            if (gy >= gh)
                gy = gh - 1;
            const PCGCell &c = res.Grid.At(gx, gy);
            tip += "\nCell: (" + TEString::FromInt(gx) + ", " + TEString::FromInt(gy) +
                   ")  Type: " + TEString::FromInt(c.CellType) + "  Elev: " + TEString::FromInt(c.Elevation) +
                   "  Biome: " + TEString::FromInt(c.BiomeIndex) + "  Mask: " + TEString::FromInt(c.NeighborMask) +
                   "  Tag: " + (c.ResolvedTileTag.IsEmpty() ? TEString("-") : c.ResolvedTileTag);
        }
        if (!res.Paths.IsEmpty())
        {
            tip += "\nNearest Path Dist: " + TEString::FromFloat(res.Paths[0].DistanceTo(TEVector2(wx, wy)), 1);
        }
        TimeGUI::SetTooltip(tip);
    }

    // Compact Legend Strip
    TimeGUI::TextColored(TEColor(0.85f, 0.85f, 0.85f, 0.85f),
                         "Legend: Road=Tan | POI=Bronze | Stair=Gold | Cliff=Slate | OneWay=Green | Excl=Red");
}

static void PCGOnDrawInspector(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    PCGTabState &ps = GetOrCreatePCGTabState(tab.AssetPath);
    PCGAssetConfig &cfg = ps.Asset.GetConfig();

    bool dirty = false;

    if (TimeGUI::CollapsingHeader("Core & Bounds"))
    {
        TEArray<TEString> modes = PCGModeRegistry::Get().GetRegisteredModes();
        int32 modeIdx = 0;
        for (size_t i = 0; i < modes.Size(); ++i)
        {
            if (modes[i] == cfg.ModeId)
            {
                modeIdx = TECast<int32>(i);
                break;
            }
        }
        if (!modes.IsEmpty() && TimeGUI::Combo("Mode", &modeIdx, modes))
        {
            cfg.ModeId = modes[TECast<size_t>(modeIdx)];
            dirty = true;
        }

        TEArray<TEString> genModes = {"Grid", "RandomScatter", "PoissonDisk"};
        int32 genIdx = TECast<int32>(cfg.GeneratorMode);
        if (TimeGUI::Combo("Generator", &genIdx, genModes))
        {
            cfg.GeneratorMode = TECast<EPCGGeneratorMode>(genIdx);
            dirty = true;
        }

        TEArray<TEString> tiers = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
        int32 tierIdx = TECast<int32>(cfg.QualityTier);
        if (TimeGUI::Combo("Quality Tier", &tierIdx, tiers))
        {
            cfg.QualityTier = TECast<EPCGQualityTier>(tierIdx);
            dirty = true;
        }

        int32 seed = TECast<int32>(cfg.Seed);
        if (TimeGUI::DragInt("Seed", &seed, 1.0f, 0, 9999999))
        {
            cfg.Seed = TECast<uint32>(seed);
            dirty = true;
        }
        if (TimeGUI::DragInt("Chunk X", &cfg.ChunkX, 1.0f, -1000, 1000))
            dirty = true;
        if (TimeGUI::DragInt("Chunk Y", &cfg.ChunkY, 1.0f, -1000, 1000))
            dirty = true;
        if (TimeGUI::DragFloat2("Bounds Min", cfg.BoundsMin, 4.0f, -4096.0f, 4096.0f))
            dirty = true;
        if (TimeGUI::DragFloat2("Bounds Max", cfg.BoundsMax, 4.0f, -4096.0f, 4096.0f))
            dirty = true;
        if (TimeGUI::Checkbox("Enable TScript Pipeline", &cfg.EnableTScript))
            dirty = true;
    }

    if (TimeGUI::CollapsingHeader("Scatter, Noise & Alpha Mask"))
    {
        if (TimeGUI::DragFloat("Spacing", &cfg.Spacing, 1.0f, 4.0f, 256.0f))
            dirty = true;
        if (TimeGUI::DragFloat("Jitter", &cfg.Jitter, 0.01f, 0.0f, 1.0f))
            dirty = true;
        if (TimeGUI::DragInt("Target Count", &cfg.TargetCount, 5.0f, 0, 8192))
            dirty = true;
        if (TimeGUI::DragFloat("Noise Frequency", &cfg.NoiseFrequency, 0.0005f, 0.0005f, 0.25f))
            dirty = true;
        if (TimeGUI::DragInt("Noise Octaves", &cfg.NoiseOctaves, 1.0f, 1, 6))
            dirty = true;
        if (TimeGUI::DragFloat("Noise Threshold", &cfg.NoiseThreshold, 0.01f, 0.0f, 0.95f))
            dirty = true;
        if (TimeGUI::Checkbox("Filter Points By Grid", &cfg.FilterPointsByGrid))
            dirty = true;
        if (TimeGUI::Checkbox("Use Noise / Alpha Mask", &cfg.UseNoiseTextureMask))
            dirty = true;
        if (cfg.UseNoiseTextureMask)
        {
            if (TimeGUI::InputText("Alpha Mask Texture", cfg.AlphaMaskTexturePath))
                dirty = true;
            if (TimeGUI::DragFloat("Alpha Mask Threshold", &cfg.AlphaMaskThreshold, 0.01f, 0.0f, 1.0f))
                dirty = true;
        }
    }

    if (TimeGUI::CollapsingHeader("Biomes & Moisture"))
    {
        if (TimeGUI::Checkbox("Use 2-Axis Moisture Map", &cfg.UseMoistureBiomeMap))
            dirty = true;
        if (cfg.UseMoistureBiomeMap)
        {
            if (TimeGUI::DragFloat("Moisture Frequency", &cfg.MoistureFrequency, 0.0005f, 0.0005f, 0.25f))
                dirty = true;
            if (TimeGUI::DragInt("Moisture Octaves", &cfg.MoistureOctaves, 1.0f, 1, 6))
                dirty = true;
        }

        if (TimeGUI::Button("Add Biome"))
        {
            PCGBiomeDef bd;
            bd.Name = "Biome_" + TEString::FromInt(TECast<int32>(cfg.Biomes.Size()));
            cfg.Biomes.Add(bd);
            dirty = true;
        }
        for (size_t i = 0; i < cfg.Biomes.Size(); ++i)
        {
            TimeGUI::PushID(TECast<int32>(i) + 1000);
            PCGBiomeDef &b = cfg.Biomes[i];
            if (TimeGUI::InputText("Name", b.Name))
                dirty = true;
            if (TimeGUI::DragFloat("Min Elev", &b.MinNoise, 0.01f, 0.0f, 1.0f))
                dirty = true;
            if (TimeGUI::DragFloat("Max Elev", &b.MaxNoise, 0.01f, 0.0f, 1.0f))
                dirty = true;
            if (cfg.UseMoistureBiomeMap)
            {
                if (TimeGUI::DragFloat("Min Moist", &b.MinMoisture, 0.01f, 0.0f, 1.0f))
                    dirty = true;
                if (TimeGUI::DragFloat("Max Moist", &b.MaxMoisture, 0.01f, 0.0f, 1.0f))
                    dirty = true;
            }
            if (TimeGUI::DragInt("Cell Type", &b.CellType, 1.0f, 0, 16))
                dirty = true;
            if (TimeGUI::DragInt("Elevation", &b.Elevation, 1.0f, 0, 8))
                dirty = true;
            TEColor col(b.DebugColor.x, b.DebugColor.y, b.DebugColor.z, b.DebugColor.w);
            if (TimeGUI::ColorEdit4("Color", col))
            {
                b.DebugColor = TEVector4(col.r, col.g, col.b, col.a);
                dirty = true;
            }
            if (TimeGUI::Button("Remove Biome"))
            {
                cfg.Biomes.RemoveAt(i);
                dirty = true;
                TimeGUI::PopID();
                break;
            }
            TimeGUI::Separator();
            TimeGUI::PopID();
        }
    }

    if (TimeGUI::CollapsingHeader("Grid, Spine & Node Layout"))
    {
        if (TimeGUI::DragInt("Grid Width", &cfg.GridWidth, 1.0f, 4, 256))
            dirty = true;
        if (TimeGUI::DragInt("Grid Height", &cfg.GridHeight, 1.0f, 4, 256))
            dirty = true;
        if (TimeGUI::DragInt("Room / Node Count", &cfg.RoomCount, 1.0f, 2, 64))
            dirty = true;
        if (TimeGUI::DragFloat("Platform Density", &cfg.PlatformDensity, 0.02f, 0.0f, 1.0f))
            dirty = true;
        if (TimeGUI::Checkbox("Embed Linear Spine", &cfg.EmbedLinearSpine))
            dirty = true;
        if (TimeGUI::DragFloat("Branch Chance", &cfg.NodeLayout.BranchChance, 0.02f, 0.0f, 1.0f))
            dirty = true;
        if (TimeGUI::DragFloat("Path Width", &cfg.NodeLayout.PathWidth, 1.0f, 4.0f, 128.0f))
            dirty = true;
        if (TimeGUI::DragFloat("Corner Radius", &cfg.NodeLayout.SpineCornerRadius, 1.0f, 0.0f, 128.0f))
            dirty = true;
        TEArray<TEString> pModes = {"Linear", "Smooth", "Rounded"};
        int32 pm = TECast<int32>(cfg.NodeLayout.SpinePathMode);
        if (TimeGUI::Combo("Spine Path Mode", &pm, pModes))
        {
            cfg.NodeLayout.SpinePathMode = TECast<EPath2DMode>(pm);
            dirty = true;
        }
    }

    if (TimeGUI::CollapsingHeader("Shared ParamCollection & Modules"))
    {
        if (TimeGUI::InputText("ParamCollection Path", cfg.ParamCollectionPath))
            dirty = true;
        TimeGUI::InputText("New Module Path", ps.NewModulePath);
        if (TimeGUI::Button("Add Module") && !ps.NewModulePath.IsEmpty())
        {
            cfg.ModulePaths.Add(ps.NewModulePath);
            ps.NewModulePath = "";
            dirty = true;
        }
        for (size_t i = 0; i < cfg.ModulePaths.Size(); ++i)
        {
            TimeGUI::PushID(TECast<int32>(i) + 2000);
            TimeGUI::Text(cfg.ModulePaths[i]);
            if (TimeGUI::Button("Remove"))
            {
                cfg.ModulePaths.RemoveAt(i);
                dirty = true;
                TimeGUI::PopID();
                break;
            }
            TimeGUI::PopID();
        }
    }

    if (TimeGUI::CollapsingHeader("Regions (Circle / Rect / Segment)"))
    {
        if (TimeGUI::Button("Add Region"))
        {
            cfg.Regions.Add(PCGRegionDef{});
            dirty = true;
        }
        TEArray<TEString> shapes = {"Circle", "Rect", "Segment"};
        for (size_t i = 0; i < cfg.Regions.Size(); ++i)
        {
            TimeGUI::PushID(TECast<int32>(i) + 3000);
            PCGRegionDef &reg = cfg.Regions[i];
            if (TimeGUI::InputText("Name", reg.Name))
                dirty = true;
            int32 sh = TECast<int32>(reg.Shape);
            if (TimeGUI::Combo("Shape", &sh, shapes))
            {
                reg.Shape = TECast<EPCGRegionShape>(sh);
                dirty = true;
            }
            if (TimeGUI::DragFloat2("Center / Start", reg.Center, 2.0f, -2048.0f, 2048.0f))
                dirty = true;
            if (reg.Shape == EPCGRegionShape::Circle)
            {
                if (TimeGUI::DragFloat("Radius", &reg.Radius, 1.0f, 1.0f, 1024.0f))
                    dirty = true;
            }
            else if (reg.Shape == EPCGRegionShape::Rect)
            {
                if (TimeGUI::DragFloat2("Half Extents", reg.HalfExtents, 1.0f, 1.0f, 1024.0f))
                    dirty = true;
            }
            else
            {
                if (TimeGUI::DragFloat2("End Point", reg.EndPoint, 2.0f, -2048.0f, 2048.0f))
                    dirty = true;
                if (TimeGUI::DragFloat("Width", &reg.Width, 1.0f, 1.0f, 256.0f))
                    dirty = true;
            }
            if (TimeGUI::Checkbox("Exclude", &reg.Exclude))
                dirty = true;
            if (TimeGUI::Button("Remove Region"))
            {
                cfg.Regions.RemoveAt(i);
                dirty = true;
                TimeGUI::PopID();
                break;
            }
            TimeGUI::Separator();
            TimeGUI::PopID();
        }
    }

    if (TimeGUI::CollapsingHeader("Auto-Tile Rules"))
    {
        if (TimeGUI::Button("Add Rule"))
        {
            cfg.AutoTileRules.Add(PCGAutoTileRule{});
            dirty = true;
        }
        for (size_t i = 0; i < cfg.AutoTileRules.Size(); ++i)
        {
            TimeGUI::PushID(TECast<int32>(i) + 4000);
            PCGAutoTileRule &rule = cfg.AutoTileRules[i];
            if (TimeGUI::InputText("Rule Name", rule.Name))
                dirty = true;
            if (TimeGUI::InputText("Output Tag", rule.OutputTileTag))
                dirty = true;
            if (TimeGUI::DragInt("Target CellType", &rule.TargetCellType, 1.0f, 0, 16))
                dirty = true;
            int32 req = rule.RequiredMask;
            int32 forb = rule.ForbiddenMask;
            if (TimeGUI::DragInt("Required Mask", &req, 1.0f, 0, 255))
            {
                rule.RequiredMask = TECast<uint8>(req);
                dirty = true;
            }
            if (TimeGUI::DragInt("Forbidden Mask", &forb, 1.0f, 0, 255))
            {
                rule.ForbiddenMask = TECast<uint8>(forb);
                dirty = true;
            }
            if (TimeGUI::Button("Remove Rule"))
            {
                cfg.AutoTileRules.RemoveAt(i);
                dirty = true;
                TimeGUI::PopID();
                break;
            }
            TimeGUI::Separator();
            TimeGUI::PopID();
        }
    }

    if (dirty)
        ps.Asset.Execute();
}

static AssetEditorDescriptorComponent BuildPCGAssetEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "PCGAsset";
    cfg.Category = "PCG";
    cfg.Description = "Data-driven Procedural Content Generation asset (.teasset)";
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
    cfg.OnGetStatusMetricsFn = [](AssetEditorTabComponent &tab,
                                  DualViewTabState &) -> TEArray<TEPair<TEString, TEString>>
    {
        TEArray<TEPair<TEString, TEString>> out;
        TEMap<TEString, TERef<PCGTabState>> &map = GetPCGTabStates();
        if (TERef<PCGTabState> *found = map.Find(tab.AssetPath); found && *found)
        {
            const PCGTabState &ps = **found;
            out.Add(TEPair<TEString, TEString>("Mode", ps.Asset.GetConfig().ModeId));
            out.Add(TEPair<TEString, TEString>("Seed", TEString::Format("%u", ps.Asset.GetConfig().Seed)));
            out.Add(TEPair<TEString, TEString>("Points", TEString::FromInt(ps.Asset.GetPointCount())));
            out.Add(TEPair<TEString, TEString>("Paths", TEString::FromInt(ps.Asset.GetPathCount())));
            out.Add(TEPair<TEString, TEString>("Ms", TEString::FromFloat(ps.Asset.GetElapsedMs(), 2)));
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
        tmpl += "Category: Filter\n";
        tmpl += "Description: Reusable TScript PCG filter/topology rule module\n";
        tmpl += "---TSCRIPT---\n";
        tmpl += "// Reusable PCGModule TScript (bound directly to PCGAsset)\n";
        tmpl += "on_apply() {\n";
        tmpl += "    // Example: ExcludeCircle(0.0, 0.0, 48.0);\n";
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
