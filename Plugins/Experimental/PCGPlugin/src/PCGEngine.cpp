#include "PreRequisites.h"
#include "PCGEngine.hpp"
#include "DataAsset.hpp"
#include "Utils/TEFileSystem.hpp"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

// ============================================================================
// PCGNoise — Deterministic Hash, PRNG, Value Noise & FBM
// ============================================================================

uint32 PCGNoise::Hash(uint32 x, uint32 y, uint32 seed)
{
    uint32 h = seed ^ 0x9E3779B9u;
    h ^= x * 0x85EBCA6Bu;
    h = (h ^ (h >> 13)) * 0xC2B2AE35u;
    h ^= y * 0x27D4EB2Fu;
    h = (h ^ (h >> 15)) * 0x165667B1u;
    return h ^ (h >> 16);
}

float32 PCGNoise::Rand01(uint32 &state)
{
    // Xorshift32
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<float32>(state & 0x00FFFFFFu) / 16777216.0f;
}

static float32 PCGLerp(float32 a, float32 b, float32 t) { return a + (b - a) * t; }

static float32 PCGSmooth(float32 t) { return t * t * (3.0f - 2.0f * t); }

float32 PCGNoise::ValueNoise2D(float32 x, float32 y, uint32 seed)
{
    int32 xi = static_cast<int32>(floorf(x));
    int32 yi = static_cast<int32>(floorf(y));
    float32 xf = x - static_cast<float32>(xi);
    float32 yf = y - static_cast<float32>(yi);

    float32 u = PCGSmooth(xf);
    float32 v = PCGSmooth(yf);

    auto corner = [seed](int32 cx, int32 cy) -> float32
    {
        uint32 h = Hash(static_cast<uint32>(cx), static_cast<uint32>(cy), seed);
        return static_cast<float32>(h & 0x00FFFFFFu) / 16777216.0f;
    };

    float32 n00 = corner(xi, yi);
    float32 n10 = corner(xi + 1, yi);
    float32 n01 = corner(xi, yi + 1);
    float32 n11 = corner(xi + 1, yi + 1);

    return PCGLerp(PCGLerp(n00, n10, u), PCGLerp(n01, n11, u), v);
}

float32 PCGNoise::FBMNoise2D(float32 x, float32 y, uint32 seed, int32 octaves, float32 lacunarity, float32 gain)
{
    if (octaves < 1)
        octaves = 1;
    if (octaves > 6)
        octaves = 6;

    float32 sum = 0.0f;
    float32 amp = 1.0f;
    float32 freq = 1.0f;
    float32 norm = 0.0f;

    for (int32 i = 0; i < octaves; ++i)
    {
        sum += ValueNoise2D(x * freq, y * freq, seed + static_cast<uint32>(i) * 1013u) * amp;
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }

    return (norm > 0.0f) ? (sum / norm) : 0.0f;
}

// ============================================================================
// PCGGridLayer — Flat DOD Cell Grid + 8-Neighbor Bitmask Auto-Tiler
// ============================================================================

void PCGGridLayer::Resize(int32 width, int32 height)
{
    m_Width = (width > 0) ? width : 0;
    m_Height = (height > 0) ? height : 0;
    m_Cells.Clear();
    size_t total = static_cast<size_t>(m_Width) * static_cast<size_t>(m_Height);
    m_Cells.Reserve(total);
    for (size_t i = 0; i < total; ++i)
    {
        m_Cells.Add(PCGCell{});
    }
}

void PCGGridLayer::Clear()
{
    m_Width = 0;
    m_Height = 0;
    m_Cells.Clear();
}

void PCGGridLayer::ApplyAutoTileRules(const TEArray<PCGAutoTileRule> &rules)
{
    if (m_Width <= 0 || m_Height <= 0)
        return;

    const int32 dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    const int32 dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    const uint8 bits[8] = {PCGMask_N, PCGMask_NE, PCGMask_E, PCGMask_SE, PCGMask_S, PCGMask_SW, PCGMask_W, PCGMask_NW};

    for (int32 y = 0; y < m_Height; ++y)
    {
        for (int32 x = 0; x < m_Width; ++x)
        {
            PCGCell &cell = At(x, y);
            uint8 mask = 0;
            int32 minDelta = 99;
            int32 maxDelta = -99;

            for (int32 dir = 0; dir < 8; ++dir)
            {
                int32 nx = x + dx[dir];
                int32 ny = y + dy[dir];
                if (IsValid(nx, ny))
                {
                    const PCGCell &nb = At(nx, ny);
                    if (nb.CellType == cell.CellType && nb.Elevation >= cell.Elevation)
                        mask |= bits[dir];

                    // Cardinal elevation delta check (N, E, S, W)
                    if ((dir & 1) == 0)
                    {
                        int32 delta = nb.Elevation - cell.Elevation;
                        if (delta < minDelta)
                            minDelta = delta;
                        if (delta > maxDelta)
                            maxDelta = delta;
                    }
                }
            }

            if (minDelta == 99)
                minDelta = 0;
            if (maxDelta == -99)
                maxDelta = 0;

            cell.NeighborMask = mask;
            cell.ResolvedTileTag = (cell.CellType == 0) ? "Air" : "Center";

            for (size_t r = 0; r < rules.Size(); ++r)
            {
                const PCGAutoTileRule &rule = rules[r];
                if (rule.TargetCellType != cell.CellType)
                    continue;
                if ((mask & rule.RequiredMask) != rule.RequiredMask)
                    continue;
                if ((mask & rule.ForbiddenMask) != 0)
                    continue;
                if (minDelta < rule.MinElevDelta || maxDelta > rule.MaxElevDelta)
                    continue;

                cell.ResolvedTileTag = rule.OutputTileTag;
                cell.TagFlags |= rule.SetFlags;
                break;
            }
        }
    }
}

int32 PCGGridLayer::PlaceStairsBetweenElevations(uint32 seed, int32 maxStairs)
{
    if (m_Width <= 2 || m_Height <= 2 || maxStairs <= 0)
        return 0;

    int32 placed = 0;
    uint32 rng = seed ^ 0x51A12345u;

    for (int32 y = 1; y < m_Height - 1 && placed < maxStairs; ++y)
    {
        for (int32 x = 1; x < m_Width - 1 && placed < maxStairs; ++x)
        {
            PCGCell &c = At(x, y);
            if (c.CellType == 0)
                continue;

            const PCGCell &north = At(x, y - 1);
            const PCGCell &south = At(x, y + 1);
            if (north.CellType == c.CellType && south.CellType == c.CellType && north.Elevation == c.Elevation + 1 &&
                south.Elevation == c.Elevation)
            {
                if (PCGNoise::Rand01(rng) < 0.25f)
                {
                    c.TagFlags |= (PCGCellFlag_Stair | PCGCellFlag_Walkable);
                    c.ResolvedTileTag = "Stair_N";
                    ++placed;
                }
            }
        }
    }

    return placed;
}

TEArray<PCGAutoTileRule> PCGGridLayer::CreateDefaultTopDownRules()
{
    TEArray<PCGAutoTileRule> rules;

    // Cliff face (south neighbor has lower elevation)
    PCGAutoTileRule cliff;
    cliff.Name = "Cliff_South";
    cliff.TargetCellType = 1;
    cliff.ForbiddenMask = PCGMask_S;
    cliff.MinElevDelta = -99;
    cliff.MaxElevDelta = -1;
    cliff.OutputTileTag = "Cliff_S";
    cliff.SetFlags = PCGCellFlag_Cliff | PCGCellFlag_Solid;
    rules.Add(cliff);

    // Outer Corners
    PCGAutoTileRule nw;
    nw.Name = "OuterCorner_NW";
    nw.TargetCellType = 1;
    nw.RequiredMask = PCGMask_E | PCGMask_S;
    nw.ForbiddenMask = PCGMask_N | PCGMask_W;
    nw.OutputTileTag = "OuterCorner_NW";
    nw.SetFlags = PCGCellFlag_Walkable;
    rules.Add(nw);

    PCGAutoTileRule ne;
    ne.Name = "OuterCorner_NE";
    ne.TargetCellType = 1;
    ne.RequiredMask = PCGMask_W | PCGMask_S;
    ne.ForbiddenMask = PCGMask_N | PCGMask_E;
    ne.OutputTileTag = "OuterCorner_NE";
    ne.SetFlags = PCGCellFlag_Walkable;
    rules.Add(ne);

    // Inner Corner
    PCGAutoTileRule innerSE;
    innerSE.Name = "InnerCorner_SE";
    innerSE.TargetCellType = 1;
    innerSE.RequiredMask = PCGMask_N | PCGMask_E | PCGMask_S | PCGMask_W;
    innerSE.ForbiddenMask = PCGMask_SE;
    innerSE.OutputTileTag = "InnerCorner_SE";
    innerSE.SetFlags = PCGCellFlag_Walkable;
    rules.Add(innerSE);

    // Walkable interior
    PCGAutoTileRule interior;
    interior.Name = "Ground_Interior";
    interior.TargetCellType = 1;
    interior.RequiredMask = PCGMask_N | PCGMask_E | PCGMask_S | PCGMask_W;
    interior.OutputTileTag = "Ground_Center";
    interior.SetFlags = PCGCellFlag_Walkable;
    rules.Add(interior);

    return rules;
}

TEArray<PCGAutoTileRule> PCGGridLayer::CreateDefaultSideScrollerRules()
{
    TEArray<PCGAutoTileRule> rules;

    // Left Ledge
    PCGAutoTileRule ledgeL;
    ledgeL.Name = "Ledge_Left";
    ledgeL.TargetCellType = 1;
    ledgeL.RequiredMask = PCGMask_E | PCGMask_S;
    ledgeL.ForbiddenMask = PCGMask_N | PCGMask_W;
    ledgeL.OutputTileTag = "Ledge_Left";
    ledgeL.SetFlags = PCGCellFlag_Solid | PCGCellFlag_Ledge | PCGCellFlag_Walkable;
    rules.Add(ledgeL);

    // Right Ledge
    PCGAutoTileRule ledgeR;
    ledgeR.Name = "Ledge_Right";
    ledgeR.TargetCellType = 1;
    ledgeR.RequiredMask = PCGMask_W | PCGMask_S;
    ledgeR.ForbiddenMask = PCGMask_N | PCGMask_E;
    ledgeR.OutputTileTag = "Ledge_Right";
    ledgeR.SetFlags = PCGCellFlag_Solid | PCGCellFlag_Ledge | PCGCellFlag_Walkable;
    rules.Add(ledgeR);

    // Ground Surface
    PCGAutoTileRule surface;
    surface.Name = "Surface_Top";
    surface.TargetCellType = 1;
    surface.RequiredMask = PCGMask_S;
    surface.ForbiddenMask = PCGMask_N;
    surface.OutputTileTag = "Surface_Top";
    surface.SetFlags = PCGCellFlag_Solid | PCGCellFlag_Walkable;
    rules.Add(surface);

    // Ceiling / Overhang
    PCGAutoTileRule overhang;
    overhang.Name = "Overhang_Bottom";
    overhang.TargetCellType = 1;
    overhang.RequiredMask = PCGMask_N;
    overhang.ForbiddenMask = PCGMask_S;
    overhang.OutputTileTag = "Overhang_Bottom";
    overhang.SetFlags = PCGCellFlag_Solid;
    rules.Add(overhang);

    // One-Way Platform (floating thin tile)
    PCGAutoTileRule oneWay;
    oneWay.Name = "Platform_OneWay";
    oneWay.TargetCellType = 1;
    oneWay.ForbiddenMask = PCGMask_N | PCGMask_S;
    oneWay.OutputTileTag = "Platform_OneWay";
    oneWay.SetFlags = PCGCellFlag_OneWay | PCGCellFlag_Walkable;
    rules.Add(oneWay);

    return rules;
}

// ============================================================================
// PCGParamContainer & PCGParamCollection
// ============================================================================

void PCGParamContainer::SetFloat(const TEString &name, float32 value, float32 minVal, float32 maxVal)
{
    PCGParamEntry entry;
    entry.Name = name;
    entry.Type = EPCGParamType::Float;
    entry.FloatValue = value;
    entry.MinValue = minVal;
    entry.MaxValue = maxVal;
    m_Params[name] = entry;
}

float32 PCGParamContainer::GetFloat(const TEString &name, float32 defaultVal) const
{
    const PCGParamEntry *found = m_Params.Find(name);
    if (!found)
        return defaultVal;
    if (found->Type == EPCGParamType::Int)
        return static_cast<float32>(found->IntValue);
    if (found->Type == EPCGParamType::Bool)
        return found->BoolValue ? 1.0f : 0.0f;
    return found->FloatValue;
}

void PCGParamContainer::SetInt(const TEString &name, int32 value)
{
    PCGParamEntry entry;
    entry.Name = name;
    entry.Type = EPCGParamType::Int;
    entry.IntValue = value;
    entry.FloatValue = static_cast<float32>(value);
    m_Params[name] = entry;
}

int32 PCGParamContainer::GetInt(const TEString &name, int32 defaultVal) const
{
    const PCGParamEntry *found = m_Params.Find(name);
    if (!found)
        return defaultVal;
    return (found->Type == EPCGParamType::Int) ? found->IntValue : static_cast<int32>(found->FloatValue);
}

void PCGParamContainer::SetBool(const TEString &name, bool value)
{
    PCGParamEntry entry;
    entry.Name = name;
    entry.Type = EPCGParamType::Bool;
    entry.BoolValue = value;
    entry.FloatValue = value ? 1.0f : 0.0f;
    m_Params[name] = entry;
}

bool PCGParamContainer::GetBool(const TEString &name, bool defaultVal) const
{
    const PCGParamEntry *found = m_Params.Find(name);
    if (!found)
        return defaultVal;
    return (found->Type == EPCGParamType::Bool) ? found->BoolValue : (found->FloatValue != 0.0f);
}

void PCGParamContainer::SetString(const TEString &name, const TEString &value)
{
    PCGParamEntry entry;
    entry.Name = name;
    entry.Type = EPCGParamType::String;
    entry.StringValue = value;
    m_Params[name] = entry;
}

TEString PCGParamContainer::GetString(const TEString &name, const TEString &defaultVal) const
{
    const PCGParamEntry *found = m_Params.Find(name);
    return found ? found->StringValue : defaultVal;
}

void PCGParamContainer::SetVec2(const TEString &name, const TEVector2 &value)
{
    PCGParamEntry entry;
    entry.Name = name;
    entry.Type = EPCGParamType::Vector2;
    entry.Vec2Value = value;
    m_Params[name] = entry;
}

TEVector2 PCGParamContainer::GetVec2(const TEString &name, const TEVector2 &defaultVal) const
{
    const PCGParamEntry *found = m_Params.Find(name);
    return (found && found->Type == EPCGParamType::Vector2) ? found->Vec2Value : defaultVal;
}

bool PCGParamContainer::HasParam(const TEString &name) const { return m_Params.Find(name) != nullptr; }

bool PCGParamCollection::SaveToFile(const TEString &path) const
{
    DataAsset dataAsset(Name, "PCGParamCollection");
    for (auto it = Params.GetAll().begin(); it != Params.GetAll().end(); ++it)
    {
        const PCGParamEntry &e = it->second;
        switch (e.Type)
        {
        case EPCGParamType::Float:
            dataAsset.SetFloat(it->first, e.FloatValue);
            break;
        case EPCGParamType::Int:
            dataAsset.SetInt(it->first, e.IntValue);
            break;
        case EPCGParamType::Bool:
            dataAsset.SetBool(it->first, e.BoolValue);
            break;
        case EPCGParamType::String:
            dataAsset.SetString(it->first, e.StringValue);
            break;
        case EPCGParamType::Vector2:
            dataAsset.SetVector2(it->first, e.Vec2Value);
            break;
        }
    }
    if (!dataAsset.SaveToFile(path))
        return false;

    if (!Triggers.IsEmpty())
    {
        TEString content = TEFileSystem::ReadAllText(path);
        for (size_t i = 0; i < Triggers.Size(); ++i)
            content += "Trigger: " + Triggers[i] + "\n";
        return TEFileSystem::WriteAllText(path, content);
    }
    return true;
}

bool PCGParamCollection::LoadFromFile(const TEString &path)
{
    DataAsset dataAsset;
    if (!dataAsset.LoadFromFile(path))
        return false;

    Params.Clear();
    Triggers.Clear();
    if (!dataAsset.GetName().IsEmpty())
        Name = dataAsset.GetName();

    for (const auto &[key, val] : dataAsset.GetAllProperties())
    {
        switch (val.Type)
        {
        case EDataPropertyType::Float:
            Params.SetFloat(key, val.FloatVal);
            break;
        case EDataPropertyType::Double:
            Params.SetFloat(key, static_cast<float32>(val.DoubleVal));
            break;
        case EDataPropertyType::Int:
            Params.SetInt(key, val.IntVal);
            break;
        case EDataPropertyType::Int64:
            Params.SetInt(key, static_cast<int32>(val.Int64Val));
            break;
        case EDataPropertyType::Bool:
            Params.SetBool(key, val.BoolVal);
            break;
        case EDataPropertyType::String:
            Params.SetString(key, val.GetStringVal());
            break;
        case EDataPropertyType::Vector2:
            Params.SetVec2(key, val.Vec2Val);
            break;
        default:
            break;
        }
    }

    TEFileSystem::ForEachLine(path,
                              [this](const TEString &line) -> bool
                              {
                                  const TEString trimmed = line.Trim();
                                  if (trimmed.StartsWith("Trigger:"))
                                      Triggers.Add(trimmed.Substr(8).Trim());
                                  return true;
                              });
    return true;
}

// ============================================================================
// PCGEngine — Core Generators, Filters, Biomes & Serialization
// ============================================================================

void PCGEngine::GenerateGrid(const PCGAssetConfig &cfg, PCGPointData &outPoints)
{
    PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    float32 spacing = (cfg.Spacing > 4.0f) ? cfg.Spacing : 4.0f;
    uint32 rng = cfg.Seed ^ 0xA1B2C3D4u;

    outPoints.Clear();
    outPoints.Reserve(static_cast<size_t>(prof.MaxPoints));

    for (float32 y = cfg.BoundsMin.y; y <= cfg.BoundsMax.y; y += spacing)
    {
        for (float32 x = cfg.BoundsMin.x; x <= cfg.BoundsMax.x; x += spacing)
        {
            if (static_cast<int32>(outPoints.GetCount()) >= prof.MaxPoints)
                return;

            float32 jx = (PCGNoise::Rand01(rng) * 2.0f - 1.0f) * spacing * cfg.Jitter;
            float32 jy = (PCGNoise::Rand01(rng) * 2.0f - 1.0f) * spacing * cfg.Jitter;

            PCGPoint pt;
            pt.Position = TEVector2(x + jx, y + jy);
            pt.RotationDeg = PCGNoise::Rand01(rng) * 360.0f;
            pt.Scale = 0.8f + PCGNoise::Rand01(rng) * 0.4f;
            pt.Seed = rng;
            pt.Tag = "GridProp";
            outPoints.Add(pt);
        }
    }
}

void PCGEngine::RandomScatter(const PCGAssetConfig &cfg, PCGPointData &outPoints)
{
    PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 count = (cfg.TargetCount < prof.MaxPoints) ? cfg.TargetCount : prof.MaxPoints;
    if (count < 0)
        count = 0;

    uint32 rng = cfg.Seed ^ 0xDEADBEEFu;
    outPoints.Clear();
    outPoints.Reserve(static_cast<size_t>(count));

    float32 w = cfg.BoundsMax.x - cfg.BoundsMin.x;
    float32 h = cfg.BoundsMax.y - cfg.BoundsMin.y;

    for (int32 i = 0; i < count; ++i)
    {
        PCGPoint pt;
        pt.Position.x = cfg.BoundsMin.x + PCGNoise::Rand01(rng) * w;
        pt.Position.y = cfg.BoundsMin.y + PCGNoise::Rand01(rng) * h;
        pt.RotationDeg = PCGNoise::Rand01(rng) * 360.0f;
        pt.Scale = 0.75f + PCGNoise::Rand01(rng) * 0.5f;
        pt.Seed = rng;
        pt.Tag = "ScatterProp";
        outPoints.Add(pt);
    }
}

void PCGEngine::PoissonDisk(const PCGAssetConfig &cfg, PCGPointData &outPoints)
{
    PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 maxCount = (cfg.TargetCount < prof.MaxPoints) ? cfg.TargetCount : prof.MaxPoints;
    float32 minDist = (cfg.Spacing > 6.0f) ? cfg.Spacing : 6.0f;
    float32 minDistSq = minDist * minDist;

    uint32 rng = cfg.Seed ^ 0x55AA1234u;
    outPoints.Clear();
    outPoints.Reserve(static_cast<size_t>(maxCount));

    float32 w = cfg.BoundsMax.x - cfg.BoundsMin.x;
    float32 h = cfg.BoundsMax.y - cfg.BoundsMin.y;
    int32 maxAttempts = maxCount * 6;

    for (int32 attempt = 0; attempt < maxAttempts && static_cast<int32>(outPoints.GetCount()) < maxCount; ++attempt)
    {
        TEVector2 cand(cfg.BoundsMin.x + PCGNoise::Rand01(rng) * w, cfg.BoundsMin.y + PCGNoise::Rand01(rng) * h);
        bool ok = true;
        const TEArray<PCGPoint> &pts = outPoints.GetPoints();
        for (size_t i = 0; i < pts.Size(); ++i)
        {
            float32 dx = pts[i].Position.x - cand.x;
            float32 dy = pts[i].Position.y - cand.y;
            if ((dx * dx + dy * dy) < minDistSq)
            {
                ok = false;
                break;
            }
        }

        if (ok)
        {
            PCGPoint pt;
            pt.Position = cand;
            pt.RotationDeg = PCGNoise::Rand01(rng) * 360.0f;
            pt.Scale = 0.85f + PCGNoise::Rand01(rng) * 0.35f;
            pt.Seed = rng;
            pt.Tag = "PoissonProp";
            outPoints.Add(pt);
        }
    }
}

void PCGEngine::GenerateOpenWorldChunk(const PCGAssetConfig &cfg, int32 chunkX, int32 chunkY, PCGExecutionResult &out)
{
    PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 gw = (cfg.GridWidth < prof.MaxGridSize) ? cfg.GridWidth : prof.MaxGridSize;
    int32 gh = (cfg.GridHeight < prof.MaxGridSize) ? cfg.GridHeight : prof.MaxGridSize;
    int32 octaves = (cfg.NoiseOctaves < prof.MaxNoiseOctaves) ? cfg.NoiseOctaves : prof.MaxNoiseOctaves;

    out.Grid.Resize(gw, gh);
    float32 chunkWorldW = cfg.BoundsMax.x - cfg.BoundsMin.x;
    float32 chunkWorldH = cfg.BoundsMax.y - cfg.BoundsMin.y;
    float32 originX = static_cast<float32>(chunkX) * chunkWorldW;
    float32 originY = static_cast<float32>(chunkY) * chunkWorldH;

    for (int32 y = 0; y < gh; ++y)
    {
        for (int32 x = 0; x < gw; ++x)
        {
            float32 wx = originX + (static_cast<float32>(x) / static_cast<float32>(gw)) * chunkWorldW;
            float32 wy = originY + (static_cast<float32>(y) / static_cast<float32>(gh)) * chunkWorldH;
            float32 n = PCGNoise::FBMNoise2D(wx * cfg.NoiseFrequency, wy * cfg.NoiseFrequency, cfg.Seed, octaves);

            PCGCell &c = out.Grid.At(x, y);
            if (n < 0.28f)
            {
                c.CellType = 2; // Water
                c.Elevation = 0;
                c.TagFlags = PCGCellFlag_Liquid;
            }
            else if (n < 0.62f)
            {
                c.CellType = 1; // Plains / Forest
                c.Elevation = 1;
                c.TagFlags = PCGCellFlag_Walkable;
            }
            else
            {
                c.CellType = 1; // Highland / Cliff plateau
                c.Elevation = 2;
                c.TagFlags = PCGCellFlag_Walkable;
            }
        }
    }

    TEArray<PCGAutoTileRule> rules =
        cfg.AutoTileRules.IsEmpty() ? PCGGridLayer::CreateDefaultTopDownRules() : cfg.AutoTileRules;
    out.Grid.ApplyAutoTileRules(rules);
    out.Grid.PlaceStairsBetweenElevations(
        PCGNoise::Hash(static_cast<uint32>(chunkX), static_cast<uint32>(chunkY), cfg.Seed), 6);

    // Also scatter deterministic props inside this chunk
    PCGAssetConfig chunkCfg = cfg;
    chunkCfg.Seed = PCGNoise::Hash(static_cast<uint32>(chunkX), static_cast<uint32>(chunkY), cfg.Seed);
    PoissonDisk(chunkCfg, out.Points);
}

void PCGEngine::GenerateLinearLevel(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    out.Rooms.Clear();
    out.Points.Clear();
    int32 count = (cfg.RoomCount > 2) ? cfg.RoomCount : 2;
    if (count > 24)
        count = 24;

    uint32 rng = cfg.Seed ^ 0x13572468u;
    TEVector2 cursor(cfg.BoundsMin.x + 80.0f, (cfg.BoundsMin.y + cfg.BoundsMax.y) * 0.5f);
    float32 stepX = (cfg.BoundsMax.x - cfg.BoundsMin.x - 160.0f) / static_cast<float32>(count - 1);

    for (int32 i = 0; i < count; ++i)
    {
        PCGRoomDef room;
        room.Id = i;
        if (i == 0)
            room.Role = "Start";
        else if (i == count - 1)
            room.Role = "Boss";
        else if (i == count / 2)
            room.Role = "Treasure";
        else
            room.Role = "Combat";

        float32 jitterY = (PCGNoise::Rand01(rng) * 2.0f - 1.0f) * 70.0f;
        room.Center = TEVector2(cursor.x + stepX * static_cast<float32>(i), cursor.y + jitterY);
        room.Size = TEVector2(65.0f + PCGNoise::Rand01(rng) * 35.0f, 55.0f + PCGNoise::Rand01(rng) * 35.0f);
        room.ConnectedToId = (i > 0) ? (i - 1) : -1;
        out.Rooms.Add(room);

        // Emit room center anchor point
        PCGPoint pt;
        pt.Position = room.Center;
        pt.Scale = 1.0f;
        pt.Tag = room.Role;
        pt.Seed = rng;
        out.Points.Add(pt);
    }
}

void PCGEngine::GenerateSideScroller(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 gw = (cfg.GridWidth < prof.MaxGridSize) ? cfg.GridWidth : prof.MaxGridSize;
    int32 gh = (cfg.GridHeight < prof.MaxGridSize) ? cfg.GridHeight : prof.MaxGridSize;
    if (gw < 8)
        gw = 8;
    if (gh < 8)
        gh = 8;

    out.Grid.Resize(gw, gh);
    uint32 rng = cfg.Seed ^ 0xCAFEBABEu;

    // 1D heightmap for ground surface + floating one-way platforms
    for (int32 x = 0; x < gw; ++x)
    {
        float32 n = PCGNoise::FBMNoise2D(static_cast<float32>(x) * 0.12f, 0.5f, cfg.Seed, 2);
        int32 groundY = static_cast<int32>(static_cast<float32>(gh) * (0.55f + n * 0.25f));
        if (groundY >= gh - 1)
            groundY = gh - 2;

        for (int32 y = groundY; y < gh; ++y)
        {
            PCGCell &c = out.Grid.At(x, y);
            c.CellType = 1;
            c.Elevation = 1;
            c.TagFlags = PCGCellFlag_Solid;
        }
    }

    // Add jumpable floating one-way platforms
    int32 numPlatforms = static_cast<int32>(static_cast<float32>(gw) * cfg.PlatformDensity * 0.35f);
    for (int32 p = 0; p < numPlatforms; ++p)
    {
        int32 px = 2 + static_cast<int32>(PCGNoise::Rand01(rng) * static_cast<float32>(gw - 6));
        int32 py = 2 + static_cast<int32>(PCGNoise::Rand01(rng) * static_cast<float32>(gh / 2));
        int32 plen = 3 + static_cast<int32>(PCGNoise::Rand01(rng) * 4.0f);
        for (int32 dx = 0; dx < plen && (px + dx) < gw - 1; ++dx)
        {
            PCGCell &c = out.Grid.At(px + dx, py);
            c.CellType = 1;
            c.Elevation = 1;
            c.TagFlags = PCGCellFlag_OneWay | PCGCellFlag_Walkable;
        }
    }

    TEArray<PCGAutoTileRule> rules =
        cfg.AutoTileRules.IsEmpty() ? PCGGridLayer::CreateDefaultSideScrollerRules() : cfg.AutoTileRules;
    out.Grid.ApplyAutoTileRules(rules);
}

void PCGEngine::FilterByNoise(PCGPointData &points, uint32 seed, float32 frequency, int32 octaves, float32 threshold)
{
    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    size_t i = 0;
    while (i < pts.Size())
    {
        float32 n = PCGNoise::FBMNoise2D(pts[i].Position.x * frequency, pts[i].Position.y * frequency, seed, octaves);
        pts[i].Density = n;
        if (n < threshold)
        {
            points.RemoveAtSwap(i);
        }
        else
        {
            ++i;
        }
    }
}

void PCGEngine::ExcludeCircleRegion(PCGPointData &points, const TEVector2 &center, float32 radius)
{
    float32 rSq = radius * radius;
    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    size_t i = 0;
    while (i < pts.Size())
    {
        float32 dx = pts[i].Position.x - center.x;
        float32 dy = pts[i].Position.y - center.y;
        if ((dx * dx + dy * dy) <= rSq)
            points.RemoveAtSwap(i);
        else
            ++i;
    }
}

void PCGEngine::AssignBiomes(PCGPointData &points, uint32 seed, float32 frequency, const TEArray<PCGBiomeDef> &biomes)
{
    if (biomes.IsEmpty())
        return;

    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        float32 n =
            PCGNoise::FBMNoise2D(pts[i].Position.x * frequency, pts[i].Position.y * frequency, seed ^ 0x777u, 2);
        int32 assigned = 0;
        for (size_t b = 0; b < biomes.Size(); ++b)
        {
            if (n >= biomes[b].MinNoise && n <= biomes[b].MaxNoise)
            {
                assigned = static_cast<int32>(b);
                break;
            }
        }
        pts[i].BiomeIndex = assigned;
    }
}

void PCGEngine::GenerateNoiseTexture(const PCGAssetConfig &cfg, int32 width, int32 height, PCGTextureMask &outMask)
{
    PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 w = (width < prof.MaxGridSize) ? width : prof.MaxGridSize;
    int32 h = (height < prof.MaxGridSize) ? height : prof.MaxGridSize;
    if (w < 4)
        w = 4;
    if (h < 4)
        h = 4;

    int32 octaves = (cfg.NoiseOctaves < prof.MaxNoiseOctaves) ? cfg.NoiseOctaves : prof.MaxNoiseOctaves;
    outMask.Width = w;
    outMask.Height = h;
    outMask.AlphaValues.Clear();
    outMask.AlphaValues.Reserve(static_cast<size_t>(w * h));

    float32 bw = cfg.BoundsMax.x - cfg.BoundsMin.x;
    float32 bh = cfg.BoundsMax.y - cfg.BoundsMin.y;

    for (int32 y = 0; y < h; ++y)
    {
        for (int32 x = 0; x < w; ++x)
        {
            float32 wx = cfg.BoundsMin.x + (static_cast<float32>(x) / static_cast<float32>(w)) * bw;
            float32 wy = cfg.BoundsMin.y + (static_cast<float32>(y) / static_cast<float32>(h)) * bh;
            float32 n = PCGNoise::FBMNoise2D(wx * cfg.NoiseFrequency, wy * cfg.NoiseFrequency, cfg.Seed, octaves);
            outMask.AlphaValues.Add(n);
        }
    }
}

void PCGEngine::FilterByAlphaMask(PCGPointData &points, const PCGTextureMask &mask, const TEVector2 &boundsMin,
                                  const TEVector2 &boundsMax, float32 threshold)
{
    if (!mask.IsValid())
        return;

    float32 bw = boundsMax.x - boundsMin.x;
    float32 bh = boundsMax.y - boundsMin.y;
    if (bw <= 0.0001f || bh <= 0.0001f)
        return;

    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    size_t i = 0;
    while (i < pts.Size())
    {
        float32 u = (pts[i].Position.x - boundsMin.x) / bw;
        float32 v = (pts[i].Position.y - boundsMin.y) / bh;
        float32 alpha = mask.SampleBilinear(u, v);
        pts[i].Density *= alpha;
        if (alpha < threshold)
            points.RemoveAtSwap(i);
        else
            ++i;
    }
}

// ============================================================================
// PCGModeRegistry — Extensible Data-Driven Generation Modes (Zero Hardcoding)
// ============================================================================

static void PCGMode_Scatter(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    if (cfg.GeneratorMode == EPCGGeneratorMode::Grid)
        PCGEngine::GenerateGrid(cfg, out.Points);
    else if (cfg.GeneratorMode == EPCGGeneratorMode::RandomScatter)
        PCGEngine::RandomScatter(cfg, out.Points);
    else
        PCGEngine::PoissonDisk(cfg, out.Points);
}

static void PCGMode_OpenWorldChunk(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    PCGEngine::GenerateOpenWorldChunk(cfg, cfg.ChunkX, cfg.ChunkY, out);
}

static void PCGMode_LinearLevel(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    PCGEngine::GenerateLinearLevel(cfg, out);
}

static void PCGMode_SideScroller(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    PCGEngine::GenerateSideScroller(cfg, out);
}

PCGModeRegistry::PCGModeRegistry()
{
    RegisterMode("Scatter", &PCGMode_Scatter);
    RegisterMode("OpenWorldChunk", &PCGMode_OpenWorldChunk);
    RegisterMode("LinearLevel", &PCGMode_LinearLevel);
    RegisterMode("SideScroller", &PCGMode_SideScroller);
}

PCGModeRegistry &PCGModeRegistry::Get()
{
    static PCGModeRegistry s_Instance;
    return s_Instance;
}

void PCGModeRegistry::RegisterMode(const TEString &modeId, PCGModeFunc fn)
{
    if (!modeId.IsEmpty() && fn != nullptr)
        m_Modes[modeId] = fn;
}

PCGModeFunc PCGModeRegistry::FindMode(const TEString &modeId) const
{
    const PCGModeFunc *found = m_Modes.Find(modeId);
    return found ? *found : nullptr;
}

TEArray<TEString> PCGModeRegistry::GetRegisteredModes() const
{
    TEArray<TEString> result;
    for (auto it = m_Modes.begin(); it != m_Modes.end(); ++it)
        result.Add(it->first);
    return result;
}

void PCGEngine::Execute(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    out.Points.Clear();
    out.Grid.Clear();
    out.Rooms.Clear();
    out.NoiseTexture.AlphaValues.Clear();
    out.NoiseTexture.Width = 0;
    out.NoiseTexture.Height = 0;

    PCGModeFunc modeFn = PCGModeRegistry::Get().FindMode(cfg.ModeId);
    if (modeFn != nullptr)
    {
        modeFn(cfg, out);
    }
    else
    {
        // Fallback to registered "Scatter" if a custom mode hasn't been registered yet
        PCGMode_Scatter(cfg, out);
    }

    if (cfg.UseNoiseTextureMask)
    {
        GenerateNoiseTexture(cfg, cfg.GridWidth, cfg.GridHeight, out.NoiseTexture);
        if (out.Points.GetCount() > 0)
            FilterByAlphaMask(out.Points, out.NoiseTexture, cfg.BoundsMin, cfg.BoundsMax, cfg.AlphaMaskThreshold);
    }
    else if (cfg.NoiseThreshold > 0.0f && out.Points.GetCount() > 0 && cfg.ModeId != "LinearLevel")
    {
        PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
        int32 oct = (cfg.NoiseOctaves < prof.MaxNoiseOctaves) ? cfg.NoiseOctaves : prof.MaxNoiseOctaves;
        FilterByNoise(out.Points, cfg.Seed, cfg.NoiseFrequency, oct, cfg.NoiseThreshold);
    }

    for (size_t r = 0; r < cfg.Regions.Size(); ++r)
    {
        if (cfg.Regions[r].Exclude)
            ExcludeCircleRegion(out.Points, cfg.Regions[r].Center, cfg.Regions[r].Radius);
    }

    if (!cfg.Biomes.IsEmpty() && out.Points.GetCount() > 0)
    {
        AssignBiomes(out.Points, cfg.Seed, cfg.NoiseFrequency, cfg.Biomes);
    }
}

bool PCGEngine::SaveAssetToFile(const PCGAssetConfig &cfg, const TEString &path)
{
    TEString out = "PCGAsset: " + cfg.Name + "\n";
    out += "ModeId: " + cfg.ModeId + "\n";
    out += "GeneratorMode: " + TEString::FromInt(static_cast<int32>(cfg.GeneratorMode)) + "\n";
    out += "QualityTier: " + TEString::FromInt(static_cast<int32>(cfg.QualityTier)) + "\n";
    out += "Seed: " + TEString::FromInt(static_cast<int32>(cfg.Seed)) + "\n";
    out += "Chunk: " + TEString::FromInt(cfg.ChunkX) + "|" + TEString::FromInt(cfg.ChunkY) + "\n";
    out += "Bounds: " + TEString::FromFloat(cfg.BoundsMin.x, 2) + "|" + TEString::FromFloat(cfg.BoundsMin.y, 2) + "|" +
           TEString::FromFloat(cfg.BoundsMax.x, 2) + "|" + TEString::FromFloat(cfg.BoundsMax.y, 2) + "\n";
    out += "Spacing: " + TEString::FromFloat(cfg.Spacing, 2) + "\n";
    out += "TargetCount: " + TEString::FromInt(cfg.TargetCount) + "\n";
    out += "Noise: " + TEString::FromFloat(cfg.NoiseFrequency, 5) + "|" + TEString::FromInt(cfg.NoiseOctaves) + "|" +
           TEString::FromFloat(cfg.NoiseThreshold, 3) + "\n";
    out += "Grid: " + TEString::FromInt(cfg.GridWidth) + "|" + TEString::FromInt(cfg.GridHeight) + "\n";
    out += "RoomCount: " + TEString::FromInt(cfg.RoomCount) + "\n";

    if (!cfg.ParamCollectionPath.IsEmpty())
        out += "ParamCollection: " + cfg.ParamCollectionPath + "\n";

    for (size_t i = 0; i < cfg.Params.Size(); ++i)
    {
        out += "Param: " + cfg.Params[i].Name + "|" + TEString::FromFloat(cfg.Params[i].FloatValue, 4) + "|" +
               TEString::FromFloat(cfg.Params[i].MinValue, 4) + "|" + TEString::FromFloat(cfg.Params[i].MaxValue, 4) +
               "\n";
    }

    if (!cfg.TScriptCode.IsEmpty())
    {
        out += "---TSCRIPT---\n";
        out += cfg.TScriptCode;
    }

    return TEFileSystem::WriteAllText(path, out);
}

bool PCGEngine::LoadAssetFromFile(const TEString &path, PCGAssetConfig &outCfg)
{
    if (!TEFileSystem::Exists(path))
        return false;

    outCfg = PCGAssetConfig{};
    bool inScript = false;

    TEFileSystem::ForEachLine(
        path,
        [&outCfg, &inScript](const TEString &line) -> bool
        {
            TEString trimmed = line.Trim();
            if (trimmed == "---TSCRIPT---")
            {
                inScript = true;
                return true;
            }
            if (inScript)
            {
                outCfg.TScriptCode += line + "\n";
                return true;
            }
            if (trimmed.IsEmpty() || trimmed.StartsWith("#"))
                return true;

            if (trimmed.StartsWith("PCGAsset:"))
                outCfg.Name = trimmed.Substr(9).Trim();
            else if (trimmed.StartsWith("ModeId:"))
                outCfg.ModeId = trimmed.Substr(7).Trim();
            else if (trimmed.StartsWith("GeneratorMode:"))
                outCfg.GeneratorMode = static_cast<EPCGGeneratorMode>(atoi(trimmed.Substr(14).Trim().c_str()));
            else if (trimmed.StartsWith("QualityTier:"))
                outCfg.QualityTier = static_cast<EPCGQualityTier>(atoi(trimmed.Substr(12).Trim().c_str()));
            else if (trimmed.StartsWith("Seed:"))
                outCfg.Seed = static_cast<uint32>(strtoul(trimmed.Substr(5).Trim().c_str(), nullptr, 10));
            else if (trimmed.StartsWith("Spacing:"))
                outCfg.Spacing = static_cast<float32>(atof(trimmed.Substr(8).Trim().c_str()));
            else if (trimmed.StartsWith("TargetCount:"))
                outCfg.TargetCount = atoi(trimmed.Substr(12).Trim().c_str());
            else if (trimmed.StartsWith("RoomCount:"))
                outCfg.RoomCount = atoi(trimmed.Substr(10).Trim().c_str());
            else if (trimmed.StartsWith("ParamCollection:"))
                outCfg.ParamCollectionPath = trimmed.Substr(16).Trim();
            else if (trimmed.StartsWith("Grid:"))
            {
                TEArray<TEString> p = trimmed.Substr(5).Trim().Split('|');
                if (p.Size() >= 2)
                {
                    outCfg.GridWidth = atoi(p[0].c_str());
                    outCfg.GridHeight = atoi(p[1].c_str());
                }
            }
            else if (trimmed.StartsWith("Noise:"))
            {
                TEArray<TEString> p = trimmed.Substr(6).Trim().Split('|');
                if (p.Size() >= 3)
                {
                    outCfg.NoiseFrequency = static_cast<float32>(atof(p[0].c_str()));
                    outCfg.NoiseOctaves = atoi(p[1].c_str());
                    outCfg.NoiseThreshold = static_cast<float32>(atof(p[2].c_str()));
                }
            }
            else if (trimmed.StartsWith("Param:"))
            {
                TEArray<TEString> p = trimmed.Substr(6).Trim().Split('|');
                if (p.Size() >= 2)
                {
                    PCGParamEntry e;
                    e.Name = p[0].Trim();
                    e.FloatValue = static_cast<float32>(atof(p[1].c_str()));
                    if (p.Size() >= 3)
                        e.MinValue = static_cast<float32>(atof(p[2].c_str()));
                    if (p.Size() >= 4)
                        e.MaxValue = static_cast<float32>(atof(p[3].c_str()));
                    outCfg.Params.Add(e);
                }
            }
            return true;
        });

    return true;
}
