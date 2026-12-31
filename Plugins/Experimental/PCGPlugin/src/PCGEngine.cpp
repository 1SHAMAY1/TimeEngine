#include "PreRequisites.h"
#include "PCGEngine.hpp"
#include "AssetManager.hpp"
#include "DataAsset.hpp"
#include "EngineTypes/TETime.hpp"
#include "Log.h"
#include "Project/Project.hpp"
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
    if (state == 0u)
        state = 0x6D2B79F5u;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return TECast<float32>(state & 0x00FFFFFFu) / 16777216.0f;
}

static float32 PCGLerp(float32 a, float32 b, float32 t) { return a + (b - a) * t; }
static float32 PCGSmooth(float32 t) { return t * t * (3.0f - 2.0f * t); }

static float32 PCGDistToSegmentSq(const TEVector2 &p, const TEVector2 &a, const TEVector2 &b)
{
    const float32 abx = b.x - a.x;
    const float32 aby = b.y - a.y;
    const float32 lenSq = abx * abx + aby * aby;
    float32 t = 0.0f;
    if (lenSq > 1e-8f)
        t = ((p.x - a.x) * abx + (p.y - a.y) * aby) / lenSq;
    if (t < 0.0f)
        t = 0.0f;
    else if (t > 1.0f)
        t = 1.0f;
    const float32 dx = p.x - (a.x + abx * t);
    const float32 dy = p.y - (a.y + aby * t);
    return dx * dx + dy * dy;
}

static TEString PCGParentDir(const TEString &path)
{
    TEString norm = path.Replace("\\", "/");
    const int slash = norm.FindLast("/");
    if (slash < 0)
        return "";
    return norm.Substr(0, TECast<size_t>(slash));
}

static TEString PCGSanitizePipe(const TEString &s)
{
    TEString out;
    out.Reserve(s.Length());
    for (size_t i = 0; i < s.Length(); ++i)
    {
        const char ch = s[i];
        if (ch == '|' || ch == '\r' || ch == '\n')
            out += '_';
        else
            out += ch;
    }
    return out;
}

float32 PCGNoise::ValueNoise2D(float32 x, float32 y, uint32 seed)
{
    const int32 xi = TECast<int32>(floorf(x));
    const int32 yi = TECast<int32>(floorf(y));
    const float32 xf = x - TECast<float32>(xi);
    const float32 yf = y - TECast<float32>(yi);

    const float32 u = PCGSmooth(xf);
    const float32 v = PCGSmooth(yf);

    auto corner = [seed](int32 cx, int32 cy) -> float32
    {
        const uint32 h = Hash(TECast<uint32>(cx), TECast<uint32>(cy), seed);
        return TECast<float32>(h & 0x00FFFFFFu) / 16777216.0f;
    };

    const float32 n00 = corner(xi, yi);
    const float32 n10 = corner(xi + 1, yi);
    const float32 n01 = corner(xi, yi + 1);
    const float32 n11 = corner(xi + 1, yi + 1);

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
        sum += ValueNoise2D(x * freq, y * freq, seed + TECast<uint32>(i) * 1013u) * amp;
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
    const size_t total = TECast<size_t>(m_Width) * TECast<size_t>(m_Height);
    m_Cells.Reserve(total);
    for (size_t i = 0; i < total; ++i)
        m_Cells.Add(PCGCell{});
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
                const int32 nx = x + dx[dir];
                const int32 ny = y + dy[dir];
                if (IsValid(nx, ny))
                {
                    const PCGCell &nb = At(nx, ny);
                    if (nb.CellType == cell.CellType && nb.Elevation >= cell.Elevation)
                        mask |= bits[dir];

                    if ((dir & 1) == 0)
                    {
                        const int32 delta = nb.Elevation - cell.Elevation;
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
            if (cell.ResolvedTileTag.IsEmpty())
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

    PCGAutoTileRule cliff;
    cliff.Name = "Cliff_South";
    cliff.TargetCellType = 1;
    cliff.ForbiddenMask = PCGMask_S;
    cliff.MinElevDelta = -99;
    cliff.MaxElevDelta = -1;
    cliff.OutputTileTag = "Cliff_S";
    cliff.SetFlags = PCGCellFlag_Cliff | PCGCellFlag_Solid;
    rules.Add(cliff);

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

    PCGAutoTileRule innerSE;
    innerSE.Name = "InnerCorner_SE";
    innerSE.TargetCellType = 1;
    innerSE.RequiredMask = PCGMask_N | PCGMask_E | PCGMask_S | PCGMask_W;
    innerSE.ForbiddenMask = PCGMask_SE;
    innerSE.OutputTileTag = "InnerCorner_SE";
    innerSE.SetFlags = PCGCellFlag_Walkable;
    rules.Add(innerSE);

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

    PCGAutoTileRule ledgeL;
    ledgeL.Name = "Ledge_Left";
    ledgeL.TargetCellType = 1;
    ledgeL.RequiredMask = PCGMask_E | PCGMask_S;
    ledgeL.ForbiddenMask = PCGMask_N | PCGMask_W;
    ledgeL.OutputTileTag = "Ledge_Left";
    ledgeL.SetFlags = PCGCellFlag_Solid | PCGCellFlag_Ledge | PCGCellFlag_Walkable;
    rules.Add(ledgeL);

    PCGAutoTileRule ledgeR;
    ledgeR.Name = "Ledge_Right";
    ledgeR.TargetCellType = 1;
    ledgeR.RequiredMask = PCGMask_W | PCGMask_S;
    ledgeR.ForbiddenMask = PCGMask_N | PCGMask_E;
    ledgeR.OutputTileTag = "Ledge_Right";
    ledgeR.SetFlags = PCGCellFlag_Solid | PCGCellFlag_Ledge | PCGCellFlag_Walkable;
    rules.Add(ledgeR);

    PCGAutoTileRule surface;
    surface.Name = "Surface_Top";
    surface.TargetCellType = 1;
    surface.RequiredMask = PCGMask_S;
    surface.ForbiddenMask = PCGMask_N;
    surface.OutputTileTag = "Surface_Top";
    surface.SetFlags = PCGCellFlag_Solid | PCGCellFlag_Walkable;
    rules.Add(surface);

    PCGAutoTileRule overhang;
    overhang.Name = "Overhang_Bottom";
    overhang.TargetCellType = 1;
    overhang.RequiredMask = PCGMask_N;
    overhang.ForbiddenMask = PCGMask_S;
    overhang.OutputTileTag = "Overhang_Bottom";
    overhang.SetFlags = PCGCellFlag_Solid;
    rules.Add(overhang);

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
        return TECast<float32>(found->IntValue);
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
    entry.FloatValue = TECast<float32>(value);
    m_Params[name] = entry;
}

int32 PCGParamContainer::GetInt(const TEString &name, int32 defaultVal) const
{
    const PCGParamEntry *found = m_Params.Find(name);
    if (!found)
        return defaultVal;
    return (found->Type == EPCGParamType::Int) ? found->IntValue : TECast<int32>(found->FloatValue);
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
            Params.SetFloat(key, TECast<float32>(val.DoubleVal));
            break;
        case EDataPropertyType::Int:
            Params.SetInt(key, val.IntVal);
            break;
        case EDataPropertyType::Int64:
            Params.SetInt(key, TECast<int32>(val.Int64Val));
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
// PCGEngine — Path Resolution & Real Image Alpha Mask Loader
// ============================================================================

TEString PCGEngine::ResolveAssetPath(const TEString &assetPath, const TEString &ownerAssetPath)
{
    if (assetPath.IsEmpty())
        return "";

    TEString clean = assetPath.Replace("\\", "/").Trim();
    if (TEFileSystem::Exists(clean))
        return clean;

    if (!ownerAssetPath.IsEmpty())
    {
        const TEString ownerDir = PCGParentDir(ownerAssetPath);
        if (!ownerDir.IsEmpty())
        {
            const TEString relToOwner = ownerDir + "/" + clean;
            if (TEFileSystem::Exists(relToOwner))
                return relToOwner;
        }
    }

    const TEString assetDir = Project::GetAssetDirectory().Replace("\\", "/");
    if (!assetDir.IsEmpty())
    {
        TEString rel = clean;
        if (rel.StartsWith("./"))
            rel = rel.Substr(2);
        if (rel.StartsWith("Assets/", ESearchCase::IgnoreCase))
            rel = rel.Substr(7);
        const TEString cand = assetDir + "/" + rel;
        if (TEFileSystem::Exists(cand))
            return cand;
    }

    return clean;
}

bool PCGEngine::LoadAlphaMaskFromTexture(const TEString &texturePath, const TEString &ownerAssetPath,
                                         PCGTextureMask &outMask)
{
    if (texturePath.IsEmpty())
        return false;

    TEString resolved = ResolveAssetPath(texturePath, ownerAssetPath);
    if (!TEFileSystem::Exists(resolved))
        return false;

    // If pointing at a Texture .teasset descriptor, resolve its underlying Source image path
    if (resolved.EndsWith(".teasset", ESearchCase::IgnoreCase))
    {
        TEString sourceImg;
        TEFileSystem::ForEachLine(resolved,
                                  [&sourceImg](const TEString &line) -> bool
                                  {
                                      const TEString t = line.Trim();
                                      if (t.StartsWith("Source:"))
                                          sourceImg = t.Substr(7).Trim();
                                      else if (t.StartsWith("SourcePath:"))
                                          sourceImg = t.Substr(11).Trim();
                                      else if (t.StartsWith("Image:"))
                                          sourceImg = t.Substr(6).Trim();
                                      else if (t.StartsWith("Texture:") && sourceImg.IsEmpty())
                                          sourceImg = t.Substr(8).Trim();
                                      return sourceImg.IsEmpty();
                                  });
        if (!sourceImg.IsEmpty())
        {
            const TEString nextResolved = ResolveAssetPath(sourceImg, resolved);
            if (TEFileSystem::Exists(nextResolved))
                resolved = nextResolved;
        }
    }

    const ImageData img = AssetManager::ImportImage(resolved, 4);
    if (img.Width <= 0 || img.Height <= 0 || img.Channels < 4 ||
        img.Pixels.Size() < TECast<size_t>(img.Width * img.Height * img.Channels))
    {
        TE_CORE_WARN("[PCGPlugin] Failed to load alpha mask pixels from '{}'", resolved.c_str());
        return false;
    }

    outMask.Width = img.Width;
    outMask.Height = img.Height;
    outMask.AlphaValues.Clear();
    const size_t pixelCount = TECast<size_t>(img.Width * img.Height);
    outMask.AlphaValues.Reserve(pixelCount);
    for (size_t i = 0; i < pixelCount; ++i)
    {
        const uint8 a = img.Pixels[i * TECast<size_t>(img.Channels) + 3];
        outMask.AlphaValues.Add(TECast<float32>(a) / 255.0f);
    }
    return true;
}

// ============================================================================
// PCGEngine — Generators, 2-Axis Biomes, Border-Halo Chunks & TEPath2D Ops
// ============================================================================

void PCGEngine::GenerateGrid(const PCGAssetConfig &cfg, PCGPointData &outPoints)
{
    const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    const float32 spacing = (cfg.Spacing > 4.0f) ? cfg.Spacing : 4.0f;
    uint32 rng = cfg.Seed ^ 0xA1B2C3D4u;

    outPoints.Clear();
    outPoints.Reserve(TECast<size_t>(prof.MaxPoints));

    for (float32 y = cfg.BoundsMin.y; y <= cfg.BoundsMax.y; y += spacing)
    {
        for (float32 x = cfg.BoundsMin.x; x <= cfg.BoundsMax.x; x += spacing)
        {
            if (TECast<int32>(outPoints.GetCount()) >= prof.MaxPoints)
                return;

            const float32 jx = (PCGNoise::Rand01(rng) * 2.0f - 1.0f) * spacing * cfg.Jitter;
            const float32 jy = (PCGNoise::Rand01(rng) * 2.0f - 1.0f) * spacing * cfg.Jitter;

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
    const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 count = (cfg.TargetCount < prof.MaxPoints) ? cfg.TargetCount : prof.MaxPoints;
    if (count < 0)
        count = 0;

    uint32 rng = cfg.Seed ^ 0xDEADBEEFu;
    outPoints.Clear();
    outPoints.Reserve(TECast<size_t>(count));

    const float32 w = cfg.BoundsMax.x - cfg.BoundsMin.x;
    const float32 h = cfg.BoundsMax.y - cfg.BoundsMin.y;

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
    const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    const int32 maxCount = (cfg.TargetCount < prof.MaxPoints) ? cfg.TargetCount : prof.MaxPoints;
    const float32 minDist = (cfg.Spacing > 6.0f) ? cfg.Spacing : 6.0f;
    const float32 minDistSq = minDist * minDist;

    uint32 rng = cfg.Seed ^ 0x55AA1234u;
    outPoints.Clear();
    outPoints.Reserve(TECast<size_t>(maxCount));

    const float32 w = cfg.BoundsMax.x - cfg.BoundsMin.x;
    const float32 h = cfg.BoundsMax.y - cfg.BoundsMin.y;
    const int32 maxAttempts = maxCount * 6;

    for (int32 attempt = 0; attempt < maxAttempts && TECast<int32>(outPoints.GetCount()) < maxCount; ++attempt)
    {
        const TEVector2 cand(cfg.BoundsMin.x + PCGNoise::Rand01(rng) * w, cfg.BoundsMin.y + PCGNoise::Rand01(rng) * h);
        bool ok = true;
        const TEArray<PCGPoint> &pts = outPoints.GetPoints();
        for (size_t i = 0; i < pts.Size(); ++i)
        {
            const float32 dx = pts[i].Position.x - cand.x;
            const float32 dy = pts[i].Position.y - cand.y;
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

int32 PCGEngine::ClassifyBiome(float32 elevationNoise, float32 moistureNoise, bool useMoisture,
                               const TEArray<PCGBiomeDef> &biomes)
{
    if (biomes.IsEmpty())
        return 0;

    for (size_t b = 0; b < biomes.Size(); ++b)
    {
        const PCGBiomeDef &bd = biomes[b];
        if (elevationNoise < bd.MinNoise || elevationNoise > bd.MaxNoise)
            continue;
        if (useMoisture && (moistureNoise < bd.MinMoisture || moistureNoise > bd.MaxMoisture))
            continue;
        return TECast<int32>(b);
    }

    // Nearest band fallback (still strictly driven by authored biome centers, never hardcoded)
    int32 bestIdx = 0;
    float32 bestDistSq = 1e30f;
    for (size_t b = 0; b < biomes.Size(); ++b)
    {
        const PCGBiomeDef &bd = biomes[b];
        const float32 ec = 0.5f * (bd.MinNoise + bd.MaxNoise);
        const float32 mc = 0.5f * (bd.MinMoisture + bd.MaxMoisture);
        const float32 de = elevationNoise - ec;
        const float32 dm = useMoisture ? (moistureNoise - mc) : 0.0f;
        const float32 dSq = de * de + dm * dm;
        if (dSq < bestDistSq)
        {
            bestDistSq = dSq;
            bestIdx = TECast<int32>(b);
        }
    }
    return bestIdx;
}

void PCGEngine::GenerateOpenWorldChunk(const PCGAssetConfig &cfg, int32 chunkX, int32 chunkY, PCGExecutionResult &out)
{
    const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 gw = (cfg.GridWidth < prof.MaxGridSize) ? cfg.GridWidth : prof.MaxGridSize;
    int32 gh = (cfg.GridHeight < prof.MaxGridSize) ? cfg.GridHeight : prof.MaxGridSize;
    if (gw < 1)
        gw = 1;
    if (gh < 1)
        gh = 1;
    const int32 octaves = (cfg.NoiseOctaves < prof.MaxNoiseOctaves) ? cfg.NoiseOctaves : prof.MaxNoiseOctaves;
    const int32 moistOct = (cfg.MoistureOctaves < prof.MaxNoiseOctaves) ? cfg.MoistureOctaves : prof.MaxNoiseOctaves;

    const float32 chunkWorldW = cfg.BoundsMax.x - cfg.BoundsMin.x;
    const float32 chunkWorldH = cfg.BoundsMax.y - cfg.BoundsMin.y;
    const float32 originX = TECast<float32>(chunkX) * chunkWorldW;
    const float32 originY = TECast<float32>(chunkY) * chunkWorldH;

    // 1-cell border halo around the chunk so auto-tile neighbor masks & cliff deltas match across seams
    PCGGridLayer padded;
    padded.Resize(gw + 2, gh + 2);
    for (int32 py = 0; py < gh + 2; ++py)
    {
        for (int32 px = 0; px < gw + 2; ++px)
        {
            const int32 gx = px - 1;
            const int32 gy = py - 1;
            const float32 wx = originX + (TECast<float32>(gx) / TECast<float32>(gw)) * chunkWorldW;
            const float32 wy = originY + (TECast<float32>(gy) / TECast<float32>(gh)) * chunkWorldH;
            const float32 elev =
                PCGNoise::FBMNoise2D(wx * cfg.NoiseFrequency, wy * cfg.NoiseFrequency, cfg.Seed, octaves);
            const float32 moist =
                cfg.UseMoistureBiomeMap
                    ? PCGNoise::FBMNoise2D(wx * cfg.MoistureFrequency, wy * cfg.MoistureFrequency,
                                           cfg.Seed ^ 0x4B1D0E31u, moistOct)
                    : 0.5f;

            PCGCell &c = padded.At(px, py);
            if (!cfg.Biomes.IsEmpty())
            {
                const int32 bi = ClassifyBiome(elev, moist, cfg.UseMoistureBiomeMap, cfg.Biomes);
                const PCGBiomeDef &bd = cfg.Biomes[TECast<size_t>(bi)];
                c.BiomeIndex = bi;
                c.CellType = bd.CellType;
                c.Elevation = bd.Elevation;
                c.TagFlags = bd.CellFlags;
            }
            else
            {
                // Zero hardcoded cutoffs: neutral ground cell when no Biomes are authored
                c.BiomeIndex = 0;
                c.CellType = 1;
                c.Elevation = 1;
                c.TagFlags = PCGCellFlag_Walkable;
            }
        }
    }

    // Only apply rules that were explicitly authored (zero silent default rule injection)
    if (!cfg.AutoTileRules.IsEmpty())
    {
        padded.ApplyAutoTileRules(cfg.AutoTileRules);
        padded.PlaceStairsBetweenElevations(PCGNoise::Hash(TECast<uint32>(chunkX), TECast<uint32>(chunkY), cfg.Seed),
                                            6);
    }

    out.Grid.Resize(gw, gh);
    for (int32 y = 0; y < gh; ++y)
    {
        for (int32 x = 0; x < gw; ++x)
            out.Grid.At(x, y) = padded.At(x + 1, y + 1);
    }

    // Scatter deterministic props inside this chunk
    PCGAssetConfig chunkCfg = cfg;
    chunkCfg.Seed = PCGNoise::Hash(TECast<uint32>(chunkX), TECast<uint32>(chunkY), cfg.Seed);
    if (cfg.GeneratorMode == EPCGGeneratorMode::Grid)
        GenerateGrid(chunkCfg, out.Points);
    else if (cfg.GeneratorMode == EPCGGeneratorMode::RandomScatter)
        RandomScatter(chunkCfg, out.Points);
    else
        PoissonDisk(chunkCfg, out.Points);
}

void PCGEngine::GenerateLinearLevel(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    out.Rooms.Clear();
    out.Points.Clear();

    const PCGNodeLayoutConfig &layout = cfg.NodeLayout;
    const int32 maxAllowed = (layout.MaxNodes > 2) ? layout.MaxNodes : 2;
    int32 count = cfg.RoomCount;
    if (count < 2)
        count = 2;
    if (count > maxAllowed)
        count = maxAllowed;

    const float32 bw = cfg.BoundsMax.x - cfg.BoundsMin.x;
    const float32 bh = cfg.BoundsMax.y - cfg.BoundsMin.y;
    const float32 pad = (layout.EdgePadding < bw * 0.4f) ? layout.EdgePadding : (bw * 0.2f);
    const float32 spanX = (bw > pad * 2.0f) ? (bw - pad * 2.0f) : bw;
    const float32 stepX = spanX / TECast<float32>(count - 1);
    const float32 baseY = (cfg.BoundsMin.y + cfg.BoundsMax.y) * 0.5f;
    const float32 minW = (layout.NodeSizeMin.x > 4.0f) ? layout.NodeSizeMin.x : 4.0f;
    const float32 maxW = (layout.NodeSizeMax.x >= minW) ? layout.NodeSizeMax.x : minW;
    const float32 minH = (layout.NodeSizeMin.y > 4.0f) ? layout.NodeSizeMin.y : 4.0f;
    const float32 maxH = (layout.NodeSizeMax.y >= minH) ? layout.NodeSizeMax.y : minH;

    uint32 rng = cfg.Seed ^ 0x13572468u;
    TEPath2D spinePath;
    spinePath.Name = "SpinePath";
    spinePath.Mode = layout.SpinePathMode;
    spinePath.CornerRadius = layout.SpineCornerRadius;
    spinePath.DefaultWidth = layout.PathWidth;
    spinePath.Closed = false;

    for (int32 i = 0; i < count; ++i)
    {
        PCGRoomDef room;
        room.Id = i;
        if (!layout.RoleSequence.IsEmpty())
        {
            const size_t roleIdx = (i == count - 1) ? (layout.RoleSequence.Size() - 1)
                                                    : (TECast<size_t>(i) % layout.RoleSequence.Size());
            room.Role = layout.RoleSequence[roleIdx];
        }
        else
        {
            room.Role = "Node";
        }

        const float32 jitterY = (PCGNoise::Rand01(rng) * 2.0f - 1.0f) * layout.LateralJitter;
        float32 cy = baseY + jitterY;
        const float32 maxY = cfg.BoundsMax.y - minH * 0.5f;
        const float32 minY = cfg.BoundsMin.y + minH * 0.5f;
        if (cy < minY)
            cy = minY;
        if (cy > maxY)
            cy = maxY;

        room.Center = TEVector2(cfg.BoundsMin.x + pad + stepX * TECast<float32>(i), cy);
        room.Size = TEVector2(minW + PCGNoise::Rand01(rng) * (maxW - minW),
                              minH + PCGNoise::Rand01(rng) * (maxH - minH));
        room.ConnectedToId = (i > 0) ? (i - 1) : -1;
        out.Rooms.Add(room);

        spinePath.AddPointWithWidth(room.Center, layout.PathWidth);
        spinePath.SetTag(TECast<int32>(i), room.Role);

        PCGPoint pt;
        pt.Position = room.Center;
        pt.Scale = 1.0f;
        pt.Tag = room.Role;
        pt.Seed = rng;
        out.Points.Add(pt);
    }

    out.Paths.Add(spinePath);

    // Optional deterministic side branches driven by data (BranchChance > 0)
    if (layout.BranchChance > 0.0f && count >= 3)
    {
        for (int32 i = 1; i < count - 1; ++i)
        {
            if (PCGNoise::Rand01(rng) <= layout.BranchChance && TECast<int32>(out.Rooms.Size()) < maxAllowed)
            {
                const PCGRoomDef parent = out.Rooms[TECast<size_t>(i)];
                const float32 dirY = (PCGNoise::Rand01(rng) < 0.5f) ? -1.0f : 1.0f;
                const float32 offsetY = dirY * (parent.Size.y + minH * 1.15f);
                float32 by = parent.Center.y + offsetY;
                if (by < cfg.BoundsMin.y + minH * 0.5f)
                    by = cfg.BoundsMin.y + minH * 0.5f;
                if (by > cfg.BoundsMax.y - minH * 0.5f)
                    by = cfg.BoundsMax.y - minH * 0.5f;

                PCGRoomDef branch;
                branch.Id = TECast<int32>(out.Rooms.Size());
                branch.Role = "Branch";
                branch.Center = TEVector2(parent.Center.x, by);
                branch.Size = TEVector2(minW, minH);
                branch.ConnectedToId = parent.Id;
                out.Rooms.Add(branch);

                TEPath2D spur;
                spur.Name = "Branch_" + TEString::FromInt(branch.Id);
                spur.Mode = layout.SpinePathMode;
                spur.CornerRadius = layout.SpineCornerRadius * 0.75f;
                spur.DefaultWidth = layout.PathWidth * 0.75f;
                spur.AddPointWithWidth(parent.Center, layout.PathWidth * 0.75f);
                spur.AddPointWithWidth(branch.Center, layout.PathWidth * 0.75f);
                out.Paths.Add(spur);

                PCGPoint pt;
                pt.Position = branch.Center;
                pt.Scale = 1.0f;
                pt.Tag = branch.Role;
                pt.Seed = rng;
                out.Points.Add(pt);
            }
        }
    }
}

void PCGEngine::GenerateOpenWorldWithSpine(const PCGAssetConfig &cfg, int32 chunkX, int32 chunkY,
                                           PCGExecutionResult &out)
{
    GenerateOpenWorldChunk(cfg, chunkX, chunkY, out);

    // Save scattered prop points temporarily while generating the linear node spine
    PCGPointData worldProps = out.Points;
    PCGExecutionResult spineRes;
    GenerateLinearLevel(cfg, spineRes);

    const int32 gw = out.Grid.GetWidth();
    const int32 gh = out.Grid.GetHeight();
    const float32 bw = cfg.BoundsMax.x - cfg.BoundsMin.x;
    const float32 bh = cfg.BoundsMax.y - cfg.BoundsMin.y;

    // Carve room/node footprints as walkable POIs and stamp generated TEPath2D roads/branches
    if (gw > 0 && gh > 0 && bw > 1e-4f && bh > 1e-4f)
    {
        for (size_t i = 0; i < spineRes.Rooms.Size(); ++i)
        {
            const PCGRoomDef &rm = spineRes.Rooms[i];
            const float32 hx = rm.Size.x * 0.5f;
            const float32 hy = rm.Size.y * 0.5f;
            for (int32 y = 0; y < gh; ++y)
            {
                const float32 wy = cfg.BoundsMin.y + ((TECast<float32>(y) + 0.5f) / TECast<float32>(gh)) * bh;
                if (fabsf(wy - rm.Center.y) > hy)
                    continue;
                for (int32 x = 0; x < gw; ++x)
                {
                    const float32 wx = cfg.BoundsMin.x + ((TECast<float32>(x) + 0.5f) / TECast<float32>(gw)) * bw;
                    if (fabsf(wx - rm.Center.x) > hx)
                        continue;
                    PCGCell &c = out.Grid.At(x, y);
                    c.CellType = 1;
                    if (c.Elevation < 1)
                        c.Elevation = 1;
                    c.TagFlags = (c.TagFlags & ~PCGCellFlag_Liquid & ~PCGCellFlag_Cliff) | PCGCellFlag_POI |
                                 PCGCellFlag_Walkable;
                }
            }
        }

        for (size_t p = 0; p < spineRes.Paths.Size(); ++p)
        {
            StampPathOntoGrid(out.Grid, spineRes.Paths[p], cfg.BoundsMin, cfg.BoundsMax, 1,
                              PCGCellFlag_Road | PCGCellFlag_Walkable, 0.0f);
        }

        if (!cfg.AutoTileRules.IsEmpty())
            out.Grid.ApplyAutoTileRules(cfg.AutoTileRules);
    }

    // Keep spine rooms & paths on the result
    for (size_t i = 0; i < spineRes.Rooms.Size(); ++i)
        out.Rooms.Add(spineRes.Rooms[i]);
    for (size_t p = 0; p < spineRes.Paths.Size(); ++p)
        out.Paths.Add(spineRes.Paths[p]);

    // Exclude props from room footprints and along every spine/branch TEPath2D
    for (size_t i = 0; i < spineRes.Rooms.Size(); ++i)
    {
        PCGRegionDef roomExcl;
        roomExcl.Shape = EPCGRegionShape::Rect;
        roomExcl.Center = spineRes.Rooms[i].Center;
        roomExcl.HalfExtents = TEVector2(spineRes.Rooms[i].Size.x * 0.5f, spineRes.Rooms[i].Size.y * 0.5f);
        roomExcl.Exclude = true;
        ExcludeRegion(worldProps, roomExcl);
    }
    for (size_t p = 0; p < spineRes.Paths.Size(); ++p)
        ExcludeAlongPath(worldProps, spineRes.Paths[p], 4.0f);

    out.Points = worldProps;
}

void PCGEngine::GenerateSideScroller(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 gw = (cfg.GridWidth < prof.MaxGridSize) ? cfg.GridWidth : prof.MaxGridSize;
    int32 gh = (cfg.GridHeight < prof.MaxGridSize) ? cfg.GridHeight : prof.MaxGridSize;
    if (gw < 8)
        gw = 8;
    if (gh < 8)
        gh = 8;

    out.Grid.Resize(gw, gh);
    uint32 rng = cfg.Seed ^ 0xCAFEBABEu;

    for (int32 x = 0; x < gw; ++x)
    {
        const float32 n = PCGNoise::FBMNoise2D(TECast<float32>(x) * 0.12f, 0.5f, cfg.Seed, 2);
        int32 groundY = TECast<int32>(TECast<float32>(gh) * (0.55f + n * 0.25f));
        if (groundY >= gh - 1)
            groundY = gh - 2;

        for (int32 y = groundY; y < gh; ++y)
        {
            PCGCell &c = out.Grid.At(x, y);
            c.CellType = 1;
            c.Elevation = 1;
            c.TagFlags = PCGCellFlag_Solid | PCGCellFlag_Walkable;
        }
    }

    const int32 numPlatforms = TECast<int32>(TECast<float32>(gw) * cfg.PlatformDensity * 0.35f);
    for (int32 p = 0; p < numPlatforms; ++p)
    {
        const int32 px = 2 + TECast<int32>(PCGNoise::Rand01(rng) * TECast<float32>(gw - 6));
        const int32 py = 2 + TECast<int32>(PCGNoise::Rand01(rng) * TECast<float32>(gh / 2));
        const int32 plen = 3 + TECast<int32>(PCGNoise::Rand01(rng) * 4.0f);
        for (int32 dx = 0; dx < plen && (px + dx) < gw - 1; ++dx)
        {
            PCGCell &c = out.Grid.At(px + dx, py);
            c.CellType = 1;
            c.Elevation = 1;
            c.TagFlags = PCGCellFlag_OneWay | PCGCellFlag_Walkable;
        }
    }

    // Zero silent fallback: only apply explicitly authored auto-tile rules
    if (!cfg.AutoTileRules.IsEmpty())
        out.Grid.ApplyAutoTileRules(cfg.AutoTileRules);
}

void PCGEngine::FilterByNoise(PCGPointData &points, uint32 seed, float32 frequency, int32 octaves, float32 threshold)
{
    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    size_t i = 0;
    while (i < pts.Size())
    {
        const float32 n =
            PCGNoise::FBMNoise2D(pts[i].Position.x * frequency, pts[i].Position.y * frequency, seed, octaves);
        pts[i].Density = n;
        if (n < threshold)
            points.RemoveAtSwap(i);
        else
            ++i;
    }
}

void PCGEngine::FilterPointsByGrid(PCGPointData &points, const PCGGridLayer &grid, const TEVector2 &boundsMin,
                                   const TEVector2 &boundsMax, uint32 disallowedFlags)
{
    const int32 gw = grid.GetWidth();
    const int32 gh = grid.GetHeight();
    const float32 bw = boundsMax.x - boundsMin.x;
    const float32 bh = boundsMax.y - boundsMin.y;
    if (gw <= 0 || gh <= 0 || bw <= 1e-4f || bh <= 1e-4f || disallowedFlags == 0u)
        return;

    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    size_t i = 0;
    while (i < pts.Size())
    {
        const float32 u = (pts[i].Position.x - boundsMin.x) / bw;
        const float32 v = (pts[i].Position.y - boundsMin.y) / bh;
        int32 gx = TECast<int32>(floorf(u * TECast<float32>(gw)));
        int32 gy = TECast<int32>(floorf(v * TECast<float32>(gh)));
        if (gx < 0)
            gx = 0;
        else if (gx >= gw)
            gx = gw - 1;
        if (gy < 0)
            gy = 0;
        else if (gy >= gh)
            gy = gh - 1;

        if ((grid.At(gx, gy).TagFlags & disallowedFlags) != 0u)
            points.RemoveAtSwap(i);
        else
            ++i;
    }
}

void PCGEngine::ExcludeCircleRegion(PCGPointData &points, const TEVector2 &center, float32 radius)
{
    PCGRegionDef reg;
    reg.Shape = EPCGRegionShape::Circle;
    reg.Center = center;
    reg.Radius = radius;
    reg.Exclude = true;
    ExcludeRegion(points, reg);
}

void PCGEngine::ExcludeRegion(PCGPointData &points, const PCGRegionDef &region)
{
    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    const float32 rSq = region.Radius * region.Radius;
    const float32 halfWidth = region.Width * 0.5f;
    const float32 segRSq = halfWidth * halfWidth;

    size_t i = 0;
    while (i < pts.Size())
    {
        const TEVector2 &p = pts[i].Position;
        bool inside = false;
        if (region.Shape == EPCGRegionShape::Circle)
        {
            const float32 dx = p.x - region.Center.x;
            const float32 dy = p.y - region.Center.y;
            inside = (dx * dx + dy * dy) <= rSq;
        }
        else if (region.Shape == EPCGRegionShape::Rect)
        {
            inside = (fabsf(p.x - region.Center.x) <= region.HalfExtents.x) &&
                     (fabsf(p.y - region.Center.y) <= region.HalfExtents.y);
        }
        else
        {
            inside = PCGDistToSegmentSq(p, region.Center, region.EndPoint) <= segRSq;
        }

        const bool remove = region.Exclude ? inside : !inside;
        if (remove)
            points.RemoveAtSwap(i);
        else
            ++i;
    }
}

void PCGEngine::ExcludeAlongPath(PCGPointData &points, const TEPath2D &path, float32 extraMargin)
{
    if (path.IsEmpty())
        return;

    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    size_t i = 0;
    while (i < pts.Size())
    {
        TEVector2 closest;
        const float32 along = path.FindClosestDistance(pts[i].Position, &closest);
        const float32 dx = pts[i].Position.x - closest.x;
        const float32 dy = pts[i].Position.y - closest.y;
        const float32 halfW = path.GetWidthAtDistance(along) * 0.5f + extraMargin;
        if ((dx * dx + dy * dy) <= halfW * halfW)
            points.RemoveAtSwap(i);
        else
            ++i;
    }
}

void PCGEngine::StampPathOntoGrid(PCGGridLayer &grid, const TEPath2D &path, const TEVector2 &boundsMin,
                                  const TEVector2 &boundsMax, int32 cellType, uint32 setFlags, float32 widthOverride)
{
    const int32 gw = grid.GetWidth();
    const int32 gh = grid.GetHeight();
    const float32 bw = boundsMax.x - boundsMin.x;
    const float32 bh = boundsMax.y - boundsMin.y;
    if (gw <= 0 || gh <= 0 || bw <= 1e-4f || bh <= 1e-4f || path.IsEmpty())
        return;

    for (int32 y = 0; y < gh; ++y)
    {
        const float32 wy = boundsMin.y + ((TECast<float32>(y) + 0.5f) / TECast<float32>(gh)) * bh;
        for (int32 x = 0; x < gw; ++x)
        {
            const float32 wx = boundsMin.x + ((TECast<float32>(x) + 0.5f) / TECast<float32>(gw)) * bw;
            TEVector2 closest;
            const float32 along = path.FindClosestDistance(TEVector2(wx, wy), &closest);
            const float32 halfW = (widthOverride > 0.0f ? widthOverride : path.GetWidthAtDistance(along)) * 0.5f;
            const float32 dx = wx - closest.x;
            const float32 dy = wy - closest.y;
            if ((dx * dx + dy * dy) <= halfW * halfW)
            {
                PCGCell &c = grid.At(x, y);
                c.CellType = cellType;
                if (c.Elevation < 1)
                    c.Elevation = 1;
                c.TagFlags = (c.TagFlags & ~PCGCellFlag_Liquid & ~PCGCellFlag_Cliff) | setFlags;
            }
        }
    }
}

void PCGEngine::ScatterAlongPath(PCGPointData &points, const TEPath2D &path, float32 spacing, float32 lateralOffset,
                                 uint32 seed, const TEString &tag)
{
    if (path.IsEmpty() || spacing <= 1e-3f)
        return;

    const float32 total = path.GetTotalLength();
    if (total <= 1e-4f)
        return;

    uint32 rng = seed ^ 0x91E10DA5u;
    int32 step = 0;
    const int32 maxSteps = 4096;
    for (float32 d = 0.0f; d <= total && step < maxSteps; d += spacing, ++step)
    {
        if (path.Closed && d >= total - 1e-4f)
            break;
        const TEVector2 pos = path.EvaluateAtDistance(d);
        const TEVector2 tan = path.GetTangentAtDistance(d);
        const TEVector2 norm(-tan.y, tan.x);

        PCGPoint pt;
        pt.Position = TEVector2(pos.x + norm.x * lateralOffset, pos.y + norm.y * lateralOffset);
        pt.RotationDeg = atan2f(tan.y, tan.x) * (180.0f / 3.14159265f);
        pt.Scale = 1.0f;
        pt.Density = 1.0f;
        pt.Seed = PCGNoise::Hash(TECast<uint32>(step), seed, 0x3377u);
        pt.Tag = tag.IsEmpty() ? path.Name : tag;
        (void)PCGNoise::Rand01(rng);
        points.Add(pt);
    }
}

void PCGEngine::AssignBiomes(PCGPointData &points, uint32 seed, float32 frequency, const TEArray<PCGBiomeDef> &biomes)
{
    if (biomes.IsEmpty())
        return;

    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        const float32 n =
            PCGNoise::FBMNoise2D(pts[i].Position.x * frequency, pts[i].Position.y * frequency, seed ^ 0x777u, 2);
        const int32 assigned = ClassifyBiome(n, 0.5f, false, biomes);
        pts[i].BiomeIndex = assigned;
        const PCGBiomeDef &bd = biomes[TECast<size_t>(assigned)];
        if (!bd.PropTagPrefix.IsEmpty())
            pts[i].Tag = bd.PropTagPrefix;
    }
}

void PCGEngine::AssignPointBiomesFromGrid(PCGPointData &points, const PCGGridLayer &grid, const TEVector2 &boundsMin,
                                          const TEVector2 &boundsMax, const TEArray<PCGBiomeDef> &biomes)
{
    const int32 gw = grid.GetWidth();
    const int32 gh = grid.GetHeight();
    const float32 bw = boundsMax.x - boundsMin.x;
    const float32 bh = boundsMax.y - boundsMin.y;
    if (gw <= 0 || gh <= 0 || bw <= 1e-4f || bh <= 1e-4f)
        return;

    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    for (size_t i = 0; i < pts.Size(); ++i)
    {
        int32 gx = TECast<int32>(floorf(((pts[i].Position.x - boundsMin.x) / bw) * TECast<float32>(gw)));
        int32 gy = TECast<int32>(floorf(((pts[i].Position.y - boundsMin.y) / bh) * TECast<float32>(gh)));
        if (gx < 0)
            gx = 0;
        else if (gx >= gw)
            gx = gw - 1;
        if (gy < 0)
            gy = 0;
        else if (gy >= gh)
            gy = gh - 1;

        const int32 bi = grid.At(gx, gy).BiomeIndex;
        pts[i].BiomeIndex = bi;
        if (bi >= 0 && TECast<size_t>(bi) < biomes.Size())
        {
            const PCGBiomeDef &bd = biomes[TECast<size_t>(bi)];
            pts[i].Tag = !bd.PropTagPrefix.IsEmpty() ? bd.PropTagPrefix : (bd.Name + "_Prop");
        }
    }
}

void PCGEngine::GenerateNoiseTexture(const PCGAssetConfig &cfg, int32 width, int32 height, PCGTextureMask &outMask)
{
    const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
    int32 w = (width < prof.MaxGridSize) ? width : prof.MaxGridSize;
    int32 h = (height < prof.MaxGridSize) ? height : prof.MaxGridSize;
    if (w < 4)
        w = 4;
    if (h < 4)
        h = 4;

    const int32 octaves = (cfg.NoiseOctaves < prof.MaxNoiseOctaves) ? cfg.NoiseOctaves : prof.MaxNoiseOctaves;
    outMask.Width = w;
    outMask.Height = h;
    outMask.AlphaValues.Clear();
    outMask.AlphaValues.Reserve(TECast<size_t>(w * h));

    const float32 bw = cfg.BoundsMax.x - cfg.BoundsMin.x;
    const float32 bh = cfg.BoundsMax.y - cfg.BoundsMin.y;

    for (int32 y = 0; y < h; ++y)
    {
        for (int32 x = 0; x < w; ++x)
        {
            const float32 wx = cfg.BoundsMin.x + (TECast<float32>(x) / TECast<float32>(w)) * bw;
            const float32 wy = cfg.BoundsMin.y + (TECast<float32>(y) / TECast<float32>(h)) * bh;
            outMask.AlphaValues.Add(PCGNoise::FBMNoise2D(wx * cfg.NoiseFrequency, wy * cfg.NoiseFrequency, cfg.Seed,
                                                         octaves));
        }
    }
}

void PCGEngine::FilterByAlphaMask(PCGPointData &points, const PCGTextureMask &mask, const TEVector2 &boundsMin,
                                  const TEVector2 &boundsMax, float32 threshold)
{
    if (!mask.IsValid())
        return;

    const float32 bw = boundsMax.x - boundsMin.x;
    const float32 bh = boundsMax.y - boundsMin.y;
    if (bw <= 0.0001f || bh <= 0.0001f)
        return;

    TEArray<PCGPoint> &pts = points.GetPointsMutable();
    size_t i = 0;
    while (i < pts.Size())
    {
        const float32 u = (pts[i].Position.x - boundsMin.x) / bw;
        const float32 v = (pts[i].Position.y - boundsMin.y) / bh;
        const float32 alpha = mask.SampleBilinear(u, v);
        pts[i].Density *= alpha;
        if (alpha < threshold)
            points.RemoveAtSwap(i);
        else
            ++i;
    }
}

// ============================================================================
// PCGModeRegistry — Extensible Data-Driven Generation Modes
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
    if (cfg.EmbedLinearSpine)
        PCGEngine::GenerateOpenWorldWithSpine(cfg, cfg.ChunkX, cfg.ChunkY, out);
    else
        PCGEngine::GenerateOpenWorldChunk(cfg, cfg.ChunkX, cfg.ChunkY, out);
}

static void PCGMode_OpenWorldWithSpine(const PCGAssetConfig &cfg, PCGExecutionResult &out)
{
    PCGEngine::GenerateOpenWorldWithSpine(cfg, cfg.ChunkX, cfg.ChunkY, out);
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
    RegisterMode("OpenWorldWithSpine", &PCGMode_OpenWorldWithSpine);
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

void PCGEngine::Execute(const PCGAssetConfig &cfg, PCGExecutionResult &out, const TEString &ownerAssetPath)
{
    const TETimePoint tStart = TETimePoint::Now();

    out.Points.Clear();
    out.Grid.Clear();
    out.Rooms.Clear();
    out.Paths.Clear();
    out.NoiseTexture.AlphaValues.Clear();
    out.NoiseTexture.Width = 0;
    out.NoiseTexture.Height = 0;

    // Seed result Paths with user-authored InputPaths
    for (size_t p = 0; p < cfg.InputPaths.Size(); ++p)
        out.Paths.Add(cfg.InputPaths[p]);

    PCGModeFunc modeFn = PCGModeRegistry::Get().FindMode(cfg.ModeId);
    if (modeFn != nullptr)
        modeFn(cfg, out);
    else
        PCGMode_Scatter(cfg, out);

    // Mask filtering (real .png/.teasset alpha pixels when AlphaMaskTexturePath is set, else baked FBM noise)
    if (cfg.UseNoiseTextureMask)
    {
        bool loadedImage = false;
        if (!cfg.AlphaMaskTexturePath.IsEmpty())
            loadedImage = LoadAlphaMaskFromTexture(cfg.AlphaMaskTexturePath, ownerAssetPath, out.NoiseTexture);
        if (!loadedImage)
            GenerateNoiseTexture(cfg, cfg.GridWidth, cfg.GridHeight, out.NoiseTexture);
        if (out.Points.GetCount() > 0)
            FilterByAlphaMask(out.Points, out.NoiseTexture, cfg.BoundsMin, cfg.BoundsMax, cfg.AlphaMaskThreshold);
    }
    else if (cfg.NoiseThreshold > 0.0f && out.Points.GetCount() > 0 && cfg.ModeId != "LinearLevel")
    {
        const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(cfg.QualityTier);
        const int32 oct = (cfg.NoiseOctaves < prof.MaxNoiseOctaves) ? cfg.NoiseOctaves : prof.MaxNoiseOctaves;
        FilterByNoise(out.Points, cfg.Seed, cfg.NoiseFrequency, oct, cfg.NoiseThreshold);
    }

    // Apply authored Region exclusions (Circle / Rect / Segment)
    for (size_t r = 0; r < cfg.Regions.Size(); ++r)
        ExcludeRegion(out.Points, cfg.Regions[r]);

    // Grid-aware scatter filtering & biome tagging
    if (cfg.FilterPointsByGrid && out.Grid.GetWidth() > 0 && out.Grid.GetHeight() > 0 && out.Points.GetCount() > 0)
        FilterPointsByGrid(out.Points, out.Grid, cfg.BoundsMin, cfg.BoundsMax, cfg.DisallowedScatterFlags);

    if (!cfg.Biomes.IsEmpty() && out.Points.GetCount() > 0 && cfg.ModeId != "LinearLevel")
    {
        if (out.Grid.GetWidth() > 0 && out.Grid.GetHeight() > 0)
            AssignPointBiomesFromGrid(out.Points, out.Grid, cfg.BoundsMin, cfg.BoundsMax, cfg.Biomes);
        else
            AssignBiomes(out.Points, cfg.Seed, cfg.NoiseFrequency, cfg.Biomes);
    }

    const TETimePoint tEnd = TETimePoint::Now();
    out.ElapsedMs = (tEnd - tStart).AsMilliseconds();
}

// ============================================================================
// Full Round-Trip .teasset Serialization (Backward Compatible)
// ============================================================================

bool PCGEngine::SaveAssetToFile(const PCGAssetConfig &cfg, const TEString &path)
{
    TEString out = "PCGAsset: " + PCGSanitizePipe(cfg.Name) + "\n";
    out += "ModeId: " + PCGSanitizePipe(cfg.ModeId) + "\n";
    out += "GeneratorMode: " + TEString::FromInt(TECast<int32>(cfg.GeneratorMode)) + "\n";
    out += "QualityTier: " + TEString::FromInt(TECast<int32>(cfg.QualityTier)) + "\n";
    out += "Seed: " + TEString::Format("%u", cfg.Seed) + "\n";
    out += "Chunk: " + TEString::FromInt(cfg.ChunkX) + "|" + TEString::FromInt(cfg.ChunkY) + "\n";
    out += "Bounds: " + TEString::FromFloat(cfg.BoundsMin.x, 2) + "|" + TEString::FromFloat(cfg.BoundsMin.y, 2) + "|" +
           TEString::FromFloat(cfg.BoundsMax.x, 2) + "|" + TEString::FromFloat(cfg.BoundsMax.y, 2) + "\n";
    out += "Spacing: " + TEString::FromFloat(cfg.Spacing, 2) + "\n";
    out += "Jitter: " + TEString::FromFloat(cfg.Jitter, 3) + "\n";
    out += "TargetCount: " + TEString::FromInt(cfg.TargetCount) + "\n";
    out += "Noise: " + TEString::FromFloat(cfg.NoiseFrequency, 5) + "|" + TEString::FromInt(cfg.NoiseOctaves) + "|" +
           TEString::FromFloat(cfg.NoiseThreshold, 3) + "\n";
    out += "Moisture: " + (cfg.UseMoistureBiomeMap ? TEString("1") : TEString("0")) + "|" +
           TEString::FromFloat(cfg.MoistureFrequency, 5) + "|" + TEString::FromInt(cfg.MoistureOctaves) + "\n";
    out += "Grid: " + TEString::FromInt(cfg.GridWidth) + "|" + TEString::FromInt(cfg.GridHeight) + "\n";
    out += "RoomCount: " + TEString::FromInt(cfg.RoomCount) + "\n";
    out += "PlatformDensity: " + TEString::FromFloat(cfg.PlatformDensity, 3) + "\n";
    out += "EmbedLinearSpine: " + (cfg.EmbedLinearSpine ? TEString("1") : TEString("0")) + "\n";
    out += "FilterPointsByGrid: " + (cfg.FilterPointsByGrid ? TEString("1") : TEString("0")) + "\n";
    out += "DisallowedScatterFlags: " + TEString::Format("%u", cfg.DisallowedScatterFlags) + "\n";
    out += "UseNoiseTextureMask: " + (cfg.UseNoiseTextureMask ? TEString("1") : TEString("0")) + "\n";
    out += "AlphaMaskThreshold: " + TEString::FromFloat(cfg.AlphaMaskThreshold, 3) + "\n";
    if (!cfg.AlphaMaskTexturePath.IsEmpty())
        out += "AlphaMaskTexturePath: " + cfg.AlphaMaskTexturePath + "\n";
    out += "EnableTScript: " + (cfg.EnableTScript ? TEString("1") : TEString("0")) + "\n";

    // NodeLayout
    if (!cfg.NodeLayout.RoleSequence.IsEmpty())
    {
        TEString roles;
        for (size_t i = 0; i < cfg.NodeLayout.RoleSequence.Size(); ++i)
        {
            if (i > 0)
                roles += "|";
            roles += PCGSanitizePipe(cfg.NodeLayout.RoleSequence[i]);
        }
        out += "NodeRoles: " + roles + "\n";
    }
    out += "NodeLayout: " + TEString::FromFloat(cfg.NodeLayout.NodeSizeMin.x, 2) + "|" +
           TEString::FromFloat(cfg.NodeLayout.NodeSizeMin.y, 2) + "|" +
           TEString::FromFloat(cfg.NodeLayout.NodeSizeMax.x, 2) + "|" +
           TEString::FromFloat(cfg.NodeLayout.NodeSizeMax.y, 2) + "|" +
           TEString::FromFloat(cfg.NodeLayout.EdgePadding, 2) + "|" +
           TEString::FromFloat(cfg.NodeLayout.LateralJitter, 2) + "|" +
           TEString::FromFloat(cfg.NodeLayout.BranchChance, 3) + "|" +
           TEString::FromInt(cfg.NodeLayout.MaxNodes) + "|" +
           TEString::FromInt(TECast<int32>(cfg.NodeLayout.SpinePathMode)) + "|" +
           TEString::FromFloat(cfg.NodeLayout.SpineCornerRadius, 2) + "|" +
           TEString::FromFloat(cfg.NodeLayout.PathWidth, 2) + "\n";

    if (!cfg.ParamCollectionPath.IsEmpty())
        out += "ParamCollection: " + cfg.ParamCollectionPath + "\n";
    for (size_t i = 0; i < cfg.ModulePaths.Size(); ++i)
        out += "Module: " + cfg.ModulePaths[i] + "\n";

    for (size_t i = 0; i < cfg.Params.Size(); ++i)
    {
        const PCGParamEntry &e = cfg.Params[i];
        TEString valStr;
        switch (e.Type)
        {
        case EPCGParamType::Float:
            valStr = TEString::FromFloat(e.FloatValue, 4);
            break;
        case EPCGParamType::Int:
            valStr = TEString::FromInt(e.IntValue);
            break;
        case EPCGParamType::Bool:
            valStr = e.BoolValue ? "1" : "0";
            break;
        case EPCGParamType::String:
            valStr = PCGSanitizePipe(e.StringValue);
            break;
        case EPCGParamType::Vector2:
            valStr = TEString::FromFloat(e.Vec2Value.x, 3) + "," + TEString::FromFloat(e.Vec2Value.y, 3);
            break;
        }
        out += "TypedParam: " + PCGSanitizePipe(e.Name) + "|" + TEString::FromInt(TECast<int32>(e.Type)) + "|" +
               valStr + "|" + TEString::FromFloat(e.MinValue, 4) + "|" + TEString::FromFloat(e.MaxValue, 4) + "\n";
    }

    for (size_t i = 0; i < cfg.Biomes.Size(); ++i)
    {
        const PCGBiomeDef &b = cfg.Biomes[i];
        out += "Biome: " + PCGSanitizePipe(b.Name) + "|" + TEString::FromFloat(b.MinNoise, 3) + "|" +
               TEString::FromFloat(b.MaxNoise, 3) + "|" + TEString::FromFloat(b.MinMoisture, 3) + "|" +
               TEString::FromFloat(b.MaxMoisture, 3) + "|" + TEString::FromInt(b.CellType) + "|" +
               TEString::FromInt(b.Elevation) + "|" + TEString::Format("%u", b.CellFlags) + "|" +
               PCGSanitizePipe(b.PropTagPrefix) + "|" + TEString::FromFloat(b.DebugColor.x, 3) + "|" +
               TEString::FromFloat(b.DebugColor.y, 3) + "|" + TEString::FromFloat(b.DebugColor.z, 3) + "|" +
               TEString::FromFloat(b.DebugColor.w, 3) + "\n";
    }

    for (size_t i = 0; i < cfg.Regions.Size(); ++i)
    {
        const PCGRegionDef &r = cfg.Regions[i];
        out += "Region: " + PCGSanitizePipe(r.Name) + "|" + TEString::FromInt(TECast<int32>(r.Shape)) + "|" +
               TEString::FromFloat(r.Center.x, 2) + "|" + TEString::FromFloat(r.Center.y, 2) + "|" +
               TEString::FromFloat(r.Radius, 2) + "|" + TEString::FromFloat(r.HalfExtents.x, 2) + "|" +
               TEString::FromFloat(r.HalfExtents.y, 2) + "|" + TEString::FromFloat(r.EndPoint.x, 2) + "|" +
               TEString::FromFloat(r.EndPoint.y, 2) + "|" + TEString::FromFloat(r.Width, 2) + "|" +
               (r.Exclude ? TEString("1") : TEString("0")) + "\n";
    }

    for (size_t i = 0; i < cfg.AutoTileRules.Size(); ++i)
    {
        const PCGAutoTileRule &rule = cfg.AutoTileRules[i];
        out += "AutoTileRule: " + PCGSanitizePipe(rule.Name) + "|" + TEString::FromInt(rule.TargetCellType) + "|" +
               TEString::FromInt(TECast<int32>(rule.RequiredMask)) + "|" +
               TEString::FromInt(TECast<int32>(rule.ForbiddenMask)) + "|" + TEString::FromInt(rule.MinElevDelta) +
               "|" + TEString::FromInt(rule.MaxElevDelta) + "|" + PCGSanitizePipe(rule.OutputTileTag) + "|" +
               TEString::Format("%u", rule.SetFlags) + "\n";
    }

    for (size_t i = 0; i < cfg.InputPaths.Size(); ++i)
        out += "Path: " + cfg.InputPaths[i].SerializeToLine() + "\n";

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
            const TEString trimmed = line.Trim();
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
                outCfg.GeneratorMode = TECast<EPCGGeneratorMode>(atoi(trimmed.Substr(14).Trim().c_str()));
            else if (trimmed.StartsWith("QualityTier:"))
                outCfg.QualityTier = TECast<EPCGQualityTier>(atoi(trimmed.Substr(12).Trim().c_str()));
            else if (trimmed.StartsWith("Seed:"))
                outCfg.Seed = TECast<uint32>(strtoul(trimmed.Substr(5).Trim().c_str(), nullptr, 10));
            else if (trimmed.StartsWith("Chunk:"))
            {
                const TEArray<TEString> p = trimmed.Substr(6).Trim().Split('|');
                if (p.Size() >= 2)
                {
                    outCfg.ChunkX = atoi(p[0].c_str());
                    outCfg.ChunkY = atoi(p[1].c_str());
                }
            }
            else if (trimmed.StartsWith("Bounds:"))
            {
                const TEArray<TEString> p = trimmed.Substr(7).Trim().Split('|');
                if (p.Size() >= 4)
                {
                    outCfg.BoundsMin = TEVector2(TECast<float32>(atof(p[0].c_str())),
                                                 TECast<float32>(atof(p[1].c_str())));
                    outCfg.BoundsMax = TEVector2(TECast<float32>(atof(p[2].c_str())),
                                                 TECast<float32>(atof(p[3].c_str())));
                }
            }
            else if (trimmed.StartsWith("Spacing:"))
                outCfg.Spacing = TECast<float32>(atof(trimmed.Substr(8).Trim().c_str()));
            else if (trimmed.StartsWith("Jitter:"))
                outCfg.Jitter = TECast<float32>(atof(trimmed.Substr(7).Trim().c_str()));
            else if (trimmed.StartsWith("TargetCount:"))
                outCfg.TargetCount = atoi(trimmed.Substr(12).Trim().c_str());
            else if (trimmed.StartsWith("RoomCount:"))
                outCfg.RoomCount = atoi(trimmed.Substr(10).Trim().c_str());
            else if (trimmed.StartsWith("PlatformDensity:"))
                outCfg.PlatformDensity = TECast<float32>(atof(trimmed.Substr(16).Trim().c_str()));
            else if (trimmed.StartsWith("EmbedLinearSpine:"))
                outCfg.EmbedLinearSpine = (atoi(trimmed.Substr(17).Trim().c_str()) != 0);
            else if (trimmed.StartsWith("FilterPointsByGrid:"))
                outCfg.FilterPointsByGrid = (atoi(trimmed.Substr(19).Trim().c_str()) != 0);
            else if (trimmed.StartsWith("DisallowedScatterFlags:"))
                outCfg.DisallowedScatterFlags =
                    TECast<uint32>(strtoul(trimmed.Substr(23).Trim().c_str(), nullptr, 10));
            else if (trimmed.StartsWith("UseNoiseTextureMask:"))
                outCfg.UseNoiseTextureMask = (atoi(trimmed.Substr(20).Trim().c_str()) != 0);
            else if (trimmed.StartsWith("AlphaMaskThreshold:"))
                outCfg.AlphaMaskThreshold = TECast<float32>(atof(trimmed.Substr(19).Trim().c_str()));
            else if (trimmed.StartsWith("AlphaMaskTexturePath:"))
                outCfg.AlphaMaskTexturePath = trimmed.Substr(21).Trim();
            else if (trimmed.StartsWith("EnableTScript:"))
                outCfg.EnableTScript = (atoi(trimmed.Substr(14).Trim().c_str()) != 0);
            else if (trimmed.StartsWith("ParamCollection:"))
                outCfg.ParamCollectionPath = trimmed.Substr(16).Trim();
            else if (trimmed.StartsWith("Module:"))
            {
                const TEString m = trimmed.Substr(7).Trim();
                if (!m.IsEmpty())
                    outCfg.ModulePaths.Add(m);
            }
            else if (trimmed.StartsWith("Grid:"))
            {
                const TEArray<TEString> p = trimmed.Substr(5).Trim().Split('|');
                if (p.Size() >= 2)
                {
                    outCfg.GridWidth = atoi(p[0].c_str());
                    outCfg.GridHeight = atoi(p[1].c_str());
                }
            }
            else if (trimmed.StartsWith("Noise:"))
            {
                const TEArray<TEString> p = trimmed.Substr(6).Trim().Split('|');
                if (p.Size() >= 3)
                {
                    outCfg.NoiseFrequency = TECast<float32>(atof(p[0].c_str()));
                    outCfg.NoiseOctaves = atoi(p[1].c_str());
                    outCfg.NoiseThreshold = TECast<float32>(atof(p[2].c_str()));
                }
            }
            else if (trimmed.StartsWith("Moisture:"))
            {
                const TEArray<TEString> p = trimmed.Substr(9).Trim().Split('|');
                if (p.Size() >= 3)
                {
                    outCfg.UseMoistureBiomeMap = (atoi(p[0].c_str()) != 0);
                    outCfg.MoistureFrequency = TECast<float32>(atof(p[1].c_str()));
                    outCfg.MoistureOctaves = atoi(p[2].c_str());
                }
            }
            else if (trimmed.StartsWith("NodeRoles:"))
            {
                outCfg.NodeLayout.RoleSequence.Clear();
                const TEArray<TEString> p = trimmed.Substr(10).Trim().Split('|');
                for (size_t i = 0; i < p.Size(); ++i)
                {
                    const TEString r = p[i].Trim();
                    if (!r.IsEmpty())
                        outCfg.NodeLayout.RoleSequence.Add(r);
                }
            }
            else if (trimmed.StartsWith("NodeLayout:"))
            {
                const TEArray<TEString> p = trimmed.Substr(11).Trim().Split('|');
                if (p.Size() >= 11)
                {
                    outCfg.NodeLayout.NodeSizeMin =
                        TEVector2(TECast<float32>(atof(p[0].c_str())), TECast<float32>(atof(p[1].c_str())));
                    outCfg.NodeLayout.NodeSizeMax =
                        TEVector2(TECast<float32>(atof(p[2].c_str())), TECast<float32>(atof(p[3].c_str())));
                    outCfg.NodeLayout.EdgePadding = TECast<float32>(atof(p[4].c_str()));
                    outCfg.NodeLayout.LateralJitter = TECast<float32>(atof(p[5].c_str()));
                    outCfg.NodeLayout.BranchChance = TECast<float32>(atof(p[6].c_str()));
                    outCfg.NodeLayout.MaxNodes = atoi(p[7].c_str());
                    int32 mode = atoi(p[8].c_str());
                    if (mode < 0)
                        mode = 0;
                    if (mode > 2)
                        mode = 2;
                    outCfg.NodeLayout.SpinePathMode = TECast<EPath2DMode>(mode);
                    outCfg.NodeLayout.SpineCornerRadius = TECast<float32>(atof(p[9].c_str()));
                    outCfg.NodeLayout.PathWidth = TECast<float32>(atof(p[10].c_str()));
                }
            }
            else if (trimmed.StartsWith("TypedParam:"))
            {
                const TEArray<TEString> p = trimmed.Substr(11).Trim().Split('|');
                if (p.Size() >= 3)
                {
                    PCGParamEntry e;
                    e.Name = p[0].Trim();
                    e.Type = TECast<EPCGParamType>(atoi(p[1].c_str()));
                    switch (e.Type)
                    {
                    case EPCGParamType::Float:
                        e.FloatValue = TECast<float32>(atof(p[2].c_str()));
                        break;
                    case EPCGParamType::Int:
                        e.IntValue = atoi(p[2].c_str());
                        e.FloatValue = TECast<float32>(e.IntValue);
                        break;
                    case EPCGParamType::Bool:
                        e.BoolValue = (atoi(p[2].c_str()) != 0 || p[2].Trim() == "true");
                        e.FloatValue = e.BoolValue ? 1.0f : 0.0f;
                        break;
                    case EPCGParamType::String:
                        e.StringValue = p[2].Trim();
                        break;
                    case EPCGParamType::Vector2:
                    {
                        const TEArray<TEString> xy = p[2].Trim().Split(',');
                        if (xy.Size() >= 2)
                            e.Vec2Value =
                                TEVector2(TECast<float32>(atof(xy[0].c_str())), TECast<float32>(atof(xy[1].c_str())));
                        break;
                    }
                    }
                    if (p.Size() >= 4)
                        e.MinValue = TECast<float32>(atof(p[3].c_str()));
                    if (p.Size() >= 5)
                        e.MaxValue = TECast<float32>(atof(p[4].c_str()));
                    outCfg.Params.Add(e);
                }
            }
            else if (trimmed.StartsWith("Param:"))
            {
                // Backward-compatible legacy float parameter format
                const TEArray<TEString> p = trimmed.Substr(6).Trim().Split('|');
                if (p.Size() >= 2)
                {
                    PCGParamEntry e;
                    e.Name = p[0].Trim();
                    e.Type = EPCGParamType::Float;
                    e.FloatValue = TECast<float32>(atof(p[1].c_str()));
                    if (p.Size() >= 3)
                        e.MinValue = TECast<float32>(atof(p[2].c_str()));
                    if (p.Size() >= 4)
                        e.MaxValue = TECast<float32>(atof(p[3].c_str()));
                    outCfg.Params.Add(e);
                }
            }
            else if (trimmed.StartsWith("Biome:"))
            {
                const TEArray<TEString> p = trimmed.Substr(6).Trim().Split('|');
                PCGBiomeDef b;
                if (p.Size() >= 13)
                {
                    b.Name = p[0].Trim();
                    b.MinNoise = TECast<float32>(atof(p[1].c_str()));
                    b.MaxNoise = TECast<float32>(atof(p[2].c_str()));
                    b.MinMoisture = TECast<float32>(atof(p[3].c_str()));
                    b.MaxMoisture = TECast<float32>(atof(p[4].c_str()));
                    b.CellType = atoi(p[5].c_str());
                    b.Elevation = atoi(p[6].c_str());
                    b.CellFlags = TECast<uint32>(strtoul(p[7].c_str(), nullptr, 10));
                    b.PropTagPrefix = p[8].Trim();
                    b.DebugColor = TEVector4(TECast<float32>(atof(p[9].c_str())), TECast<float32>(atof(p[10].c_str())),
                                             TECast<float32>(atof(p[11].c_str())),
                                             TECast<float32>(atof(p[12].c_str())));
                    outCfg.Biomes.Add(b);
                }
                else if (p.Size() >= 7)
                {
                    // Legacy 7-field biome format
                    b.Name = p[0].Trim();
                    b.MinNoise = TECast<float32>(atof(p[1].c_str()));
                    b.MaxNoise = TECast<float32>(atof(p[2].c_str()));
                    b.DebugColor = TEVector4(TECast<float32>(atof(p[3].c_str())), TECast<float32>(atof(p[4].c_str())),
                                             TECast<float32>(atof(p[5].c_str())), TECast<float32>(atof(p[6].c_str())));
                    outCfg.Biomes.Add(b);
                }
            }
            else if (trimmed.StartsWith("Region:"))
            {
                const TEArray<TEString> p = trimmed.Substr(7).Trim().Split('|');
                PCGRegionDef r;
                if (p.Size() >= 11)
                {
                    r.Name = p[0].Trim();
                    int32 shape = atoi(p[1].c_str());
                    if (shape < 0)
                        shape = 0;
                    if (shape > 2)
                        shape = 2;
                    r.Shape = TECast<EPCGRegionShape>(shape);
                    r.Center = TEVector2(TECast<float32>(atof(p[2].c_str())), TECast<float32>(atof(p[3].c_str())));
                    r.Radius = TECast<float32>(atof(p[4].c_str()));
                    r.HalfExtents = TEVector2(TECast<float32>(atof(p[5].c_str())), TECast<float32>(atof(p[6].c_str())));
                    r.EndPoint = TEVector2(TECast<float32>(atof(p[7].c_str())), TECast<float32>(atof(p[8].c_str())));
                    r.Width = TECast<float32>(atof(p[9].c_str()));
                    r.Exclude = (atoi(p[10].c_str()) != 0);
                    outCfg.Regions.Add(r);
                }
                else if (p.Size() >= 5)
                {
                    // Legacy circle region format
                    r.Name = p[0].Trim();
                    r.Shape = EPCGRegionShape::Circle;
                    r.Center = TEVector2(TECast<float32>(atof(p[1].c_str())), TECast<float32>(atof(p[2].c_str())));
                    r.Radius = TECast<float32>(atof(p[3].c_str()));
                    r.Exclude = (atoi(p[4].c_str()) != 0);
                    outCfg.Regions.Add(r);
                }
            }
            else if (trimmed.StartsWith("AutoTileRule:"))
            {
                const TEArray<TEString> p = trimmed.Substr(13).Trim().Split('|');
                if (p.Size() >= 8)
                {
                    PCGAutoTileRule rule;
                    rule.Name = p[0].Trim();
                    rule.TargetCellType = atoi(p[1].c_str());
                    rule.RequiredMask = TECast<uint8>(atoi(p[2].c_str()));
                    rule.ForbiddenMask = TECast<uint8>(atoi(p[3].c_str()));
                    rule.MinElevDelta = atoi(p[4].c_str());
                    rule.MaxElevDelta = atoi(p[5].c_str());
                    rule.OutputTileTag = p[6].Trim();
                    rule.SetFlags = TECast<uint32>(strtoul(p[7].c_str(), nullptr, 10));
                    outCfg.AutoTileRules.Add(rule);
                }
            }
            else if (trimmed.StartsWith("Path:"))
            {
                TEPath2D path;
                if (path.DeserializeFromLine(trimmed.Substr(5).Trim()))
                    outCfg.InputPaths.Add(path);
            }
            return true;
        });

    return true;
}
