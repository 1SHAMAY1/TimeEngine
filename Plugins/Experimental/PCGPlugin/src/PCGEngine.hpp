#pragma once

#include "PCGTypes.hpp"

// ============================================================================
// PCGPlugin — Deterministic PRNG/Noise, Point Cloud, Grid Auto-Tiler,
// TEPath2D Geometry & Data-Driven PCG Engine
// ============================================================================

struct PCGNoise
{
    static uint32 Hash(uint32 x, uint32 y, uint32 seed);
    static float32 Rand01(uint32 &state);
    static float32 ValueNoise2D(float32 x, float32 y, uint32 seed);
    static float32 FBMNoise2D(float32 x, float32 y, uint32 seed, int32 octaves = 3, float32 lacunarity = 2.0f,
                              float32 gain = 0.5f);
};

class PCGPointData
{
public:
    void Clear() { m_Points.Clear(); }
    void Reserve(size_t count) { m_Points.Reserve(count); }
    void Add(const PCGPoint &pt) { m_Points.Add(pt); }

    size_t GetCount() const { return m_Points.Size(); }
    const TEArray<PCGPoint> &GetPoints() const { return m_Points; }
    TEArray<PCGPoint> &GetPointsMutable() { return m_Points; }

    // O(1) swap-and-pop removal
    void RemoveAtSwap(size_t index)
    {
        if (index >= m_Points.Size())
            return;
        const size_t last = m_Points.Size() - 1;
        if (index != last)
            m_Points[index] = m_Points[last];
        m_Points.PopBack();
    }

private:
    TEArray<PCGPoint> m_Points;
};

class PCGGridLayer
{
public:
    void Resize(int32 width, int32 height);
    void Clear();

    int32 GetWidth() const { return m_Width; }
    int32 GetHeight() const { return m_Height; }
    bool IsValid(int32 x, int32 y) const { return x >= 0 && y >= 0 && x < m_Width && y < m_Height; }

    PCGCell &At(int32 x, int32 y) { return m_Cells[TECast<size_t>(y * m_Width + x)]; }
    const PCGCell &At(int32 x, int32 y) const { return m_Cells[TECast<size_t>(y * m_Width + x)]; }

    const TEArray<PCGCell> &GetCells() const { return m_Cells; }

    // Computes 8-neighbor bitmasks & matches user-defined PCGAutoTileRules
    void ApplyAutoTileRules(const TEArray<PCGAutoTileRule> &rules);

    // Automatically bridges elevation steps (h -> h+1) with Stair cells
    int32 PlaceStairsBetweenElevations(uint32 seed, int32 maxStairs = 8);

    // Explicit opt-in preset builders (NEVER auto-injected silently by PCGEngine)
    static TEArray<PCGAutoTileRule> CreateDefaultTopDownRules();
    static TEArray<PCGAutoTileRule> CreateDefaultSideScrollerRules();

private:
    int32 m_Width = 0;
    int32 m_Height = 0;
    TEArray<PCGCell> m_Cells;
};

class PCGParamContainer
{
public:
    void SetFloat(const TEString &name, float32 value, float32 minVal = 0.0f, float32 maxVal = 1.0f);
    float32 GetFloat(const TEString &name, float32 defaultVal = 0.0f) const;
    void SetInt(const TEString &name, int32 value);
    int32 GetInt(const TEString &name, int32 defaultVal = 0) const;
    void SetBool(const TEString &name, bool value);
    bool GetBool(const TEString &name, bool defaultVal = false) const;
    void SetString(const TEString &name, const TEString &value);
    TEString GetString(const TEString &name, const TEString &defaultVal = "") const;
    void SetVec2(const TEString &name, const TEVector2 &value);
    TEVector2 GetVec2(const TEString &name, const TEVector2 &defaultVal = TEVector2(0.0f, 0.0f)) const;
    bool HasParam(const TEString &name) const;
    void Clear() { m_Params.Clear(); }

    const TEMap<TEString, PCGParamEntry> &GetAll() const { return m_Params; }

private:
    TEMap<TEString, PCGParamEntry> m_Params;
};

class PCGParamCollection
{
public:
    TEString Name = "PCG_WorldParams";
    PCGParamContainer Params;
    TEArray<TEString> Triggers;

    bool SaveToFile(const TEString &path) const;
    bool LoadFromFile(const TEString &path);
};

struct PCGExecutionResult
{
    PCGPointData Points;
    PCGGridLayer Grid;
    TEArray<PCGRoomDef> Rooms;
    TEArray<TEPath2D> Paths;     // User InputPaths + generated spine/road/branch paths
    PCGTextureMask NoiseTexture; // Procedural noise mask or loaded image alpha mask (0..1)
    float64 ElapsedMs = 0.0;
};

// Extensible Mode Registry: allows C++ & plugins to register any custom PCG mode
using PCGModeFunc = void (*)(const PCGAssetConfig &cfg, PCGExecutionResult &out);

class PCGModeRegistry
{
public:
    static PCGModeRegistry &Get();

    void RegisterMode(const TEString &modeId, PCGModeFunc fn);
    PCGModeFunc FindMode(const TEString &modeId) const;
    TEArray<TEString> GetRegisteredModes() const;

private:
    PCGModeRegistry();
    TEMap<TEString, PCGModeFunc> m_Modes;
};

class PCGEngine
{
public:
    static void GenerateGrid(const PCGAssetConfig &cfg, PCGPointData &outPoints);
    static void RandomScatter(const PCGAssetConfig &cfg, PCGPointData &outPoints);
    static void PoissonDisk(const PCGAssetConfig &cfg, PCGPointData &outPoints);

    static void GenerateOpenWorldChunk(const PCGAssetConfig &cfg, int32 chunkX, int32 chunkY, PCGExecutionResult &out);
    static void GenerateOpenWorldWithSpine(const PCGAssetConfig &cfg, int32 chunkX, int32 chunkY,
                                           PCGExecutionResult &out);
    static void GenerateLinearLevel(const PCGAssetConfig &cfg, PCGExecutionResult &out);
    static void GenerateSideScroller(const PCGAssetConfig &cfg, PCGExecutionResult &out);

    // Procedural Noise Texture & Real Image Alpha Mask Loading / Filtering
    static void GenerateNoiseTexture(const PCGAssetConfig &cfg, int32 width, int32 height, PCGTextureMask &outMask);
    static bool LoadAlphaMaskFromTexture(const TEString &texturePath, const TEString &ownerAssetPath,
                                         PCGTextureMask &outMask);
    static void FilterByAlphaMask(PCGPointData &points, const PCGTextureMask &mask, const TEVector2 &boundsMin,
                                  const TEVector2 &boundsMax, float32 threshold = 0.25f);

    static void FilterByNoise(PCGPointData &points, uint32 seed, float32 frequency, int32 octaves, float32 threshold);
    static void FilterPointsByGrid(PCGPointData &points, const PCGGridLayer &grid, const TEVector2 &boundsMin,
                                   const TEVector2 &boundsMax, uint32 disallowedFlags);

    // Region & TEPath2D operations
    static void ExcludeCircleRegion(PCGPointData &points, const TEVector2 &center, float32 radius);
    static void ExcludeRegion(PCGPointData &points, const PCGRegionDef &region);
    static void ExcludeAlongPath(PCGPointData &points, const TEPath2D &path, float32 extraMargin = 0.0f);
    static void StampPathOntoGrid(PCGGridLayer &grid, const TEPath2D &path, const TEVector2 &boundsMin,
                                  const TEVector2 &boundsMax, int32 cellType, uint32 setFlags,
                                  float32 widthOverride = 0.0f);
    static void ScatterAlongPath(PCGPointData &points, const TEPath2D &path, float32 spacing, float32 lateralOffset,
                                 uint32 seed, const TEString &tag);

    // Biome classification
    static int32 ClassifyBiome(float32 elevationNoise, float32 moistureNoise, bool useMoisture,
                               const TEArray<PCGBiomeDef> &biomes);
    static void AssignBiomes(PCGPointData &points, uint32 seed, float32 frequency, const TEArray<PCGBiomeDef> &biomes);
    static void AssignPointBiomesFromGrid(PCGPointData &points, const PCGGridLayer &grid, const TEVector2 &boundsMin,
                                          const TEVector2 &boundsMax, const TEArray<PCGBiomeDef> &biomes);

    static void Execute(const PCGAssetConfig &cfg, PCGExecutionResult &out, const TEString &ownerAssetPath = "");

    // Shared path resolution (direct, owner-relative, Resources/, Project Assets/)
    static TEString ResolveAssetPath(const TEString &assetPath, const TEString &ownerAssetPath = "");

    // Native .teasset Key: Value + ---TSCRIPT--- serializer (full round-trip)
    static bool SaveAssetToFile(const PCGAssetConfig &cfg, const TEString &path);
    static bool LoadAssetFromFile(const TEString &path, PCGAssetConfig &outCfg);
};
