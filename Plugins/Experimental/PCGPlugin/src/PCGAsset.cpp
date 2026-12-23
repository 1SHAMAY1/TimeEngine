#include "PCGAsset.hpp"

bool PCGAsset::LoadFromFile(const TEString &path)
{
    SetAssetPath(path);
    return PCGEngine::LoadAssetFromFile(path, m_Config);
}

bool PCGAsset::SaveToFile(const TEString &path)
{
    SetAssetPath(path);
    return PCGEngine::SaveAssetToFile(m_Config, path);
}

void PCGAsset::Begin(int32 seed)
{
    m_Config.Seed = static_cast<uint32>(seed);
    Clear();
}

void PCGAsset::Clear()
{
    m_Result.Points.Clear();
    m_Result.Grid.Clear();
    m_Result.Rooms.Clear();
    m_Result.NoiseTexture.AlphaValues.Clear();
    m_Result.NoiseTexture.Width = 0;
    m_Result.NoiseTexture.Height = 0;
}

void PCGAsset::Execute()
{
    PCGEngine::Execute(m_Config, m_Result);
}

void PCGAsset::SetBounds(float32 minX, float32 minY, float32 maxX, float32 maxY)
{
    m_Config.BoundsMin = TEVector2(minX, minY);
    m_Config.BoundsMax = TEVector2(maxX, maxY);
}

void PCGAsset::SetQualityTier(int32 tier)
{
    if (tier < 0) tier = 0;
    if (tier > 4) tier = 4;
    m_Config.QualityTier = static_cast<EPCGQualityTier>(tier);
}

void PCGAsset::AddPoint(float32 x, float32 y, float32 scale, float32 rotationDeg, const TEString &tag)
{
    PCGPoint pt;
    pt.Position = TEVector2(x, y);
    pt.Scale = scale;
    pt.RotationDeg = rotationDeg;
    pt.Tag = tag;
    pt.Seed = m_Config.Seed;
    m_Result.Points.Add(pt);
}

int32 PCGAsset::GenerateGrid(float32 spacing, float32 jitter)
{
    m_Config.Spacing = spacing;
    m_Config.Jitter = jitter;
    PCGEngine::GenerateGrid(m_Config, m_Result.Points);
    return static_cast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::GenerateRandom(int32 count)
{
    m_Config.TargetCount = count;
    PCGEngine::RandomScatter(m_Config, m_Result.Points);
    return static_cast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::GeneratePoisson(float32 minDistance, int32 maxCount)
{
    m_Config.Spacing = minDistance;
    m_Config.TargetCount = maxCount;
    PCGEngine::PoissonDisk(m_Config, m_Result.Points);
    return static_cast<int32>(m_Result.Points.GetCount());
}

void PCGAsset::BakeNoiseMask(int32 width, int32 height, float32 frequency, int32 octaves)
{
    m_Config.NoiseFrequency = frequency;
    m_Config.NoiseOctaves = octaves;
    PCGEngine::GenerateNoiseTexture(m_Config, width, height, m_Result.NoiseTexture);
}

int32 PCGAsset::FilterPointsByNoise(float32 frequency, int32 octaves, float32 threshold)
{
    PCGEngine::FilterByNoise(m_Result.Points, m_Config.Seed, frequency, octaves, threshold);
    return static_cast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::FilterPointsByAlphaMask(float32 threshold)
{
    PCGEngine::FilterByAlphaMask(m_Result.Points, m_Result.NoiseTexture, m_Config.BoundsMin, m_Config.BoundsMax,
                                 threshold);
    return static_cast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::ExcludeCircle(float32 centerX, float32 centerY, float32 radius)
{
    PCGEngine::ExcludeCircleRegion(m_Result.Points, TEVector2(centerX, centerY), radius);
    return static_cast<int32>(m_Result.Points.GetCount());
}

void PCGAsset::CreateGrid(int32 width, int32 height)
{
    PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(m_Config.QualityTier);
    int32 w = (width < prof.MaxGridSize) ? width : prof.MaxGridSize;
    int32 h = (height < prof.MaxGridSize) ? height : prof.MaxGridSize;
    m_Result.Grid.Resize(w, h);
}

void PCGAsset::SetCell(int32 x, int32 y, int32 cellType, int32 elevation, int32 flags)
{
    if (!m_Result.Grid.IsValid(x, y))
        return;
    PCGCell &c = m_Result.Grid.At(x, y);
    c.CellType = cellType;
    c.Elevation = elevation;
    c.TagFlags = static_cast<uint32>(flags);
}

int32 PCGAsset::GetCellType(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? m_Result.Grid.At(x, y).CellType : 0;
}

int32 PCGAsset::GetCellElevation(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? m_Result.Grid.At(x, y).Elevation : 0;
}

void PCGAsset::FillGridByNoise(float32 frequency, int32 octaves, float32 waterThresh, float32 highThresh)
{
    int32 gw = m_Result.Grid.GetWidth();
    int32 gh = m_Result.Grid.GetHeight();
    for (int32 y = 0; y < gh; ++y)
    {
        for (int32 x = 0; x < gw; ++x)
        {
            float32 n = PCGNoise::FBMNoise2D(static_cast<float32>(x) * frequency, static_cast<float32>(y) * frequency,
                                             m_Config.Seed, octaves);
            PCGCell &c = m_Result.Grid.At(x, y);
            if (n < waterThresh)
            {
                c.CellType = 2;
                c.Elevation = 0;
                c.TagFlags = PCGCellFlag_Liquid;
            }
            else if (n < highThresh)
            {
                c.CellType = 1;
                c.Elevation = 1;
                c.TagFlags = PCGCellFlag_Walkable;
            }
            else
            {
                c.CellType = 1;
                c.Elevation = 2;
                c.TagFlags = PCGCellFlag_Walkable;
            }
        }
    }
}

void PCGAsset::ClearAutoTileRules()
{
    m_Config.AutoTileRules.Clear();
}

void PCGAsset::AddAutoTileRule(const TEString &name, int32 targetCellType, int32 reqMask, int32 forbidMask,
                               int32 minElevDelta, int32 maxElevDelta, const TEString &outputTag, int32 setFlags)
{
    PCGAutoTileRule rule;
    rule.Name = name;
    rule.TargetCellType = targetCellType;
    rule.RequiredMask = static_cast<uint8>(reqMask);
    rule.ForbiddenMask = static_cast<uint8>(forbidMask);
    rule.MinElevDelta = minElevDelta;
    rule.MaxElevDelta = maxElevDelta;
    rule.OutputTileTag = outputTag;
    rule.SetFlags = static_cast<uint32>(setFlags);
    m_Config.AutoTileRules.Add(rule);
}

void PCGAsset::ApplyAutoTileRules()
{
    m_Result.Grid.ApplyAutoTileRules(m_Config.AutoTileRules);
}

int32 PCGAsset::PlaceStairs(int32 maxStairs)
{
    return m_Result.Grid.PlaceStairsBetweenElevations(m_Config.Seed, maxStairs);
}

void PCGAsset::AddRoom(const TEString &role, float32 cx, float32 cy, float32 w, float32 h, int32 connectToId)
{
    PCGRoomDef rm;
    rm.Id = static_cast<int32>(m_Result.Rooms.Size());
    rm.Role = role;
    rm.Center = TEVector2(cx, cy);
    rm.Size = TEVector2(w, h);
    rm.ConnectedToId = connectToId;
    m_Result.Rooms.Add(rm);
}

void PCGAsset::SetParam(const TEString &name, float32 value)
{
    m_Params.SetFloat(name, value);
}

float32 PCGAsset::GetParam(const TEString &name, float32 defaultValue) const
{
    return m_Params.GetFloat(name, defaultValue);
}

bool PCGAsset::LoadParamCollection(const TEString &path)
{
    PCGParamCollection col;
    if (!col.LoadFromFile(path))
        return false;
    for (auto it = col.Params.GetAll().begin(); it != col.Params.GetAll().end(); ++it)
    {
        m_Params.SetFloat(it->first, it->second.FloatValue, it->second.MinValue, it->second.MaxValue);
    }
    return true;
}
