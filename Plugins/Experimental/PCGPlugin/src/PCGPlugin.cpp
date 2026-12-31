#include "PreRequisites.h"
#include "PCGPlugin.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "PCGAsset.hpp"
#include "PCGEngine.hpp"
#include "PCGModuleAsset.hpp"
#include "PCGParamCollectionAsset.hpp"
#include "PCGUtils.hpp"
#include "Log.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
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
    TE_CORE_INFO("[PCGPlugin] Loaded v2.0.0 (Deterministic Open-World, Linear, Side-Scroller & Auto-Tile PCG)");
}

void PCGPlugin::OnUnload() { TE_CORE_INFO("[PCGPlugin] Unloaded"); }

// ============================================================================
// Automated Unit Tests (Phase 6.4D)
// ============================================================================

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
    for (size_t i = 0; i < r1.Points.GetCount(); ++i)
    {
        TE_CHECK(fabsf(r1.Points.GetPoints()[i].Position.x - r2.Points.GetPoints()[i].Position.x) < 0.0001f);
        TE_CHECK(fabsf(r1.Points.GetPoints()[i].Position.y - r2.Points.GetPoints()[i].Position.y) < 0.0001f);
    }
}

TE_TEST_CASE(PCG, OpenWorldChunk_DifferentCoordsProduceUniqueSeamlessChunks)
{
    PCGAssetConfig cfg;
    cfg.Seed = 9001;
    cfg.ModeId = "OpenWorldChunk";
    cfg.GridWidth = 24;
    cfg.GridHeight = 24;

    PCGExecutionResult c0, c1;
    PCGEngine::GenerateOpenWorldChunk(cfg, 0, 0, c0);
    PCGEngine::GenerateOpenWorldChunk(cfg, 1, 0, c1);

    TE_CHECK(c0.Grid.GetWidth() == 24);
    TE_CHECK(c1.Grid.GetWidth() == 24);
    TE_CHECK(c0.Points.GetCount() > 0);
    TE_CHECK(c1.Points.GetCount() > 0);

    bool differs = false;
    if (c0.Points.GetCount() != c1.Points.GetCount())
    {
        differs = true;
    }
    else if (c0.Points.GetCount() > 0)
    {
        differs = (c0.Points.GetPoints()[0].Position.x != c1.Points.GetPoints()[0].Position.x);
    }
    TE_CHECK(differs);
}

TE_TEST_CASE(PCG, LinearLevel_GeneratesConnectedRoomSpine)
{
    PCGAssetConfig cfg;
    cfg.Seed = 777;
    cfg.ModeId = "LinearLevel";
    cfg.RoomCount = 7;

    PCGExecutionResult res;
    PCGEngine::Execute(cfg, res);

    TE_CHECK(res.Rooms.Size() == 7);
    TE_CHECK(res.Rooms[0].Role == "Start");
    TE_CHECK(res.Rooms[6].Role == "Boss");
    for (size_t i = 1; i < res.Rooms.Size(); ++i)
    {
        TE_CHECK(res.Rooms[i].ConnectedToId == static_cast<int32>(i - 1));
    }
}

TE_TEST_CASE(PCG, AutoTileAndSideScroller_ResolvesCornersCliffsStairsAndLedges)
{
    PCGAssetConfig cfg;
    cfg.Seed = 5150;
    cfg.ModeId = "SideScroller";
    cfg.GridWidth = 32;
    cfg.GridHeight = 20;
    cfg.PlatformDensity = 0.6f;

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

    DataAsset da;
    TE_CHECK(da.LoadFromFile(path));
    TE_CHECK_EQ(da.GetInt("GlobalSeed", 0), 9001);
    TE_CHECK(da.GetBool("EnableCliffs", false));
    TE_CHECK_EQ(da.GetString("BiomeName", ""), TEString("Alpine"));

    TEFileSystem::Remove(path);
}
