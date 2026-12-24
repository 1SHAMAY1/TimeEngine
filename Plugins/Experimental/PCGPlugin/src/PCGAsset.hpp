#pragma once

#include "Asset.hpp"
#include "PCGEngine.hpp"

// ============================================================================
// PCGAsset — First-Class Asset Subclass for Procedural Content Generation
// Owns its own isolated Config, Result, Params & instance TE_FUNCTIONs.
// ============================================================================

TE_CLASS()
class PCGAsset : public Asset
{
public:
    GENERATED_BODY(PCGAsset)

    PCGAsset() = default;
    ~PCGAsset() override = default;

    // Asset interface
    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    const TEString &GetType() const override
    {
        static const TEString s_Type = "PCGAsset";
        return s_Type;
    }
    const TEString &GetName() const override { return m_Config.Name; }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Deterministic Procedural Content Generation Asset (.teasset)";
        return s_Desc;
    }
    bool LoadFromFile(const TEString &path) override;
    bool SaveToFile(const TEString &path) override;

    // --- Instance Lifecycle ---
    TE_FUNCTION(Public)
    void Begin(int32 seed);

    TE_FUNCTION(Public)
    void Clear();

    TE_FUNCTION(Public)
    void Execute();

    TE_FUNCTION(Public)
    void SetBounds(float32 minX, float32 minY, float32 maxX, float32 maxY);

    TE_FUNCTION(Public)
    void SetQualityTier(int32 tier);

    // --- Point Cloud Primitives ---
    TE_FUNCTION(Public)
    void AddPoint(float32 x, float32 y, float32 scale, float32 rotationDeg, const TEString &tag);

    TE_FUNCTION(Public)
    int32 GenerateGrid(float32 spacing, float32 jitter);

    TE_FUNCTION(Public)
    int32 GenerateRandom(int32 count);

    TE_FUNCTION(Public)
    int32 GeneratePoisson(float32 minDistance, int32 maxCount);

    // --- Noise & Alpha-Texture Mask Tools ---
    TE_FUNCTION(Public)
    void BakeNoiseMask(int32 width, int32 height, float32 frequency, int32 octaves);

    TE_FUNCTION(Public)
    int32 FilterPointsByNoise(float32 frequency, int32 octaves, float32 threshold);

    TE_FUNCTION(Public)
    int32 FilterPointsByAlphaMask(float32 threshold);

    TE_FUNCTION(Public)
    int32 ExcludeCircle(float32 centerX, float32 centerY, float32 radius);

    // --- Grid, Elevation & Data-Driven Auto-Tile Tools ---
    TE_FUNCTION(Public)
    void CreateGrid(int32 width, int32 height);

    TE_FUNCTION(Public)
    void SetCell(int32 x, int32 y, int32 cellType, int32 elevation, int32 flags);

    TE_FUNCTION(Public)
    int32 GetCellType(int32 x, int32 y) const;

    TE_FUNCTION(Public)
    int32 GetCellElevation(int32 x, int32 y) const;

    TE_FUNCTION(Public)
    void FillGridByNoise(float32 frequency, int32 octaves, float32 waterThresh, float32 highThresh);

    TE_FUNCTION(Public)
    void ClearAutoTileRules();

    TE_FUNCTION(Public)
    void AddAutoTileRule(const TEString &name, int32 targetCellType, int32 reqMask, int32 forbidMask,
                         int32 minElevDelta, int32 maxElevDelta, const TEString &outputTag, int32 setFlags);

    TE_FUNCTION(Public)
    void ApplyAutoTileRules();

    TE_FUNCTION(Public)
    int32 PlaceStairs(int32 maxStairs);

    // --- Room & Layout Primitives ---
    TE_FUNCTION(Public)
    void AddRoom(const TEString &role, float32 cx, float32 cy, float32 w, float32 h, int32 connectToId);

    // --- Per-Asset Parameter Container ---
    TE_FUNCTION(Public)
    void SetParam(const TEString &name, float32 value);

    TE_FUNCTION(Public)
    float32 GetParam(const TEString &name, float32 defaultValue) const;

    TE_FUNCTION(Public)
    bool LoadParamCollection(const TEString &path);

    // --- Queries ---
    TE_FUNCTION(Public)
    int32 GetPointCount() const { return static_cast<int32>(m_Result.Points.GetCount()); }

    TE_FUNCTION(Public)
    int32 GetGridWidth() const { return m_Result.Grid.GetWidth(); }

    TE_FUNCTION(Public)
    int32 GetGridHeight() const { return m_Result.Grid.GetHeight(); }

    TE_FUNCTION(Public)
    int32 GetRoomCount() const { return static_cast<int32>(m_Result.Rooms.Size()); }

    PCGAssetConfig &GetConfig() { return m_Config; }
    const PCGAssetConfig &GetConfig() const { return m_Config; }
    PCGExecutionResult &GetResult() { return m_Result; }
    const PCGExecutionResult &GetResult() const { return m_Result; }

private:
    AssetHandle m_Handle = 0;
    PCGAssetConfig m_Config;
    PCGExecutionResult m_Result;
    PCGParamContainer m_Params;
};
