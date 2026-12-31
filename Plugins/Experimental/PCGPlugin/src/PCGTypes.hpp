#pragma once

#include "Math/TEPath2D.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"

// ============================================================================
// PCGPlugin — Core Types, Enums, Scalability Profiles & Data Structures
// Zero-graph, zero-hardcoding, deterministic, DOD-friendly, potato-PC safe.
// ============================================================================

// Data-driven Mode ID (extensible via PCGModeRegistry — no hardcoded enum!)
// Built-in registered modes:
//   "Scatter", "OpenWorldChunk", "OpenWorldWithSpine", "LinearLevel", "SideScroller"
// Users & plugins can register any custom mode name at runtime.

TE_STRUCT()
struct PCGTextureMask
{
    GENERATED_BODY(PCGTextureMask)

    TE_PROPERTY(DisplayName = "Width")
    int32 Width = 0;
    TE_PROPERTY(DisplayName = "Height")
    int32 Height = 0;
    TEArray<float32> AlphaValues; // Normalized [0.0 .. 1.0] alpha/density mask

    bool IsValid() const
    {
        return Width > 0 && Height > 0 && AlphaValues.Size() == TECast<size_t>(Width * Height);
    }

    float32 SampleBilinear(float32 u, float32 v) const
    {
        if (!IsValid())
            return 1.0f;
        if (u < 0.0f)
            u = 0.0f;
        if (u > 1.0f)
            u = 1.0f;
        if (v < 0.0f)
            v = 0.0f;
        if (v > 1.0f)
            v = 1.0f;

        const float32 fx = u * TECast<float32>(Width - 1);
        const float32 fy = v * TECast<float32>(Height - 1);
        const int32 x0 = TECast<int32>(fx);
        const int32 y0 = TECast<int32>(fy);
        const int32 x1 = (x0 + 1 < Width) ? (x0 + 1) : x0;
        const int32 y1 = (y0 + 1 < Height) ? (y0 + 1) : y0;
        const float32 tx = fx - TECast<float32>(x0);
        const float32 ty = fy - TECast<float32>(y0);

        const float32 a00 = AlphaValues[TECast<size_t>(y0 * Width + x0)];
        const float32 a10 = AlphaValues[TECast<size_t>(y0 * Width + x1)];
        const float32 a01 = AlphaValues[TECast<size_t>(y1 * Width + x0)];
        const float32 a11 = AlphaValues[TECast<size_t>(y1 * Width + x1)];

        const float32 top = a00 + (a10 - a00) * tx;
        const float32 bot = a01 + (a11 - a01) * tx;
        return top + (bot - top) * ty;
    }
};

TE_ENUM()
enum class EPCGGeneratorMode : uint8
{
    Grid = 0,
    RandomScatter = 1,
    PoissonDisk = 2
};

TE_ENUM()
enum class EPCGQualityTier : uint8
{
    Low = 0,    // Potato-PC: 512 pts, 32x32 grid, 1-octave noise
    Medium = 1, // 2,048 pts, 64x64 grid, 2-octave FBM
    High = 2,   // 8,192 pts, 128x128 grid, 4-octave FBM
    Ultra = 3,  // 32,768 pts, 256x256 grid, 5-octave FBM
    Auto = 4
};

TE_ENUM()
enum class EPCGRegionShape : uint8
{
    Circle = 0,
    Rect = 1,
    Segment = 2
};

enum EPCGCellFlags : uint32
{
    PCGCellFlag_None = 0,
    PCGCellFlag_Walkable = 1u << 0,
    PCGCellFlag_Solid = 1u << 1,
    PCGCellFlag_Liquid = 1u << 2,
    PCGCellFlag_Climbable = 1u << 3,
    PCGCellFlag_Stair = 1u << 4,
    PCGCellFlag_Ledge = 1u << 5,
    PCGCellFlag_Cliff = 1u << 6,
    PCGCellFlag_OneWay = 1u << 7,
    PCGCellFlag_Road = 1u << 8,
    PCGCellFlag_POI = 1u << 9
};

// 8-neighbor bitmask flags for data-driven auto-tiling
enum EPCGNeighborMask : uint8
{
    PCGMask_N = 1u << 0,
    PCGMask_NE = 1u << 1,
    PCGMask_E = 1u << 2,
    PCGMask_SE = 1u << 3,
    PCGMask_S = 1u << 4,
    PCGMask_SW = 1u << 5,
    PCGMask_W = 1u << 6,
    PCGMask_NW = 1u << 7
};

struct PCGScalabilityProfile
{
    int32 MaxPoints = 2048;
    int32 MaxGridSize = 64;
    int32 MaxNoiseOctaves = 2;
    bool AllowFull8NeighborAutoTile = true;

    static PCGScalabilityProfile ForTier(EPCGQualityTier tier)
    {
        PCGScalabilityProfile p;
        switch (tier)
        {
        case EPCGQualityTier::Low:
            p.MaxPoints = 512;
            p.MaxGridSize = 32;
            p.MaxNoiseOctaves = 1;
            p.AllowFull8NeighborAutoTile = true;
            break;
        case EPCGQualityTier::Medium:
            p.MaxPoints = 2048;
            p.MaxGridSize = 64;
            p.MaxNoiseOctaves = 2;
            p.AllowFull8NeighborAutoTile = true;
            break;
        case EPCGQualityTier::High:
        case EPCGQualityTier::Auto:
            p.MaxPoints = 8192;
            p.MaxGridSize = 128;
            p.MaxNoiseOctaves = 4;
            p.AllowFull8NeighborAutoTile = true;
            break;
        case EPCGQualityTier::Ultra:
            p.MaxPoints = 32768;
            p.MaxGridSize = 256;
            p.MaxNoiseOctaves = 5;
            p.AllowFull8NeighborAutoTile = true;
            break;
        }
        return p;
    }
};

TE_STRUCT()
struct PCGPoint
{
    GENERATED_BODY(PCGPoint)

    TEVector2 Position = TEVector2(0.0f, 0.0f);
    float32 RotationDeg = 0.0f;
    float32 Scale = 1.0f;
    float32 Density = 1.0f;
    int32 BiomeIndex = 0;
    uint32 Seed = 0;
    TEString Tag;
};

struct PCGCell
{
    int32 CellType = 0;  // 0 = Empty/Air, user-defined IDs otherwise (e.g. 1=Ground, 2=Liquid)
    int32 Elevation = 0; // Discrete height level for top-down cliffs/stairs
    int32 BiomeIndex = 0;
    uint32 TagFlags = PCGCellFlag_None;
    uint8 NeighborMask = 0;
    TEString ResolvedTileTag;
};

TE_STRUCT()
struct PCGAutoTileRule
{
    GENERATED_BODY(PCGAutoTileRule)

    TEString Name;
    int32 TargetCellType = 1;
    uint8 RequiredMask = 0;   // Bits that MUST be set in NeighborMask
    uint8 ForbiddenMask = 0;  // Bits that MUST NOT be set in NeighborMask
    int32 MinElevDelta = -99; // Min (neighborElev - selfElev) across cardinal neighbors
    int32 MaxElevDelta = 99;  // Max (neighborElev - selfElev) across cardinal neighbors
    TEString OutputTileTag;   // User-defined tag (e.g. "OuterCorner_NW", "Cliff_S")
    uint32 SetFlags = PCGCellFlag_None;
};

struct PCGRoomDef
{
    int32 Id = 0;
    TEString Role = "Node"; // Purely data-driven label from RoleSequence or TScript
    TEVector2 Center = TEVector2(0.0f, 0.0f);
    TEVector2 Size = TEVector2(64.0f, 64.0f);
    int32 ConnectedToId = -1;
};

struct PCGBiomeDef
{
    TEString Name = "Default";
    float32 MinNoise = 0.0f;
    float32 MaxNoise = 1.0f;
    float32 MinMoisture = 0.0f;
    float32 MaxMoisture = 1.0f;
    int32 CellType = 1;
    int32 Elevation = 1;
    uint32 CellFlags = PCGCellFlag_Walkable;
    TEString PropTagPrefix;
    TEVector4 DebugColor = TEVector4(0.35f, 0.72f, 0.38f, 1.0f);
};

struct PCGRegionDef
{
    TEString Name = "Exclusion";
    EPCGRegionShape Shape = EPCGRegionShape::Circle;
    TEVector2 Center = TEVector2(0.0f, 0.0f);
    float32 Radius = 64.0f;
    TEVector2 HalfExtents = TEVector2(32.0f, 32.0f); // Rect half-width / half-height
    TEVector2 EndPoint = TEVector2(64.0f, 0.0f);     // Segment end (Center is start)
    float32 Width = 16.0f;                           // Segment full width
    bool Exclude = true;
};

struct PCGNodeLayoutConfig
{
    TEArray<TEString> RoleSequence; // Authored in .teasset (empty => generic "Node")
    TEVector2 NodeSizeMin = TEVector2(56.0f, 48.0f);
    TEVector2 NodeSizeMax = TEVector2(88.0f, 72.0f);
    float32 EdgePadding = 56.0f;
    float32 LateralJitter = 64.0f;
    float32 BranchChance = 0.0f;
    int32 MaxNodes = 32;
    EPath2DMode SpinePathMode = EPath2DMode::Rounded;
    float32 SpineCornerRadius = 28.0f;
    float32 PathWidth = 24.0f;
};

enum class EPCGParamType : uint8
{
    Float = 0,
    Int = 1,
    Bool = 2,
    String = 3,
    Vector2 = 4
};

struct PCGParamEntry
{
    TEString Name;
    EPCGParamType Type = EPCGParamType::Float;
    float32 FloatValue = 0.0f;
    int32 IntValue = 0;
    bool BoolValue = false;
    TEVector2 Vec2Value = TEVector2(0.0f, 0.0f);
    float32 MinValue = 0.0f;
    float32 MaxValue = 1.0f;
    TEString StringValue;
};

TE_STRUCT()
struct PCGAssetConfig
{
    GENERATED_BODY(PCGAssetConfig)

    TEString Name = "NewPCG";
    TEString ModeId = "Scatter";
    EPCGGeneratorMode GeneratorMode = EPCGGeneratorMode::PoissonDisk;
    EPCGQualityTier QualityTier = EPCGQualityTier::High;

    uint32 Seed = 1337;
    int32 ChunkX = 0;
    int32 ChunkY = 0;
    TEVector2 BoundsMin = TEVector2(-256.0f, -256.0f);
    TEVector2 BoundsMax = TEVector2(256.0f, 256.0f);

    // Scatter parameters
    float32 Spacing = 40.0f;
    float32 Jitter = 0.25f;
    int32 TargetCount = 250;

    // Noise parameters (Elevation / Primary)
    float32 NoiseFrequency = 0.008f;
    int32 NoiseOctaves = 3;
    float32 NoiseThreshold = 0.0f;

    // Optional 2-Axis Biome Moisture noise
    bool UseMoistureBiomeMap = false;
    float32 MoistureFrequency = 0.006f;
    int32 MoistureOctaves = 2;

    // Grid / Auto-tile / Layout parameters
    int32 GridWidth = 32;
    int32 GridHeight = 32;
    int32 RoomCount = 5;
    float32 PlatformDensity = 0.45f;
    bool EmbedLinearSpine = false;
    bool FilterPointsByGrid = true;
    uint32 DisallowedScatterFlags = PCGCellFlag_Liquid | PCGCellFlag_Cliff | PCGCellFlag_Road | PCGCellFlag_POI;
    PCGNodeLayoutConfig NodeLayout;

    // Optional alpha-texture mask path (real image pixels when set, baked FBM otherwise)
    TEString AlphaMaskTexturePath;
    float32 AlphaMaskThreshold = 0.25f;
    bool UseNoiseTextureMask = false;

    // Shared ParamCollection & reusable PCGModule asset paths
    TEString ParamCollectionPath;
    TEArray<TEString> ModulePaths;

    // Embedded per-asset parameter container
    TEArray<PCGParamEntry> Params;

    // Data-driven biomes, regions, auto-tile rules & authored input paths
    TEArray<PCGBiomeDef> Biomes;
    TEArray<PCGRegionDef> Regions;
    TEArray<PCGAutoTileRule> AutoTileRules;
    TEArray<TEPath2D> InputPaths;

    // Embedded TScript block (after ---TSCRIPT---)
    bool EnableTScript = true;
    TEString TScriptCode;
};
