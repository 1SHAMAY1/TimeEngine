#include "PreRequisites.h"
#include "PCGPlugin.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "GameplayUtils.hpp"
#include "Log.h"
#include "Math/TEPath2D.hpp"
#include "Path2DComponent.hpp"
#include "PCGAsset.hpp"
#include "PCGEngine.hpp"
#include "PCGModuleAsset.hpp"
#include "PCGParamCollectionAsset.hpp"
#include "PCGUtils.hpp"
#include "Scene.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TilemapComponent.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Utils/TEFileSystem.hpp"
#include <math.h>

static AssetTypeDescriptor MakePCGAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "PCGAsset";
    desc.OwnerModule = "PCGPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<PCGAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Deterministic Procedural Content Generation Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<PCGAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<PCGAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<PCGAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<PCGAsset>();
        asset->GetConfig().Name = name.IsEmpty() ? "NewPCGAsset" : name;
        w.SetPayloadRef<PCGAsset>(h, asset);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakePCGModuleDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "PCGModule";
    desc.OwnerModule = "PCGPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<PCGModuleAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Reusable TScript PCG Module Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<PCGModuleAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<PCGModuleAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<PCGModuleAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<PCGModuleAsset>();
        asset->m_Name = name.IsEmpty() ? "NewPCGModule" : name;
        w.SetPayloadRef<PCGModuleAsset>(h, asset);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakePCGParamCollectionDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "PCGParamCollection";
    desc.OwnerModule = "PCGPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<PCGParamCollectionAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Shared Global PCG Parameters & Triggers (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<PCGParamCollectionAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<PCGParamCollectionAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<PCGParamCollectionAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<PCGParamCollectionAsset>();
        asset->SetName(name.IsEmpty() ? "NewPCGParamCollection" : name);
        w.SetPayloadRef<PCGParamCollectionAsset>(h, asset);
        return true;
    };
    return desc;
}

TE_DEFINE_PLUGIN(PCGPlugin)
TE_REGISTER_ASSET_TYPE(PCGAsset, MakePCGAssetDescriptor())
TE_REGISTER_ASSET_TYPE(PCGModule, MakePCGModuleDescriptor())
TE_REGISTER_ASSET_TYPE(PCGParamCollection, MakePCGParamCollectionDescriptor())

void PCGPlugin::OnLoad()
{
    TE_CORE_INFO("[PCGPlugin] Loaded v1.0.0 (Data-Driven Zero-Hardcoding Open-World, Path2D & TScript PCG)");
}

void PCGPlugin::OnUnload()
{
    PCGUtils::ClearCachedAssets();
    TE_CORE_INFO("[PCGPlugin] Unloaded");
}

// ============================================================================
// Automated Unit Tests
// ============================================================================

TE_TEST_CASE(PCG, Path2D_LinearSmoothRounded_ArcLengthAndClosestDistance)
{
    TEPath2D p;
    p.Name = "TestRoad";
    p.Mode = EPath2DMode::Linear;
    p.DefaultWidth = 10.0f;
    p.AddPoint(TEVector2(0.0f, 0.0f));
    p.AddPoint(TEVector2(100.0f, 0.0f));
    p.AddPoint(TEVector2(100.0f, 100.0f));

    // Optional arrays stay empty (zero allocation) when unused
    TE_CHECK(p.Widths.IsEmpty());
    TE_CHECK(p.Tags.IsEmpty());
    TE_CHECK(fabsf(p.GetTotalLength() - 200.0f) < 0.01f);

    const TEVector2 mid = p.EvaluateAtDistance(100.0f);
    TE_CHECK(fabsf(mid.x - 100.0f) < 0.1f && fabsf(mid.y) < 0.1f);
    TE_CHECK(fabsf(p.DistanceTo(TEVector2(50.0f, 20.0f)) - 20.0f) < 0.1f);

    TEArray<TEVector2> samples;
    p.SampleUniform(50.0f, samples);
    TE_CHECK(samples.Size() >= 4);

    // Smooth & Rounded preserve endpoints and stay finite
    p.Mode = EPath2DMode::Smooth;
    p.MarkDirty();
    TE_CHECK(p.GetTotalLength() > 140.0f);
    p.Mode = EPath2DMode::Rounded;
    p.CornerRadius = 20.0f;
    p.MarkDirty();
    TE_CHECK(p.GetTotalLength() > 140.0f && p.GetTotalLength() < 200.0f);

    // Pipe serialization round-trip (with optional widths & tags populated)
    p.SetWidth(0, 8.0f);
    p.SetWidth(2, 18.0f);
    p.SetTag(0, "Start");
    p.SetTag(2, "End");
    const TEString line = p.SerializeToLine();
    TEPath2D dst;
    TE_CHECK(dst.DeserializeFromLine(line));
    TE_CHECK_EQ(dst.Name, TEString("TestRoad"));
    TE_CHECK_EQ(dst.GetPointCount(), 3);
    TE_CHECK_EQ(dst.Mode, EPath2DMode::Rounded);
    TE_CHECK(fabsf(dst.GetWidth(2) - 18.0f) < 0.01f);
    TE_CHECK_EQ(dst.GetTag(0), TEString("Start"));
    TE_CHECK_EQ(dst.GetTag(2), TEString("End"));
}

TE_TEST_CASE(PCG, Determinism_SameSeedProducesIdenticalPointCloud)
{
    PCGAssetConfig cfg;
    cfg.Seed = 424242;
    cfg.ModeId = "Scatter";
    cfg.GeneratorMode = EPCGGeneratorMode::PoissonDisk;
    cfg.Spacing = 28.0f;
    cfg.TargetCount = 120;

    PCGExecutionResult r1, r2;
    PCGEngine::Execute(cfg, r1);
    PCGEngine::Execute(cfg, r2);

    TE_CHECK(r1.Points.GetCount() > 0);
    TE_CHECK(r1.Points.GetCount() == r2.Points.GetCount());
    TE_CHECK(r1.ElapsedMs >= 0.0);
    for (size_t i = 0; i < r1.Points.GetCount(); ++i)
    {
        TE_CHECK(fabsf(r1.Points.GetPoints()[i].Position.x - r2.Points.GetPoints()[i].Position.x) < 0.0001f);
        TE_CHECK(fabsf(r1.Points.GetPoints()[i].Position.y - r2.Points.GetPoints()[i].Position.y) < 0.0001f);
    }
}

TE_TEST_CASE(PCG, OpenWorld_DataDrivenTwoAxisBiomes_ZeroHardcodedCutoffs)
{
    PCGAssetConfig cfg;
    cfg.Seed = 9001;
    cfg.ModeId = "OpenWorldChunk";
    cfg.GridWidth = 32;
    cfg.GridHeight = 32;
    cfg.UseMoistureBiomeMap = true;
    cfg.NoiseFrequency = 0.015f;
    cfg.MoistureFrequency = 0.015f;

    // Neutral empty-biome fallback produces uniform ground (zero hardcoded water/land cutoffs)
    PCGExecutionResult neutral;
    PCGEngine::GenerateOpenWorldChunk(cfg, 0, 0, neutral);
    TE_CHECK(neutral.Grid.GetWidth() == 32);
    TE_CHECK(neutral.Grid.At(0, 0).CellType == 1 && neutral.Grid.At(0, 0).BiomeIndex == 0);

    // Data-driven 2-axis biomes produce diverse biome indices & grid-aware prop tags
    PCGBiomeDef water;
    water.Name = "Water";
    water.MinNoise = 0.0f;
    water.MaxNoise = 0.35f;
    water.CellType = 2;
    water.Elevation = 0;
    water.CellFlags = PCGCellFlag_Liquid;
    cfg.Biomes.Add(water);

    PCGBiomeDef dry;
    dry.Name = "Dryland";
    dry.MinNoise = 0.35f;
    dry.MaxNoise = 0.72f;
    dry.MinMoisture = 0.0f;
    dry.MaxMoisture = 0.5f;
    dry.CellType = 1;
    dry.Elevation = 1;
    dry.CellFlags = PCGCellFlag_Walkable;
    dry.PropTagPrefix = "Cactus";
    cfg.Biomes.Add(dry);

    PCGBiomeDef lush;
    lush.Name = "Forest";
    lush.MinNoise = 0.35f;
    lush.MaxNoise = 0.72f;
    lush.MinMoisture = 0.5f;
    lush.MaxMoisture = 1.0f;
    lush.CellType = 1;
    lush.Elevation = 1;
    lush.CellFlags = PCGCellFlag_Walkable;
    lush.PropTagPrefix = "Pine";
    cfg.Biomes.Add(lush);

    PCGBiomeDef ridge;
    ridge.Name = "Highland";
    ridge.MinNoise = 0.72f;
    ridge.MaxNoise = 1.0f;
    ridge.CellType = 1;
    ridge.Elevation = 2;
    ridge.CellFlags = PCGCellFlag_Walkable;
    cfg.Biomes.Add(ridge);

    PCGExecutionResult res;
    PCGEngine::Execute(cfg, res);
    TE_CHECK(res.Grid.GetWidth() == 32);

    // Zero scatter points may land on Liquid cells
    const float32 bw = cfg.BoundsMax.x - cfg.BoundsMin.x;
    const float32 bh = cfg.BoundsMax.y - cfg.BoundsMin.y;
    const auto &pts = res.Points.GetPoints();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        int32 gx = TECast<int32>(((pts[i].Position.x - cfg.BoundsMin.x) / bw) * 32.0f);
        int32 gy = TECast<int32>(((pts[i].Position.y - cfg.BoundsMin.y) / bh) * 32.0f);
        if (gx < 0)
            gx = 0;
        if (gx >= 32)
            gx = 31;
        if (gy < 0)
            gy = 0;
        if (gy >= 32)
            gy = 31;
        TE_CHECK((res.Grid.At(gx, gy).TagFlags & PCGCellFlag_Liquid) == 0u);
    }
}

TE_TEST_CASE(PCG, OpenWorld_ChunkBorderHalo_MatchesSeamlessAutoTileEdges)
{
    PCGAssetConfig cfg;
    cfg.Seed = 2026;
    cfg.ModeId = "OpenWorldChunk";
    cfg.GridWidth = 16;
    cfg.GridHeight = 16;
    cfg.BoundsMin = TEVector2(0.0f, 0.0f);
    cfg.BoundsMax = TEVector2(256.0f, 256.0f);
    cfg.NoiseFrequency = 0.012f;

    PCGBiomeDef low, high;
    low.Name = "Low";
    low.MinNoise = 0.0f;
    low.MaxNoise = 0.5f;
    low.Elevation = 1;
    low.CellType = 1;
    high.Name = "High";
    high.MinNoise = 0.5f;
    high.MaxNoise = 1.0f;
    high.Elevation = 2;
    high.CellType = 1;
    cfg.Biomes.Add(low);
    cfg.Biomes.Add(high);
    cfg.AutoTileRules = PCGGridLayer::CreateDefaultTopDownRules();

    PCGExecutionResult c0, c1, combined;
    PCGEngine::GenerateOpenWorldChunk(cfg, 0, 0, c0);
    PCGEngine::GenerateOpenWorldChunk(cfg, 1, 0, c1);

    PCGAssetConfig wide = cfg;
    wide.GridWidth = 32;
    wide.BoundsMax = TEVector2(512.0f, 256.0f);
    PCGEngine::GenerateOpenWorldChunk(wide, 0, 0, combined);

    // The seam column (x=15 of chunk 0 and x=0 of chunk 1) should agree with the combined 32x16 grid
    for (int32 y = 0; y < 16; ++y)
    {
        TE_CHECK_EQ(c0.Grid.At(15, y).Elevation, combined.Grid.At(15, y).Elevation);
        TE_CHECK_EQ(c1.Grid.At(0, y).Elevation, combined.Grid.At(16, y).Elevation);
        TE_CHECK_EQ(c0.Grid.At(15, y).NeighborMask, combined.Grid.At(15, y).NeighborMask);
        TE_CHECK_EQ(c1.Grid.At(0, y).NeighborMask, combined.Grid.At(16, y).NeighborMask);
    }
}

TE_TEST_CASE(PCG, LinearLevel_DataDrivenRolesAndPathSpine)
{
    PCGAssetConfig cfg;
    cfg.Seed = 777;
    cfg.ModeId = "LinearLevel";
    cfg.RoomCount = 5;
    cfg.NodeLayout.RoleSequence = {"Entry", "Camp", "Shrine", "Sanctum"};
    cfg.NodeLayout.BranchChance = 0.75f;
    cfg.NodeLayout.SpinePathMode = EPath2DMode::Rounded;

    PCGExecutionResult res;
    PCGEngine::Execute(cfg, res);

    TE_CHECK(res.Rooms.Size() >= 5);
    TE_CHECK_EQ(res.Rooms[0].Role, TEString("Entry"));
    TE_CHECK_EQ(res.Rooms[4].Role, TEString("Sanctum"));
    TE_CHECK(res.Paths.Size() >= 1);
    TE_CHECK(res.Paths[0].GetTotalLength() > 0.0f);
}

TE_TEST_CASE(PCG, OpenWorld_Path2DSpine_CarvesWalkableRoadsAndExcludesProps)
{
    PCGAssetConfig cfg;
    cfg.Seed = 1337;
    cfg.ModeId = "OpenWorldWithSpine";
    cfg.GridWidth = 48;
    cfg.GridHeight = 48;
    cfg.RoomCount = 4;
    cfg.NodeLayout.RoleSequence = {"Entry", "Village", "Shrine", "Sanctum"};
    cfg.NodeLayout.PathWidth = 28.0f;

    PCGExecutionResult res;
    PCGEngine::Execute(cfg, res);

    TE_CHECK(res.Rooms.Size() == 4);
    TE_CHECK(res.Paths.Size() >= 1);

    int32 roadCells = 0;
    int32 poiCells = 0;
    const auto &cells = res.Grid.GetCells();
    for (size_t i = 0; i < cells.Size(); ++i)
    {
        if (cells[i].TagFlags & PCGCellFlag_Road)
            ++roadCells;
        if (cells[i].TagFlags & PCGCellFlag_POI)
            ++poiCells;
    }
    TE_CHECK(roadCells > 0);
    TE_CHECK(poiCells > 0);

    // No scattered prop should sit inside the spine road corridor
    const auto &pts = res.Points.GetPoints();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        TE_CHECK(res.Paths[0].DistanceTo(pts[i].Position) >= cfg.NodeLayout.PathWidth * 0.5f - 0.5f);
    }
}

TE_TEST_CASE(PCG, Regions_CircleRectSegmentAndPath_FilterPointsDeterministically)
{
    PCGAssetConfig cfg;
    cfg.Seed = 321;
    cfg.BoundsMin = TEVector2(-100.0f, -100.0f);
    cfg.BoundsMax = TEVector2(100.0f, 100.0f);
    cfg.Spacing = 20.0f;

    PCGPointData pts;
    PCGEngine::GenerateGrid(cfg, pts);
    const size_t initial = pts.GetCount();
    TE_CHECK(initial > 20);

    PCGRegionDef rect;
    rect.Shape = EPCGRegionShape::Rect;
    rect.Center = TEVector2(0.0f, 0.0f);
    rect.HalfExtents = TEVector2(30.0f, 30.0f);
    rect.Exclude = true;
    PCGEngine::ExcludeRegion(pts, rect);
    TE_CHECK(pts.GetCount() < initial);

    PCGRegionDef seg;
    seg.Shape = EPCGRegionShape::Segment;
    seg.Center = TEVector2(-100.0f, 60.0f);
    seg.EndPoint = TEVector2(100.0f, 60.0f);
    seg.Width = 24.0f;
    seg.Exclude = true;
    const size_t beforeSeg = pts.GetCount();
    PCGEngine::ExcludeRegion(pts, seg);
    TE_CHECK(pts.GetCount() < beforeSeg);

    TEPath2D path;
    path.DefaultWidth = 20.0f;
    path.AddPoint(TEVector2(-100.0f, -60.0f));
    path.AddPoint(TEVector2(100.0f, -60.0f));
    const size_t beforePath = pts.GetCount();
    PCGEngine::ExcludeAlongPath(pts, path, 2.0f);
    TE_CHECK(pts.GetCount() < beforePath);
}

TE_TEST_CASE(PCG, AutoTileAndSideScroller_WithExplicitRules)
{
    PCGAssetConfig cfg;
    cfg.Seed = 5150;
    cfg.ModeId = "SideScroller";
    cfg.GridWidth = 32;
    cfg.GridHeight = 20;
    cfg.PlatformDensity = 0.6f;
    cfg.AutoTileRules = PCGGridLayer::CreateDefaultSideScrollerRules();

    PCGExecutionResult res;
    PCGEngine::Execute(cfg, res);

    int32 walkableCount = 0;
    const TEArray<PCGCell> &cells = res.Grid.GetCells();
    for (size_t i = 0; i < cells.Size(); ++i)
    {
        if (cells[i].TagFlags & PCGCellFlag_Walkable)
            ++walkableCount;
    }
    TE_CHECK(walkableCount > 0);
}

TE_TEST_CASE(PCG, Serialization_FullConfigRoundTrip)
{
    const TEString path = "Artifacts/Intermediate/Test_PCGFullRoundTrip.teasset";
    PCGAssetConfig src;
    src.Name = "RoundTripTest";
    src.ModeId = "OpenWorldWithSpine";
    src.GeneratorMode = EPCGGeneratorMode::Grid;
    src.QualityTier = EPCGQualityTier::High;
    src.Seed = 987654;
    src.ChunkX = 2;
    src.ChunkY = -3;
    src.BoundsMin = TEVector2(-512.0f, -256.0f);
    src.BoundsMax = TEVector2(512.0f, 256.0f);
    src.Spacing = 44.0f;
    src.Jitter = 0.35f;
    src.TargetCount = 320;
    src.NoiseFrequency = 0.01125f;
    src.NoiseOctaves = 4;
    src.NoiseThreshold = 0.25f;
    src.UseMoistureBiomeMap = true;
    src.MoistureFrequency = 0.0075f;
    src.MoistureOctaves = 3;
    src.GridWidth = 48;
    src.GridHeight = 32;
    src.RoomCount = 6;
    src.PlatformDensity = 0.65f;
    src.EmbedLinearSpine = true;
    src.FilterPointsByGrid = false;
    src.UseNoiseTextureMask = true;
    src.AlphaMaskTexturePath = "Textures/TestMask.png";
    src.AlphaMaskThreshold = 0.42f;
    src.ParamCollectionPath = "_Shared/ParamCollections/PCG_WorldParams.teasset";
    src.ModulePaths.Add("_Shared/Modules/Mod_SpawnClearing.teasset");
    src.NodeLayout.RoleSequence = {"Entry", "Hub", "Boss"};
    src.NodeLayout.BranchChance = 0.4f;
    src.NodeLayout.SpinePathMode = EPath2DMode::Smooth;
    src.NodeLayout.PathWidth = 30.0f;

    PCGParamEntry pi;
    pi.Name = "MaxProps";
    pi.Type = EPCGParamType::Int;
    pi.IntValue = 42;
    src.Params.Add(pi);

    PCGBiomeDef bd;
    bd.Name = "Meadow";
    bd.MinNoise = 0.3f;
    bd.MaxNoise = 0.7f;
    bd.MinMoisture = 0.2f;
    bd.MaxMoisture = 0.8f;
    bd.CellType = 1;
    bd.Elevation = 1;
    bd.PropTagPrefix = "Flower";
    src.Biomes.Add(bd);

    PCGRegionDef reg;
    reg.Name = "RoadSeg";
    reg.Shape = EPCGRegionShape::Segment;
    reg.Center = TEVector2(-10.0f, -20.0f);
    reg.EndPoint = TEVector2(30.0f, 40.0f);
    reg.Width = 18.0f;
    src.Regions.Add(reg);

    src.AutoTileRules = PCGGridLayer::CreateDefaultTopDownRules();
    TEPath2D inp;
    inp.Name = "Highway";
    inp.Mode = EPath2DMode::Rounded;
    inp.AddPointWithWidth(TEVector2(-100.0f, 0.0f), 20.0f);
    inp.AddPointWithWidth(TEVector2(100.0f, 0.0f), 24.0f);
    src.InputPaths.Add(inp);
    src.TScriptCode = "on_generate() {\n    AddPoint(10.0, 20.0, 1.0, 0.0, \"Tag\");\n}\n";

    TE_CHECK(PCGEngine::SaveAssetToFile(src, path));

    PCGAssetConfig dst;
    TE_CHECK(PCGEngine::LoadAssetFromFile(path, dst));
    TE_CHECK_EQ(dst.Name, src.Name);
    TE_CHECK_EQ(dst.ChunkX, 2);
    TE_CHECK_EQ(dst.ChunkY, -3);
    TE_CHECK(fabsf(dst.BoundsMin.x + 512.0f) < 0.01f);
    TE_CHECK(fabsf(dst.Jitter - 0.35f) < 0.001f);
    TE_CHECK(dst.UseMoistureBiomeMap);
    TE_CHECK(dst.EmbedLinearSpine);
    TE_CHECK(!dst.FilterPointsByGrid);
    TE_CHECK(dst.UseNoiseTextureMask);
    TE_CHECK_EQ(dst.AlphaMaskTexturePath, TEString("Textures/TestMask.png"));
    TE_CHECK_EQ(dst.ModulePaths.Size(), 1u);
    TE_CHECK_EQ(dst.NodeLayout.RoleSequence.Size(), 3u);
    TE_CHECK_EQ(dst.NodeLayout.SpinePathMode, EPath2DMode::Smooth);
    TE_CHECK_EQ(dst.Params.Size(), 1u);
    TE_CHECK_EQ(dst.Params[0].Type, EPCGParamType::Int);
    TE_CHECK_EQ(dst.Params[0].IntValue, 42);
    TE_CHECK_EQ(dst.Biomes.Size(), 1u);
    TE_CHECK_EQ(dst.Biomes[0].PropTagPrefix, TEString("Flower"));
    TE_CHECK_EQ(dst.Regions.Size(), 1u);
    TE_CHECK_EQ(dst.Regions[0].Shape, EPCGRegionShape::Segment);
    TE_CHECK_EQ(dst.AutoTileRules.Size(), src.AutoTileRules.Size());
    TE_CHECK_EQ(dst.InputPaths.Size(), 1u);
    TE_CHECK_EQ(dst.InputPaths[0].Name, TEString("Highway"));
    TE_CHECK(dst.TScriptCode.Find("AddPoint") != TEString::npos);

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(PCG, Pipeline_ParamCollectionModuleAndTScriptExecution)
{
    const TEString colPath = "Artifacts/Intermediate/Test_PipeParams.teasset";
    const TEString modPath = "Artifacts/Intermediate/Test_PipeMod.teasset";
    const TEString assetPath = "Artifacts/Intermediate/Test_PipeAsset.teasset";

    PCGParamCollection col;
    col.Name = "PipeParams";
    col.Params.SetInt("BonusCount", 3);
    TE_CHECK(col.SaveToFile(colPath));

    PCGModuleAsset mod;
    mod.m_Name = "PipeMod";
    mod.m_Category = "Scatter";
    mod.m_TScriptCode = "on_apply() {\n    AddPoint(1.0, 2.0, 1.0, 0.0, \"FromMod\");\n}\n";
    TE_CHECK(mod.SaveToFile(modPath));

    PCGAsset asset;
    asset.GetConfig().Name = "PipeAsset";
    asset.GetConfig().ModeId = "Scatter";
    asset.GetConfig().TargetCount = 0;
    asset.GetConfig().ParamCollectionPath = colPath;
    asset.GetConfig().ModulePaths.Add(modPath);
    asset.GetConfig().TScriptCode = "on_generate() {\n    var c = GetParamInt(\"BonusCount\", 0);\n"
                                    "    if (c == 3) { AddPoint(10.0, 20.0, 1.0, 0.0, \"FromScript\"); }\n}\n";
    TE_CHECK(asset.SaveToFile(assetPath));

    PCGAsset loaded;
    TE_CHECK(loaded.LoadFromFile(assetPath));
    loaded.Execute();
    TE_CHECK_EQ(loaded.GetPointCount(), 2);

    TEFileSystem::Remove(colPath);
    TEFileSystem::Remove(modPath);
    TEFileSystem::Remove(assetPath);
}

TE_TEST_CASE(PCG, GameplayUtils_GetComponentAndObjectRefDispatch)
{
    auto scene = CreateRef<Scene>("PCGDispatchTest");
    Entity e = GameplayUtils::SpawnEntity(*scene, "TestMap", TEVector2(1.0f, 2.0f));
    TE_CHECK(GameplayUtils::EntityExists(*scene, e.GetID()));
    TE_CHECK(GameplayUtils::AddComponentByName(*scene, e.GetID(), "TilemapComponent"));
    TE_CHECK(GameplayUtils::AddComponentByName(*scene, e.GetID(), "Path2DComponent"));
    TE_CHECK(GameplayUtils::HasComponent(*scene, e.GetID(), "TilemapComponent"));

    const TScriptValue tmRef = GameplayUtils::GetComponent(*scene, e.GetID(), "TilemapComponent");
    TE_CHECK_EQ(GameplayUtils::GetComponentTypeName(tmRef), TEString("TilemapComponent"));
    TE_CHECK(GameplayUtils::IsComponentType(tmRef, "TilemapComponent"));

    // Run TScript calling component-specific TE_FUNCTIONs directly on typed ObjectRefs
    const TEString scriptSrc = "on_ready() {\n"
                               "    var e = GameplayUtils.FindEntity(scene, \"TestMap\");\n"
                               "    var tm = GameplayUtils.GetComponent(scene, e.id, \"TilemapComponent\");\n"
                               "    tm.SetTileOnLayer(0, 2, 3, 1, false, false, 0);\n"
                               "    var p = GameplayUtils.GetComponent(scene, e.id, \"Path2DComponent\");\n"
                               "    p.AddPoint(0.0, 0.0);\n"
                               "    p.AddPoint(50.0, 0.0);\n"
                               "}\n";
    TScriptAsset scriptAsset(scriptSrc);
    TE_CHECK(scriptAsset.ASTValid);
    auto inst = CreateScope<TScriptInstance>();
    inst->LoadFromAsset(scriptAsset);
    inst->Interpreter.BindEntity(0, scene);
    inst->DispatchReady();

    auto *tm = scene->GetEntityManager().GetComponent<TilemapComponent>(e.GetID());
    TE_CHECK(tm != nullptr);
    TE_CHECK_EQ(tm->GetTileIDOnLayer(0, 2, 3), 1);

    auto *pc = scene->GetEntityManager().GetComponent<Path2DComponent>(e.GetID());
    TE_CHECK(pc != nullptr);
    TE_CHECK_EQ(pc->GetPointCount(), 2);
    TE_CHECK(fabsf(pc->GetTotalLength() - 50.0f) < 0.01f);

    TE_CHECK(GameplayUtils::RemoveComponent(*scene, e.GetID(), "Path2DComponent"));
    TE_CHECK(!GameplayUtils::HasComponent(*scene, e.GetID(), "Path2DComponent"));
}

TE_TEST_CASE(PCG, PCGUtils_EvaluateAsset_ReturnsTypedObjectRef)
{
    const TEString path = "Artifacts/Intermediate/Test_PCGObjRef.teasset";
    PCGAsset src;
    src.GetConfig().Name = "ObjRefPCG";
    src.GetConfig().ModeId = "Scatter";
    src.GetConfig().TargetCount = 12;
    src.GetConfig().Spacing = 20.0f;
    TE_CHECK(src.SaveToFile(path));

    const TScriptValue ref = PCGUtils::EvaluateAsset(path, 555);
    TE_CHECK(ref.type == EScriptValueType::ObjectRef);
    TE_CHECK_EQ(GameplayUtils::GetComponentTypeName(ref), TEString("PCGAsset"));

    PCGUtils::ReleaseAsset(ref);
    TEFileSystem::Remove(path);
}

TE_TEST_CASE(PCG, Scalability_PotatoTierCapsMaxPointsAndGrid)
{
    PCGAssetConfig cfg;
    cfg.Seed = 12345;
    cfg.ModeId = "Scatter";
    cfg.GeneratorMode = EPCGGeneratorMode::RandomScatter;
    cfg.QualityTier = EPCGQualityTier::Low;
    cfg.TargetCount = 5000;
    cfg.NoiseThreshold = 0.0f;

    PCGExecutionResult res;
    PCGEngine::Execute(cfg, res);
    TE_CHECK(res.Points.GetCount() <= 512);
}

TE_TEST_CASE(PCG, ParamCollection_TypedRoundTripAndTriggers)
{
    const TEString path = "Artifacts/Intermediate/Test_PCGParams.teasset";
    PCGParamCollection src;
    src.Name = "PCG_TestTyped";
    src.Params.SetFloat("BiomeMoisture", 0.72f);
    src.Params.SetInt("GlobalSeed", 9001);
    src.Params.SetBool("EnableCliffs", true);
    src.Params.SetString("BiomeName", "Alpine");
    src.Params.SetVec2("ChunkOffset", TEVector2(16.0f, -32.0f));
    src.Triggers.Add("OnRegenerateWorld");

    TE_CHECK(src.SaveToFile(path));

    PCGParamCollection dst;
    TE_CHECK(dst.LoadFromFile(path));
    TE_CHECK_EQ(dst.Name, TEString("PCG_TestTyped"));
    TE_CHECK(fabsf(dst.Params.GetFloat("BiomeMoisture", 0.0f) - 0.72f) < 0.001f);
    TE_CHECK_EQ(dst.Params.GetInt("GlobalSeed", 0), 9001);
    TE_CHECK(dst.Params.GetBool("EnableCliffs", false));
    TE_CHECK_EQ(dst.Params.GetString("BiomeName", ""), TEString("Alpine"));
    TE_CHECK(fabsf(dst.Params.GetVec2("ChunkOffset").x - 16.0f) < 0.001f);
    TE_CHECK(fabsf(dst.Params.GetVec2("ChunkOffset").y + 32.0f) < 0.001f);
    TE_CHECK_EQ(dst.Triggers.Size(), 1u);
    TE_CHECK_EQ(dst.Triggers[0], TEString("OnRegenerateWorld"));

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(PCG, AssetPack_AllSampleShowcaseAssetsLoadAndExecute)
{
    const char *kAssets[] = {
        "Samples/SampleShowcase/TScript/Assets/PCG/OpenWorld/PCG_OpenWorld_Biomes.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/OpenWorld/PCG_OpenWorld_WithPathSpine.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/OpenWorld/PCG_OpenWorld_CliffsAndStairs.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/OpenWorld/PCG_OpenWorld_IslandMask.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/Dungeons/PCG_Dungeon_LinearChain.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/Dungeons/PCG_Dungeon_BranchingRuins.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/Dungeons/PCG_Dungeon_TreasureBranch.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/SideScroller/PCG_SideScroller_Caverns.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/SideScroller/PCG_SideScroller_VerticalShaft.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/SideScroller/PCG_SideScroller_StarterStage.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/Scatter/PCG_Scatter_PoissonForest.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/Scatter/PCG_Scatter_GridOrchard.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/Scatter/PCG_Scatter_DebrisClearing.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/Scatter/PCG_Scatter_RoadsideProps.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/CustomTScript/PCG_Script_SpiralRuins.teasset",
        "Samples/SampleShowcase/TScript/Assets/PCG/CustomTScript/PCG_Script_MultiPassTerrain.teasset",
    };

    if (!TEFileSystem::Exists(kAssets[0]))
        return;

    for (size_t i = 0; i < sizeof(kAssets) / sizeof(kAssets[0]); ++i)
    {
        PCGAsset a;
        TE_CHECK(a.LoadFromFile(kAssets[i]));
        a.Execute();
        const bool hasOutput =
            (a.GetPointCount() > 0) || (a.GetGridWidth() > 0) || (a.GetRoomCount() > 0) || (a.GetPathCount() > 0);
        if (!hasOutput)
            TE_CORE_WARN("[PCGPlugin] SampleShowcase asset produced empty output: '{0}' (pts={1}, grid={2}x{3}, "
                         "rooms={4}, paths={5})",
                         kAssets[i], a.GetPointCount(), a.GetGridWidth(), a.GetGridHeight(), a.GetRoomCount(),
                         a.GetPathCount());
        TE_CHECK(hasOutput);
    }
}
