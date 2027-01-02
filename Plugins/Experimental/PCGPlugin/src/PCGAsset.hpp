#pragma once

#include "PCGEngine.hpp"

// ============================================================================
// PCGAsset — First-Class Asset Subclass for Procedural Content Generation
// Owns its own isolated Config, Result, Params & instance TE_FUNCTIONs.
// Executes ParamCollection -> base PCGEngine -> PCGModules -> TScriptCode.
// ============================================================================

TE_CLASS()
class PCGAsset
{
public:
    GENERATED_BODY(PCGAsset)

    PCGAsset() = default;
    ~PCGAsset() = default;

    const TEString &GetType() const
    {
        static const TEString s_Type = "PCGAsset";
        return s_Type;
    }
    const TEString &GetName() const { return m_Config.Name; }
    const TEString &GetSourcePath() const { return m_SourcePath; }
    void SetSourcePath(const TEString &path) { m_SourcePath = path; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Deterministic Procedural Content Generation Asset (.teasset)";
        return s_Desc;
    }

    bool LoadFromFile(const TEString &path);
    bool SaveToFile(const TEString &path);

    // --- Instance Lifecycle ---
    TE_FUNCTION()
    bool LoadAsset(const TEString &path);

    TE_FUNCTION()
    void Begin(int32 seed);

    TE_FUNCTION()
    void Clear();

    TE_FUNCTION()
    void Execute();

    TE_FUNCTION()
    void SetBounds(float32 minX, float32 minY, float32 maxX, float32 maxY);

    TE_FUNCTION()
    void SetChunk(int32 chunkX, int32 chunkY);

    TE_FUNCTION()
    void SetModeId(const TEString &modeId);

    TE_FUNCTION()
    void SetQualityTier(int32 tier);

    TE_FUNCTION()
    void AddModule(const TEString &modulePath);

    TE_FUNCTION()
    void ClearModules();

    // --- Mode Generators (Direct TScript Composition) ---
    TE_FUNCTION()
    void GenerateOpenWorldChunk(int32 chunkX, int32 chunkY);

    TE_FUNCTION()
    void GenerateOpenWorldWithSpine(int32 chunkX, int32 chunkY);

    TE_FUNCTION()
    void GenerateLinearLevel(int32 roomCount);

    TE_FUNCTION()
    void GenerateSideScroller(int32 width, int32 height, float32 platformDensity);

    TE_FUNCTION()
    void SetNodeRoles(const TEString &pipeDelimitedRoles);

    // --- Point Cloud Primitives ---
    TE_FUNCTION()
    void AddPoint(float32 x, float32 y, float32 scale, float32 rotationDeg, const TEString &tag);

    TE_FUNCTION()
    int32 GenerateGrid(float32 spacing, float32 jitter);

    TE_FUNCTION()
    int32 GenerateRandom(int32 count);

    TE_FUNCTION()
    int32 GeneratePoisson(float32 minDistance, int32 maxCount);

    // --- Noise, Alpha-Mask & Grid Filters ---
    TE_FUNCTION()
    void BakeNoiseMask(int32 width, int32 height, float32 frequency, int32 octaves);

    TE_FUNCTION()
    int32 FilterPointsByNoise(float32 frequency, int32 octaves, float32 threshold);

    TE_FUNCTION()
    int32 FilterPointsByAlphaMask(float32 threshold);

    TE_FUNCTION()
    int32 FilterPointsByGrid(int32 disallowedFlags);

    // --- Region & TEPath2D Tools ---
    TE_FUNCTION()
    int32 ExcludeCircle(float32 centerX, float32 centerY, float32 radius);

    TE_FUNCTION()
    int32 ExcludeRect(float32 centerX, float32 centerY, float32 halfW, float32 halfH);

    TE_FUNCTION()
    int32 ExcludeSegment(float32 x0, float32 y0, float32 x1, float32 y1, float32 width);

    TE_FUNCTION()
    void AddExcludeCircle(const TEString &name, float32 centerX, float32 centerY, float32 radius);

    TE_FUNCTION()
    void AddExcludeRect(const TEString &name, float32 centerX, float32 centerY, float32 halfW, float32 halfH);

    TE_FUNCTION()
    void AddExcludeSegment(const TEString &name, float32 x0, float32 y0, float32 x1, float32 y1, float32 width);

    TE_FUNCTION()
    void ClearRegions();

    TE_FUNCTION()
    void ClearPaths();

    TE_FUNCTION()
    int32 AddPath(const TEString &name, int32 mode, bool closed, float32 cornerRadius, float32 defaultWidth);

    TE_FUNCTION()
    int32 AddPathPoint(int32 pathIndex, float32 x, float32 y, float32 width);

    TE_FUNCTION()
    void StampPathOntoGrid(int32 pathIndex, int32 cellType, int32 setFlags, float32 widthOverride);

    TE_FUNCTION()
    int32 ExcludeAlongPath(int32 pathIndex, float32 extraMargin);

    TE_FUNCTION()
    int32 ScatterAlongPath(int32 pathIndex, float32 spacing, float32 lateralOffset, const TEString &tag);

    // --- Biomes ---
    TE_FUNCTION()
    void ClearBiomes();

    TE_FUNCTION()
    void AddBiome(const TEString &name, float32 minNoise, float32 maxNoise, float32 minMoisture, float32 maxMoisture,
                  int32 cellType, int32 elevation, int32 cellFlags, float32 r, float32 g, float32 b, float32 a);

    TE_FUNCTION()
    void AssignBiomes(float32 frequency);

    TE_FUNCTION()
    void AssignPointBiomesFromGrid();

    // --- Grid, Elevation & Data-Driven Auto-Tile Tools ---
    TE_FUNCTION()
    void CreateGrid(int32 width, int32 height);

    TE_FUNCTION()
    void SetCell(int32 x, int32 y, int32 cellType, int32 elevation, int32 flags);

    TE_FUNCTION()
    int32 GetCellType(int32 x, int32 y) const;

    TE_FUNCTION()
    int32 GetCellElevation(int32 x, int32 y) const;

    TE_FUNCTION()
    int32 GetCellFlags(int32 x, int32 y) const;

    TE_FUNCTION()
    int32 GetCellMask(int32 x, int32 y) const;

    TE_FUNCTION()
    int32 GetCellBiomeIndex(int32 x, int32 y) const;

    TE_FUNCTION()
    TEString GetCellTileTag(int32 x, int32 y) const;

    TE_FUNCTION()
    bool HasCellFlag(int32 x, int32 y, int32 flag) const;

    TE_FUNCTION()
    void FillGridByNoise(float32 frequency, int32 octaves);

    TE_FUNCTION()
    void ClearAutoTileRules();

    TE_FUNCTION()
    void AddAutoTileRule(const TEString &name, int32 targetCellType, int32 reqMask, int32 forbidMask,
                         int32 minElevDelta, int32 maxElevDelta, const TEString &outputTag, int32 setFlags);

    TE_FUNCTION()
    void ApplyAutoTileRules();

    TE_FUNCTION()
    int32 PlaceStairs(int32 maxStairs);

    // --- Room / Node Primitives ---
    TE_FUNCTION()
    void AddRoom(const TEString &role, float32 cx, float32 cy, float32 w, float32 h, int32 connectToId);

    // --- Per-Asset Parameter Container ---
    TE_FUNCTION()
    void SetParam(const TEString &name, float32 value);

    TE_FUNCTION()
    float32 GetParam(const TEString &name, float32 defaultValue) const;

    TE_FUNCTION()
    void SetParamInt(const TEString &name, int32 value);

    TE_FUNCTION()
    int32 GetParamInt(const TEString &name, int32 defaultValue) const;

    TE_FUNCTION()
    void SetParamBool(const TEString &name, bool value);

    TE_FUNCTION()
    bool GetParamBool(const TEString &name, bool defaultValue) const;

    TE_FUNCTION()
    void SetParamString(const TEString &name, const TEString &value);

    TE_FUNCTION()
    TEString GetParamString(const TEString &name, const TEString &defaultValue) const;

    TE_FUNCTION()
    void SetParamVec2(const TEString &name, float32 x, float32 y);

    TE_FUNCTION()
    float32 GetParamVec2X(const TEString &name, float32 defaultX) const;

    TE_FUNCTION()
    float32 GetParamVec2Y(const TEString &name, float32 defaultY) const;

    TE_FUNCTION()
    bool LoadParamCollection(const TEString &path);

    // --- Config Queries ---
    TE_FUNCTION()
    int32 GetSeed() const { return TECast<int32>(m_Config.Seed); }

    TE_FUNCTION()
    int32 GetChunkX() const { return m_Config.ChunkX; }

    TE_FUNCTION()
    int32 GetChunkY() const { return m_Config.ChunkY; }

    TE_FUNCTION()
    float32 GetBoundsMinX() const { return m_Config.BoundsMin.x; }

    TE_FUNCTION()
    float32 GetBoundsMinY() const { return m_Config.BoundsMin.y; }

    TE_FUNCTION()
    float32 GetBoundsMaxX() const { return m_Config.BoundsMax.x; }

    TE_FUNCTION()
    float32 GetBoundsMaxY() const { return m_Config.BoundsMax.y; }

    TE_FUNCTION()
    float32 GetElapsedMs() const { return TECast<float32>(m_Result.ElapsedMs); }

    // --- Point Queries ---
    TE_FUNCTION()
    int32 GetPointCount() const { return TECast<int32>(m_Result.Points.GetCount()); }

    TE_FUNCTION()
    float32 GetPointX(int32 index) const;

    TE_FUNCTION()
    float32 GetPointY(int32 index) const;

    TE_FUNCTION()
    float32 GetPointScale(int32 index) const;

    TE_FUNCTION()
    float32 GetPointRotationDeg(int32 index) const;

    TE_FUNCTION()
    float32 GetPointDensity(int32 index) const;

    TE_FUNCTION()
    int32 GetPointBiomeIndex(int32 index) const;

    TE_FUNCTION()
    int32 GetPointSeed(int32 index) const;

    TE_FUNCTION()
    TEString GetPointTag(int32 index) const;

    // --- Grid Queries ---
    TE_FUNCTION()
    int32 GetGridWidth() const { return m_Result.Grid.GetWidth(); }

    TE_FUNCTION()
    int32 GetGridHeight() const { return m_Result.Grid.GetHeight(); }

    // --- Room / Node Queries ---
    TE_FUNCTION()
    int32 GetRoomCount() const { return TECast<int32>(m_Result.Rooms.Size()); }

    TE_FUNCTION()
    TEString GetRoomRole(int32 index) const;

    TE_FUNCTION()
    float32 GetRoomCenterX(int32 index) const;

    TE_FUNCTION()
    float32 GetRoomCenterY(int32 index) const;

    TE_FUNCTION()
    float32 GetRoomWidth(int32 index) const;

    TE_FUNCTION()
    float32 GetRoomHeight(int32 index) const;

    TE_FUNCTION()
    int32 GetRoomConnectedTo(int32 index) const;

    // --- TEPath2D Queries ---
    TE_FUNCTION()
    int32 GetPathCount() const { return TECast<int32>(m_Result.Paths.Size()); }

    TE_FUNCTION()
    TEString GetPathName(int32 pathIndex) const;

    TE_FUNCTION()
    int32 GetPathPointCount(int32 pathIndex) const;

    TE_FUNCTION()
    float32 GetPathLength(int32 pathIndex) const;

    TE_FUNCTION()
    float32 SamplePathX(int32 pathIndex, float32 distance) const;

    TE_FUNCTION()
    float32 SamplePathY(int32 pathIndex, float32 distance) const;

    TE_FUNCTION()
    float32 GetPathDistanceTo(int32 pathIndex, float32 x, float32 y) const;

    TE_FUNCTION()
    float32 GetPathWidthAt(int32 pathIndex, float32 distance) const;

    // --- Noise Mask & Biome Queries ---
    TE_FUNCTION()
    int32 GetNoiseMaskWidth() const { return m_Result.NoiseTexture.Width; }

    TE_FUNCTION()
    int32 GetNoiseMaskHeight() const { return m_Result.NoiseTexture.Height; }

    TE_FUNCTION()
    float32 SampleNoiseMask(float32 u, float32 v) const { return m_Result.NoiseTexture.SampleBilinear(u, v); }

    TE_FUNCTION()
    int32 GetBiomeCount() const { return TECast<int32>(m_Config.Biomes.Size()); }

    TE_FUNCTION()
    TEString GetBiomeName(int32 index) const;

    PCGAssetConfig &GetConfig() { return m_Config; }
    const PCGAssetConfig &GetConfig() const { return m_Config; }
    PCGExecutionResult &GetResult() { return m_Result; }
    const PCGExecutionResult &GetResult() const { return m_Result; }
    PCGParamContainer &GetParams() { return m_Params; }
    const PCGParamContainer &GetParams() const { return m_Params; }

private:
    void SyncParamsToScript(struct TScriptInstance &inst) const;
    void RunScriptSource(const TEString &source, const char *entryFuncName, const TEString &label);

    PCGAssetConfig m_Config;
    PCGExecutionResult m_Result;
    PCGParamContainer m_Params;
    TEString m_SourcePath;
    bool m_IsExecutingScript = false;
};
