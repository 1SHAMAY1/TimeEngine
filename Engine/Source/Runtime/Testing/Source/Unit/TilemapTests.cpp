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
