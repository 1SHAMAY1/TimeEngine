#include "PreRequisites.h"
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
    rule.BitmaskToTileMap[0] = 50;   // Isolated
    rule.BitmaskToTileMap[4] = 51;   // E neighbor
    rule.BitmaskToTileMap[64] = 52;  // W neighbor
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
