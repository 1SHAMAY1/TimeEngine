#include "PreRequisites.h"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "TilemapComponent.hpp"
#include "TileSetAsset.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(TilemapSystem, Tilemap_MultiLayerAndTilePlacement)
{
    TilemapComponent tm;
    tm.Resize(10, 10);
    TE_CHECK_EQ(tm.GetLayerCount(), 1u);

    // Layer 0 (Default)
    tm.SetTile(2, 3, 42, true, false);
    TileData t = tm.GetTile(2, 3);
    TE_CHECK_EQ(t.TileID, 42);
    TE_CHECK(t.FlipH);
    TE_CHECK(!t.FlipV);

    // Add Foreground Layer
    int fgIndex = tm.AddLayer("Foreground", 1, false);
    TE_CHECK_EQ(fgIndex, 1);
    TE_CHECK_EQ(tm.GetLayerCount(), 2u);

    tm.SetTileOnLayer(1, 2, 3, 99);
    TE_CHECK_EQ(tm.GetTileOnLayer(1, 2, 3).TileID, 99);
    TE_CHECK_EQ(tm.GetTileOnLayer(0, 2, 3).TileID, 42); // Layer 0 unaffected
}

TE_TEST_CASE(TilemapSystem, Tilemap_FillRectAndFloodFill)
{
    TilemapComponent tm;
    tm.Resize(8, 8);

    // 1. FillRect
    tm.FillRect(0, 1, 1, 3, 3, 5);
    for (int y = 1; y <= 3; ++y)
    {
        for (int x = 1; x <= 3; ++x)
        {
            TE_CHECK_EQ(tm.GetTile(x, y).TileID, 5);
        }
    }
    TE_CHECK_EQ(tm.GetTile(0, 0).TileID, -1);

    // 2. FloodFill interior region with new tile ID 7
    tm.FloodFill(0, 2, 2, 7);
    for (int y = 1; y <= 3; ++y)
    {
        for (int x = 1; x <= 3; ++x)
        {
            TE_CHECK_EQ(tm.GetTile(x, y).TileID, 7);
        }
    }
    TE_CHECK_EQ(tm.GetTile(0, 0).TileID, -1);
}

TE_TEST_CASE(TilemapSystem, Tilemap_WangAutotileBitmaskSolver)
{
    // Test Wang 8-Neighbor Bitmask Calculation
    // Cardinal N, E, S, W: 1 + 4 + 16 + 64 = 85 (0x55)
    uint8_t cardinalOnly = TileSetAsset::CalculateWangBitmask(true, false, true, false, true, false, true, false);
    TE_CHECK_EQ(cardinalOnly, static_cast<uint8_t>(85));

    // Fully enclosed center tile (all 8 neighbors):
    // 1 + 2 + 4 + 8 + 16 + 32 + 64 + 128 = 255
    uint8_t fullEnclosed = TileSetAsset::CalculateWangBitmask(true, true, true, true, true, true, true, true);
    TE_CHECK_EQ(fullEnclosed, static_cast<uint8_t>(255));

    // Corner constraints (NE active only if N and E are active)
    // N=true, E=false, NE=true -> bitmask should ignore NE corner
    uint8_t invalidNE = TileSetAsset::CalculateWangBitmask(true, true, false, false, false, false, false, false);
    TE_CHECK_EQ(invalidNE, static_cast<uint8_t>(1)); // Only N bit 0 set

    // Setup TileSet Terrain Rule
    TileSetAsset tileSet;
    TerrainAutotileRule rule;
    rule.TerrainID = 1;
    rule.BitmaskToTileMap[255] = 100; // Center tile
    rule.BitmaskToTileMap[85] = 101;  // Cardinal cross
    tileSet.RegisterTerrainRule(rule);

    TE_CHECK_EQ(tileSet.ResolveAutotileID(1, 255), 100);
    TE_CHECK_EQ(tileSet.ResolveAutotileID(1, 85), 101);
}

TE_TEST_CASE(TilemapSystem, Tilemap_ResizePreservesTilesAndRotation)
{
    TilemapComponent tm;
    tm.Resize(6, 6);
    tm.SetTile(2, 3, 15, true, false, 3);
    tm.SetTile(5, 5, 20);

    // Grow: existing tiles must remain intact
    tm.Resize(10, 10);
    TileData grown = tm.GetTile(2, 3);
    TE_CHECK_EQ(grown.TileID, 15);
    TE_CHECK(grown.FlipH);
    TE_CHECK_EQ(grown.RotationSteps, 3);
    TE_CHECK_EQ(tm.GetTile(5, 5).TileID, 20);

    // Shrink: in-bounds tiles remain intact, out-of-bounds discarded
    tm.Resize(4, 4);
    TE_CHECK_EQ(tm.GetTile(2, 3).TileID, 15);
    TE_CHECK_EQ(tm.GetTile(5, 5).TileID, -1);
}

TE_TEST_CASE(TilemapSystem, Tilemap_StampPropAndLayerOrdering)
{
    TileSetAsset tileSet;
    TilePropEntry prop;
    prop.PropID = 7;
    prop.Name = "Tree";
    prop.Cells.Add({0, 0, 10});
    prop.Cells.Add({1, 0, 11});
    prop.Cells.Add({0, 1, 12});
    tileSet.AddProp(prop);

    TilemapComponent tm;
    tm.Resize(8, 8);
    tm.StampProp(0, 3, 2, 7, &tileSet);
    TE_CHECK_EQ(tm.GetTile(3, 2).TileID, 10);
    TE_CHECK_EQ(tm.GetTile(4, 2).TileID, 11);
    TE_CHECK_EQ(tm.GetTile(3, 3).TileID, 12);

    tm.AddLayer("Mid", 1, false);
    tm.AddLayer("Top", 2, false);
    tm.MoveLayer(2, 0);
    TE_CHECK_EQ(tm.GetLayer(0)->Name, TEString("Top"));
}

TE_TEST_CASE(TilemapSystem, Tilemap_TerrainAwareAutotileAndErase)
{
    TileSetAsset tileSet;
    TerrainAutotileRule rule;
    rule.TerrainID = 1;
    rule.BitmaskToTileMap[0] = 50;  // Isolated
    rule.BitmaskToTileMap[4] = 51;  // E neighbor
    rule.BitmaskToTileMap[64] = 52; // W neighbor
    tileSet.RegisterTerrainRule(rule);

    TilemapComponent tm;
    tm.Resize(8, 8);
    // Place an unrelated non-terrain tile next to the paint position
    tm.SetTile(1, 2, 999);
    tm.PaintAutotile(0, 2, 2, 1, &tileSet);
    // Should ignore unrelated tile 999 and stay isolated (bitmask 0 -> 50)
    TE_CHECK_EQ(tm.GetTile(2, 2).TileID, 50);

    // Paint adjacent terrain tile to the east
    tm.PaintAutotile(0, 3, 2, 1, &tileSet);
    TE_CHECK_EQ(tm.GetTile(2, 2).TileID, 51);
    TE_CHECK_EQ(tm.GetTile(3, 2).TileID, 52);

    // Erase east tile -> west tile returns to isolated (50)
    tm.EraseAutotile(0, 3, 2, 1, &tileSet);
    TE_CHECK_EQ(tm.GetTile(3, 2).TileID, -1);
    TE_CHECK_EQ(tm.GetTile(2, 2).TileID, 50);
}

TE_TEST_CASE(TilemapSystem, Tilemap_PipeSeparatedLayerSerialization)
{
    TilemapComponent src;
    src.Resize(12, 8);
    src.GetLayer(0)->Name = "Ground";
    src.GetLayer(0)->ZIndex = -1;
    src.GetLayer(0)->Opacity = 0.85f;
    src.GetLayer(0)->bIsVisible = true;
    src.GetLayer(0)->bIsCollidable = true;

    // Populate > 32 tiles to verify multi-line chunking
    for (int x = 0; x < 12; ++x)
    {
        for (int y = 0; y < 3; ++y)
        {
            src.SetTileOnLayer(0, x, y, x + y * 12);
        }
    }
    // Tile with flip + rotation flags
    src.SetTileOnLayer(0, 5, 6, 77, true, true, 3);

    int fgIdx = src.AddLayer("Foreground", 5, false);
    src.GetLayer(static_cast<size_t>(fgIdx))->Opacity = 0.5f;
    src.GetLayer(static_cast<size_t>(fgIdx))->bIsVisible = false;
    src.SetTileOnLayer(static_cast<size_t>(fgIdx), 2, 4, 99, false, true, 1);

    // Empty layer must also round-trip
    src.AddLayer("EmptyOverlay", 10, false);

    TEArray<TEString> lines;
    src.SerializeLayersToLines(lines);
    TE_CHECK(lines.Num() >= 5u);

    TilemapComponent dst;
    dst.Resize(12, 8);
    dst.ClearLayers();
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TE_CHECK(dst.DeserializeLayerLine(lines[i]));
    }

    TE_CHECK_EQ(dst.GetLayerCount(), 3u);
    TE_CHECK_EQ(dst.GetLayer(0)->Name, TEString("Ground"));
    TE_CHECK_EQ(dst.GetLayer(0)->ZIndex, -1);
    TE_CHECK(dst.GetLayer(0)->Opacity > 0.84f && dst.GetLayer(0)->Opacity < 0.86f);
    TE_CHECK(dst.GetLayer(0)->bIsVisible);
    TE_CHECK(dst.GetLayer(0)->bIsCollidable);

    for (int x = 0; x < 12; ++x)
    {
        for (int y = 0; y < 3; ++y)
        {
            TileData td = dst.GetTileOnLayer(0, x, y);
            TE_CHECK_EQ(td.TileID, x + y * 12);
            TE_CHECK(!td.FlipH);
            TE_CHECK(!td.FlipV);
            TE_CHECK_EQ(td.RotationSteps, 0);
        }
    }

    TileData special = dst.GetTileOnLayer(0, 5, 6);
    TE_CHECK_EQ(special.TileID, 77);
    TE_CHECK(special.FlipH);
    TE_CHECK(special.FlipV);
    TE_CHECK_EQ(special.RotationSteps, 3);
    TE_CHECK_EQ(dst.GetTileOnLayer(0, 11, 7).TileID, -1);

    TE_CHECK_EQ(dst.GetLayer(1)->Name, TEString("Foreground"));
    TE_CHECK_EQ(dst.GetLayer(1)->ZIndex, 5);
    TE_CHECK(!dst.GetLayer(1)->bIsVisible);
    TE_CHECK(!dst.GetLayer(1)->bIsCollidable);
    TileData fgTile = dst.GetTileOnLayer(1, 2, 4);
    TE_CHECK_EQ(fgTile.TileID, 99);
    TE_CHECK(!fgTile.FlipH);
    TE_CHECK(fgTile.FlipV);
    TE_CHECK_EQ(fgTile.RotationSteps, 1);

    TE_CHECK_EQ(dst.GetLayer(2)->Name, TEString("EmptyOverlay"));
    TE_CHECK_EQ(dst.GetLayer(2)->ZIndex, 10);
}

TE_TEST_CASE(TilemapSystem, Tilemap_SceneSerializerRoundTrip)
{
    auto srcScene = CreateRef<Scene>("TilemapSaveTest");
    Entity entity = srcScene->CreateEntity("LevelGrid");
    auto *tm = srcScene->GetEntityManager().AddComponent<TilemapComponent>(entity.GetID());
    TE_CHECK(tm != nullptr);
    if (!tm)
        return;
    tm->Resize(10, 6);
    tm->SetTileSetHandle(static_cast<AssetHandle>(424242));
    tm->SetTileOnLayer(0, 1, 2, 14, true, false, 2);
    int decoIdx = tm->AddLayer("Deco", 2, false);
    tm->SetTileOnLayer(static_cast<size_t>(decoIdx), 9, 5, 88);

    // 1. Full scene serialize / deserialize round-trip
    TEString serializedScene;
    SceneSerializer writer(srcScene);
    TE_CHECK(writer.SerializeToString(serializedScene));
    TE_CHECK(serializedScene.Find("TileLayers:") >= 0);
    TE_CHECK(serializedScene.Find("Layer: ") >= 0);

    auto dstScene = CreateRef<Scene>("TilemapLoadTest");
    SceneSerializer reader(dstScene);
    TE_CHECK(reader.DeserializeFromString(serializedScene));

    TilemapComponent *loadedTm = nullptr;
    auto &dstEm = dstScene->GetEntityManager();
    dstEm.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (loadedTm)
                return;
            if (auto *cand = dstEm.GetComponent<TilemapComponent>(id))
            {
                loadedTm = cand;
            }
        });

    TE_CHECK(loadedTm != nullptr);
    if (loadedTm)
    {
        TE_CHECK_EQ(loadedTm->GridWidth, 10);
        TE_CHECK_EQ(loadedTm->GridHeight, 6);
        TE_CHECK_EQ(loadedTm->GetTileSetHandle(), static_cast<AssetHandle>(424242));
        TE_CHECK_EQ(loadedTm->GetLayerCount(), 2u);
        TileData t0 = loadedTm->GetTileOnLayer(0, 1, 2);
        TE_CHECK_EQ(t0.TileID, 14);
        TE_CHECK(t0.FlipH);
        TE_CHECK(!t0.FlipV);
        TE_CHECK_EQ(t0.RotationSteps, 2);
        TE_CHECK_EQ(loadedTm->GetLayer(1)->Name, TEString("Deco"));
        TE_CHECK_EQ(loadedTm->GetTileOnLayer(1, 9, 5).TileID, 88);
    }

    // 2. Single-entity serialize / deserialize round-trip
    TEString serializedEntity;
    TE_CHECK(SceneSerializer::SerializeEntityToString(srcScene.get(), entity, serializedEntity));
    Entity cloned = SceneSerializer::DeserializeEntityFromString(dstScene.get(), serializedEntity);
    TE_CHECK(cloned.IsValid());
    auto *clonedTm = dstEm.GetComponent<TilemapComponent>(cloned.GetID());
    TE_CHECK(clonedTm != nullptr);
    if (clonedTm)
    {
        TE_CHECK_EQ(clonedTm->GetLayerCount(), 2u);
        TE_CHECK_EQ(clonedTm->GetTileOnLayer(0, 1, 2).TileID, 14);
        TE_CHECK_EQ(clonedTm->GetTileOnLayer(1, 9, 5).TileID, 88);
    }
}
