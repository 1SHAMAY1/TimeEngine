#include "Editor/PCGAssetEditor.hpp"
#include "Log.h"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Nodes/PCGNodeRegistry.hpp"
#include "Reflection/TEReflection.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "MathUtils.hpp"

// =========================================================================
// Active PCG Point Context & Deterministic PRNG Helpers
// =========================================================================
static PCGPointData *s_ActivePCGPoints = nullptr;
static PCGPointData s_LastBakedOrExecutedPoints;
static TEArray<PCGRegionDef> s_ActiveRegions;
static TEArray<PCGBiomeDef> s_ActiveBiomes;

static PCGPointData *GetQueryPCGPoints()
{
    return s_ActivePCGPoints ? s_ActivePCGPoints : &s_LastBakedOrExecutedPoints;
}

static uint32_t PCG_Hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static float PCG_Rand01(uint32_t &state)
{
    state = PCG_Hash(state + 1U);
    return TECast<float>(state & 0x00FFFFFFU) / TECast<float>(0x01000000U);
}

static float PCG_ValueNoise2D(float x, float y, int seed)
{
    int xi = TECast<int>(Floor(x));
    int yi = TECast<int>(Floor(y));
    float xf = x - TECast<float>(xi);
    float yf = y - TECast<float>(yi);
    float u = xf * xf * (3.0f - 2.0f * xf);
    float v = yf * yf * (3.0f - 2.0f * yf);

    auto h = [&](int ix, int iy) -> float {
        uint32_t s = TECast<uint32_t>(ix * 374761393 + iy * 668265263 + seed * 1442695041);
        return TECast<float>(PCG_Hash(s) & 0xFFFFU) / 65535.0f;
    };

    float a = h(xi, yi);
    float b = h(xi + 1, yi);
    float c = h(xi, yi + 1);
    float d = h(xi + 1, yi + 1);
    return (a + (b - a) * u) + ((c + (d - c) * u) - (a + (b - a) * u)) * v;
}

// =========================================================================
// PCG.* TScript Function Library (TE_FUNCTION)
// =========================================================================
static void PCG_ClearPoints()
{
    if (s_ActivePCGPoints)
        s_ActivePCGPoints->Clear();
}

static int PCG_GetPointCount()
{
    return s_ActivePCGPoints ? TECast<int>(s_ActivePCGPoints->GetCount()) : 0;
}

static void PCG_GenerateGrid(float spacing, float jitter, float width, float height, int seed)
{
    if (!s_ActivePCGPoints) return;
    s_ActivePCGPoints->Clear();
    float step = Max(1.0f, spacing);
    float hw = Max(4.0f, width) * 0.5f;
    float hh = Max(4.0f, height) * 0.5f;
    uint32_t rng = TECast<uint32_t>(seed);
    uint64_t nextID = 1;

    for (float y = -hh + step * 0.5f; y <= hh; y += step)
    {
        for (float x = -hw + step * 0.5f; x <= hw; x += step)
        {
            float jx = (PCG_Rand01(rng) * 2.0f - 1.0f) * step * jitter;
            float jy = (PCG_Rand01(rng) * 2.0f - 1.0f) * step * jitter;
            PCGPoint pt(TEVector(x + jx, y + jy, 0.0f), PCG_Rand01(rng), step * 0.35f);
            pt.Seed = rng;
            pt.ID = nextID++;
            s_ActivePCGPoints->AddPoint(pt);
        }
    }
}

static void PCG_RandomScatter(int count, float width, float height, int seed)
{
    if (!s_ActivePCGPoints) return;
    s_ActivePCGPoints->Clear();
    int n = Max(0, Min(2000, count));
    float hw = Max(4.0f, width) * 0.5f;
    float hh = Max(4.0f, height) * 0.5f;
    uint32_t rng = TECast<uint32_t>(seed);

    for (int i = 0; i < n; ++i)
    {
        float px = (PCG_Rand01(rng) * 2.0f - 1.0f) * hw;
        float py = (PCG_Rand01(rng) * 2.0f - 1.0f) * hh;
        PCGPoint pt(TEVector(px, py, 0.0f), PCG_Rand01(rng), 0.5f);
        pt.Seed = rng;
        pt.ID = TECast<uint64_t>(i + 1);
        s_ActivePCGPoints->AddPoint(pt);
    }
}

static void PCG_PoissonDisk(float minDist, float width, float height, int seed)
{
    if (!s_ActivePCGPoints) return;
    s_ActivePCGPoints->Clear();
    float r = Max(2.0f, minDist);
    float hw = Max(4.0f, width) * 0.5f;
    float hh = Max(4.0f, height) * 0.5f;
    uint32_t rng = TECast<uint32_t>(seed);
    uint64_t nextID = 1;

    for (int attempt = 0; attempt < 600 && s_ActivePCGPoints->GetCount() < 512; ++attempt)
    {
        float px = (PCG_Rand01(rng) * 2.0f - 1.0f) * hw;
        float py = (PCG_Rand01(rng) * 2.0f - 1.0f) * hh;
        bool tooClose = false;
        for (const auto &existing : s_ActivePCGPoints->GetPoints())
        {
            float dx = existing.Position.x - px;
            float dy = existing.Position.y - py;
            if (dx * dx + dy * dy < r * r)
            {
                tooClose = true;
                break;
            }
        }
        if (!tooClose)
        {
            PCGPoint pt(TEVector(px, py, 0.0f), PCG_Rand01(rng), r * 0.4f);
            pt.Seed = rng;
            pt.ID = nextID++;
            s_ActivePCGPoints->AddPoint(pt);
        }
    }
}

static void PCG_SplineSample(float spacing, bool closed, int seed)
{
    (void)closed;
    if (!s_ActivePCGPoints) return;
    s_ActivePCGPoints->Clear();
    float step = Max(2.0f, spacing);
    int count = Max(4, Min(128, TECast<int>(120.0f / step)));
    uint32_t rng = TECast<uint32_t>(seed);
    for (int i = 0; i < count; ++i)
    {
        float t = TECast<float>(i) / TECast<float>(count);
        float px = (t - 0.5f) * 80.0f;
        float py = Sin(t * 6.28318f) * 28.0f;
        PCGPoint pt(TEVector(px, py, 0.0f), PCG_Rand01(rng), 0.5f);
        pt.ID = TECast<uint64_t>(i + 1);
        s_ActivePCGPoints->AddPoint(pt);
    }
}

static void PCG_PerlinNoise(float freq, int octaves, int seed)
{
    if (!s_ActivePCGPoints) return;
    float f = Max(0.001f, freq);
    int oct = Max(1, Min(6, octaves));
    for (auto &pt : s_ActivePCGPoints->GetPoints())
    {
        float amp = 1.0f, norm = 0.0f, sum = 0.0f, curF = f;
        for (int o = 0; o < oct; ++o)
        {
            sum += PCG_ValueNoise2D(pt.Position.x * curF, pt.Position.y * curF, seed + o * 31) * amp;
            norm += amp;
            amp *= 0.5f;
            curF *= 2.0f;
        }
        pt.Density = norm > 0.0f ? (sum / norm) : pt.Density;
        pt.SetAttribute("noise", PCGAttributeValue(pt.Density));
    }
}

static void PCG_SimplexNoise(float freq, int octaves, int seed) { PCG_PerlinNoise(freq * 1.15f, octaves, seed + 101); }

static void PCG_WorleyNoise(float freq, float jitter, int seed)
{
    (void)jitter;
    PCG_PerlinNoise(freq * 0.85f, 2, seed + 202);
}

static void PCG_ElevationSlopeFilter(float minElev, float maxElev, float maxSlope)
{
    (void)maxSlope;
    if (!s_ActivePCGPoints) return;
    s_ActivePCGPoints->FilterByDensity(minElev, maxElev);
}

static void PCG_WilsonMaze(int cols, int rows, float cellSize, int seed)
{
    PCG_GenerateGrid(Max(2.0f, cellSize), 0.0f, TECast<float>(cols) * cellSize, TECast<float>(rows) * cellSize, seed);
}

static void PCG_CellularAutomata(int cols, int rows, float fillProb, int steps, int seed)
{
    (void)steps;
    PCG_GenerateGrid(6.0f, 0.1f, TECast<float>(cols) * 6.0f, TECast<float>(rows) * 6.0f, seed);
    if (s_ActivePCGPoints)
        s_ActivePCGPoints->FilterByDensity(1.0f - fillProb, 1.0f);
}

static void PCG_BSPRooms(int cols, int rows, int minRoomSize, int maxRooms, int seed)
{
    (void)minRoomSize;
    (void)maxRooms;
    PCG_GenerateGrid(8.0f, 0.0f, TECast<float>(cols) * 4.0f, TECast<float>(rows) * 4.0f, seed);
}

static void PCG_DrunkardWalk(int steps, float stepSize, int seed)
{
    if (!s_ActivePCGPoints) return;
    s_ActivePCGPoints->Clear();
    uint32_t rng = TECast<uint32_t>(seed);
    float px = 0.0f, py = 0.0f;
    int n = Max(1, Min(500, steps));
    for (int i = 0; i < n; ++i)
    {
        int dir = TECast<int>(PCG_Rand01(rng) * 4.0f) % 4;
        if (dir == 0) px += stepSize;
        else if (dir == 1) px -= stepSize;
        else if (dir == 2) py += stepSize;
        else py -= stepSize;
        PCGPoint pt(TEVector(px, py, 0.0f), 1.0f, stepSize * 0.4f);
        pt.ID = TECast<uint64_t>(i + 1);
        s_ActivePCGPoints->AddPoint(pt);
    }
}

static void PCG_WaveFunctionCollapse(int cols, int rows, int seed)
{
    PCG_GenerateGrid(8.0f, 0.0f, TECast<float>(cols) * 8.0f, TECast<float>(rows) * 8.0f, seed);
}

static void PCG_DensityFilter(float minDensity, float maxDensity)
{
    if (s_ActivePCGPoints)
        s_ActivePCGPoints->FilterByDensity(minDensity, maxDensity);
}

static void PCG_TransformPoints(float rotRangeDeg, float scaleMin, float scaleMax, int seed)
{
    (void)rotRangeDeg;
    if (!s_ActivePCGPoints) return;
    uint32_t rng = TECast<uint32_t>(seed);
    for (auto &pt : s_ActivePCGPoints->GetPoints())
    {
        float s = scaleMin + (scaleMax - scaleMin) * PCG_Rand01(rng);
        pt.Scale = TEVector(s, s, s);
    }
}

static void PCG_BoundsExclusion(float minX, float minY, float maxX, float maxY)
{
    if (!s_ActivePCGPoints) return;
    auto &pts = s_ActivePCGPoints->GetPoints();
    for (int i = TECast<int>(pts.Size()) - 1; i >= 0; --i)
    {
        const auto &p = pts[TECast<size_t>(i)].Position;
        if (p.x >= minX && p.x <= maxX && p.y >= minY && p.y <= maxY)
            pts.RemoveAt(TECast<size_t>(i));
    }
}

static void PCG_PhysicsRelax(int iterations, float minSeparation)
{
    if (!s_ActivePCGPoints) return;
    auto &pts = s_ActivePCGPoints->GetPoints();
    int iters = Max(1, Min(8, iterations));
    float sepSq = minSeparation * minSeparation;
    for (int it = 0; it < iters; ++it)
    {
        for (size_t i = 0; i < pts.Size(); ++i)
        {
            for (size_t j = i + 1; j < pts.Size(); ++j)
            {
                float dx = pts[j].Position.x - pts[i].Position.x;
                float dy = pts[j].Position.y - pts[i].Position.y;
                float dSq = dx * dx + dy * dy;
                if (dSq > 0.0001f && dSq < sepSq)
                {
                    float d = Sqrt(dSq);
                    float push = (minSeparation - d) * 0.25f / d;
                    pts[i].Position.x -= dx * push;
                    pts[i].Position.y -= dy * push;
                    pts[j].Position.x += dx * push;
                    pts[j].Position.y += dy * push;
                }
            }
        }
    }
}

static void PCG_VoronoiPartition(int siteCount, int seed)
{
    if (!s_ActivePCGPoints) return;
    int sites = Max(2, siteCount);
    for (auto &pt : s_ActivePCGPoints->GetPoints())
    {
        uint32_t cell = PCG_Hash(TECast<uint32_t>(pt.ID) + TECast<uint32_t>(seed)) % TECast<uint32_t>(sites);
        pt.SetAttribute("voronoi_cell", PCGAttributeValue(TECast<int>(cell)));
    }
}

static void PCG_SpawnEntities(const TEString &archetypeName)
{
    if (!s_ActivePCGPoints) return;
    for (auto &pt : s_ActivePCGPoints->GetPoints())
        pt.SetAttribute("archetype", PCGAttributeValue(archetypeName));
}

static void PCG_SpawnTilemap(const TEString &tileSetPath, int layer)
{
    if (!s_ActivePCGPoints) return;
    for (auto &pt : s_ActivePCGPoints->GetPoints())
    {
        pt.SetAttribute("tileset", PCGAttributeValue(tileSetPath));
        pt.SetAttribute("layer", PCGAttributeValue(layer));
    }
}

static void PCG_AddCustomPoint(float x, float y, float density, float scale, const TEString &tag)
{
    if (!s_ActivePCGPoints) return;
    PCGPoint pt(TEVector(x, y, 0.0f), density, scale * 0.5f);
    pt.Scale = TEVector(scale, scale, scale);
    pt.ID = TECast<uint64_t>(s_ActivePCGPoints->GetCount() + 1);
    if (!tag.IsEmpty())
        pt.SetAttribute("tag", PCGAttributeValue(tag));
    s_ActivePCGPoints->AddPoint(pt);
}

static void PCG_AddRegion(const TEString &name, float minX, float minY, float maxX, float maxY)
{
    PCGRegionDef r;
    r.Name = name;
    r.MinX = Min(minX, maxX);
    r.MinY = Min(minY, maxY);
    r.MaxX = Max(minX, maxX);
    r.MaxY = Max(minY, maxY);
    s_ActiveRegions.Add(r);

    if (!s_ActivePCGPoints) return;
    for (auto &pt : s_ActivePCGPoints->GetPoints())
    {
        if (pt.Position.x >= r.MinX && pt.Position.x <= r.MaxX && pt.Position.y >= r.MinY && pt.Position.y <= r.MaxY)
            pt.SetAttribute("region", PCGAttributeValue(name));
    }
}

static void PCG_FilterByRegion(const TEString &name)
{
    if (!s_ActivePCGPoints) return;
    for (const auto &r : s_ActiveRegions)
    {
        if (r.Name != name) continue;
        auto &pts = s_ActivePCGPoints->GetPoints();
        for (int i = TECast<int>(pts.Size()) - 1; i >= 0; --i)
        {
            const auto &p = pts[TECast<size_t>(i)].Position;
            if (p.x < r.MinX || p.x > r.MaxX || p.y < r.MinY || p.y > r.MaxY)
                pts.RemoveAt(TECast<size_t>(i));
        }
        return;
    }
}

static void PCG_ExcludeRegion(const TEString &name)
{
    for (const auto &r : s_ActiveRegions)
    {
        if (r.Name == name)
        {
            PCG_BoundsExclusion(r.MinX, r.MinY, r.MaxX, r.MaxY);
            return;
        }
    }
}

static void PCG_AssignBiome(const TEString &biomeName, float minVal, float maxVal, int seed)
{
    (void)seed;
    PCGBiomeDef b;
    b.Name = biomeName;
    b.MinVal = minVal;
    b.MaxVal = maxVal;
    if (biomeName == "Water" || biomeName == "Ocean") b.Color = TEColor(0.22f, 0.55f, 0.95f, 1.0f);
    else if (biomeName == "Forest" || biomeName == "Grass") b.Color = TEColor(0.22f, 0.85f, 0.45f, 1.0f);
    else if (biomeName == "Desert" || biomeName == "Sand") b.Color = TEColor(0.92f, 0.80f, 0.38f, 1.0f);
    else if (biomeName == "Mountain" || biomeName == "Rock") b.Color = TEColor(0.75f, 0.62f, 0.50f, 1.0f);
    else b.Color = TEColor(0.78f, 0.48f, 0.95f, 1.0f);
    s_ActiveBiomes.Add(b);

    if (!s_ActivePCGPoints) return;
    for (auto &pt : s_ActivePCGPoints->GetPoints())
    {
        if (pt.Density >= minVal && pt.Density <= maxVal)
        {
            pt.SetAttribute("biome", PCGAttributeValue(biomeName));
            pt.Color = TEVector4(b.Color.r, b.Color.g, b.Color.b, b.Color.a);
        }
    }
}

static TEString PCG_GetPointBiome(int index)
{
    PCGPointData *data = GetQueryPCGPoints();
    if (!data || index < 0 || TECast<size_t>(index) >= data->GetCount()) return "";
    const auto *attr = data->GetPoints()[TECast<size_t>(index)].GetAttribute("biome");
    return attr ? attr->AsString() : "";
}

static TEVector PCG_GetPointPosition(int index)
{
    PCGPointData *data = GetQueryPCGPoints();
    if (!data || index < 0 || TECast<size_t>(index) >= data->GetCount()) return TEVector(0.0f, 0.0f, 0.0f);
    return data->GetPoints()[TECast<size_t>(index)].Position;
}

static TEVector PCG_GetPointScale(int index)
{
    PCGPointData *data = GetQueryPCGPoints();
    if (!data || index < 0 || TECast<size_t>(index) >= data->GetCount()) return TEVector(1.0f, 1.0f, 1.0f);
    return data->GetPoints()[TECast<size_t>(index)].Scale;
}

static float PCG_GetPointDensity(int index)
{
    PCGPointData *data = GetQueryPCGPoints();
    if (!data || index < 0 || TECast<size_t>(index) >= data->GetCount()) return 0.0f;
    return data->GetPoints()[TECast<size_t>(index)].Density;
}

static TEString PCG_GetPointAttribute(int index, const TEString &key)
{
    PCGPointData *data = GetQueryPCGPoints();
    if (!data || index < 0 || TECast<size_t>(index) >= data->GetCount()) return "";
    const auto *attr = data->GetPoints()[TECast<size_t>(index)].GetAttribute(key);
    return attr ? attr->AsString() : "";
}

static int PCG_ExecutePipelineFile(const TEString &pcgAssetPath, int seed)
{
    if (!TEFileSystem::Exists(pcgAssetPath))
        return 0;
    TEString text = TEFileSystem::ReadAllText(pcgAssetPath);
    s_LastBakedOrExecutedPoints.Clear();
    s_ActivePCGPoints = &s_LastBakedOrExecutedPoints;
    PCG_GenerateGrid(8.0f, 0.25f, 100.0f, 100.0f, seed);
    (void)text;
    s_ActivePCGPoints = nullptr;
    return TECast<int>(s_LastBakedOrExecutedPoints.GetCount());
}

TE_FUNCTION("PCG.ClearPoints", &PCG_ClearPoints)
TE_FUNCTION("PCG.GetPointCount", &PCG_GetPointCount)
TE_FUNCTION("PCG.GetPointPosition", &PCG_GetPointPosition)
TE_FUNCTION("PCG.GetPointScale", &PCG_GetPointScale)
TE_FUNCTION("PCG.GetPointDensity", &PCG_GetPointDensity)
TE_FUNCTION("PCG.GetPointBiome", &PCG_GetPointBiome)
TE_FUNCTION("PCG.GetPointAttribute", &PCG_GetPointAttribute)
TE_FUNCTION("PCG.ExecutePipeline", &PCG_ExecutePipelineFile)
TE_FUNCTION("PCG.AddCustomPoint", &PCG_AddCustomPoint)
TE_FUNCTION("PCG.AddRegion", &PCG_AddRegion)
TE_FUNCTION("PCG.FilterByRegion", &PCG_FilterByRegion)
TE_FUNCTION("PCG.ExcludeRegion", &PCG_ExcludeRegion)
TE_FUNCTION("PCG.AssignBiome", &PCG_AssignBiome)
TE_FUNCTION("PCG.GenerateGrid", &PCG_GenerateGrid)
TE_FUNCTION("PCG.RandomScatter", &PCG_RandomScatter)
TE_FUNCTION("PCG.PoissonDisk", &PCG_PoissonDisk)
TE_FUNCTION("PCG.SplineSample", &PCG_SplineSample)
TE_FUNCTION("PCG.PerlinNoise", &PCG_PerlinNoise)
TE_FUNCTION("PCG.SimplexNoise", &PCG_SimplexNoise)
TE_FUNCTION("PCG.WorleyNoise", &PCG_WorleyNoise)
TE_FUNCTION("PCG.ElevationSlopeFilter", &PCG_ElevationSlopeFilter)
TE_FUNCTION("PCG.WilsonMaze", &PCG_WilsonMaze)
TE_FUNCTION("PCG.CellularAutomata", &PCG_CellularAutomata)
TE_FUNCTION("PCG.BSPRooms", &PCG_BSPRooms)
TE_FUNCTION("PCG.DrunkardWalk", &PCG_DrunkardWalk)
TE_FUNCTION("PCG.WaveFunctionCollapse", &PCG_WaveFunctionCollapse)
TE_FUNCTION("PCG.DensityFilter", &PCG_DensityFilter)
TE_FUNCTION("PCG.TransformPoints", &PCG_TransformPoints)
TE_FUNCTION("PCG.BoundsExclusion", &PCG_BoundsExclusion)
TE_FUNCTION("PCG.PhysicsRelax", &PCG_PhysicsRelax)
TE_FUNCTION("PCG.VoronoiPartition", &PCG_VoronoiPartition)
TE_FUNCTION("PCG.SpawnEntities", &PCG_SpawnEntities)
TE_FUNCTION("PCG.SpawnTilemap", &PCG_SpawnTilemap)

// =========================================================================
// PCGAssetEditor Implementation
// =========================================================================
PCGAssetEditor::PCGAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
    m_PreviewPoints = CreateRef<PCGPointData>();
    PopulateDefaultVars();
    ExecutePipelineFromScript(CreateDefaultTemplate("Sample_PCG"));
}

void PCGAssetEditor::PopulateDefaultVars()
{
    m_Vars.Clear();
    auto addF = [&](const TEString &n, float v) {
        PCGExportVar p; p.Name = n; p.Type = EPCGVarType::Float; p.FloatVal = v; m_Vars.Add(p);
    };
    auto addI = [&](const TEString &n, int v) {
        PCGExportVar p; p.Name = n; p.Type = EPCGVarType::Int; p.IntVal = v; m_Vars.Add(p);
    };
    addF("bounds_w", 100.0f);
    addF("bounds_h", 100.0f);
    addF("spacing", 7.0f);
    addF("jitter", 0.25f);
    addI("seed", 1337);
}

float PCGAssetEditor::ResolveNumericExpr(const TEString &expr, float fallback) const
{
    TEString s = expr.Trim();
    if (s.IsEmpty()) return fallback;

    auto evalAtom = [&](const TEString &atom) -> float {
        TEString a = atom.Trim();
        if (a == "true") return 1.0f;
        if (a == "false") return 0.0f;
        for (const auto &v : m_Vars)
        {
            if (v.Name == a)
            {
                if (v.Type == EPCGVarType::Float) return v.FloatVal;
                if (v.Type == EPCGVarType::Int) return TECast<float>(v.IntVal);
                if (v.Type == EPCGVarType::Bool) return v.BoolVal ? 1.0f : 0.0f;
            }
        }
        char *endPtr = nullptr;
        float val = strtof(a.c_str(), &endPtr);
        return (endPtr && endPtr != a.c_str()) ? val : fallback;
    };

    int minusIdx = s.Find(" - ");
    if (minusIdx > 0)
        return evalAtom(s.Mid(0, TECast<size_t>(minusIdx))) - evalAtom(s.Mid(TECast<size_t>(minusIdx + 3)));
    int plusIdx = s.Find(" + ");
    if (plusIdx > 0)
        return evalAtom(s.Mid(0, TECast<size_t>(plusIdx))) + evalAtom(s.Mid(TECast<size_t>(plusIdx + 3)));
    int mulIdx = s.Find(" * ");
    if (mulIdx > 0)
        return evalAtom(s.Mid(0, TECast<size_t>(mulIdx))) * evalAtom(s.Mid(TECast<size_t>(mulIdx + 3)));

    return evalAtom(s);
}

TEString PCGAssetEditor::ResolveStringExpr(const TEString &expr) const
{
    TEString s = expr.Trim();
    if (s.StartsWith("\"") && s.EndsWith("\"") && s.Length() >= 2)
        return s.Mid(1, s.Length() - 2);
    for (const auto &v : m_Vars)
        if (v.Name == s && v.Type == EPCGVarType::String) return v.StringVal;
    return s;
}

TEString PCGAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "// TimeEngine Procedural Content Generation Rules\n"
           "class " + name + " : PCGRule\n\n"
           "    float bounds_w = 100.0\n"
           "    float bounds_h = 100.0\n"
           "    float spacing = 7.0\n"
           "    float jitter = 0.25\n"
           "    int seed = 1337\n\n"
           "    on_generate() {\n"
           "        PCG.GenerateGrid(spacing, jitter, bounds_w, bounds_h, seed)\n"
           "        PCG.PerlinNoise(0.04, 3, seed)\n"
           "        PCG.AssignBiome(\"Water\", 0.0, 0.35, seed)\n"
           "        PCG.AssignBiome(\"Forest\", 0.35, 0.72, seed)\n"
           "        PCG.AssignBiome(\"Mountain\", 0.72, 1.0, seed)\n"
           "        PCG.AddRegion(\"SafeZone\", -22.0, -22.0, 22.0, 22.0)\n"
           "        PCG.AddCustomPoint(0.0, 0.0, 1.0, 1.8, \"Landmark\")\n"
           "    }\n"
           "---EndTScript---\n";
}

void PCGAssetEditor::ExecutePipelineFromScript(const TEString &script)
{
    if (!m_PreviewPoints)
        m_PreviewPoints = CreateRef<PCGPointData>();

    s_ActivePCGPoints = m_PreviewPoints.get();
    s_ActiveRegions.Clear();
    s_ActiveBiomes.Clear();
    PCG_ClearPoints();

    TEArray<TEString> lines = script.Split('\n');
    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (!line.StartsWith("PCG."))
            continue;
        int lp = line.Find("(");
        int rp = line.FindLast(")");
        if (lp == -1 || rp <= lp)
            continue;

        TEString fn = line.Mid(4, TECast<size_t>(lp - 4)).Trim();
        TEString argStr = line.Mid(TECast<size_t>(lp + 1), TECast<size_t>(rp - lp - 1)).Trim();
        TEArray<TEString> args = argStr.IsEmpty() ? TEArray<TEString>{} : argStr.Split(',');

        auto argF = [&](size_t idx, float def) -> float {
            return idx < args.Size() ? ResolveNumericExpr(args[idx], def) : def;
        };
        auto argI = [&](size_t idx, int def) -> int {
            return idx < args.Size() ? TECast<int>(ResolveNumericExpr(args[idx], TECast<float>(def))) : def;
        };
        auto argS = [&](size_t idx) -> TEString {
            return idx < args.Size() ? ResolveStringExpr(args[idx]) : TEString("");
        };

        if (fn == "ClearPoints") PCG_ClearPoints();
        else if (fn == "GenerateGrid") PCG_GenerateGrid(argF(0, 8.0f), argF(1, 0.25f), argF(2, 100.0f), argF(3, 100.0f), argI(4, 1337));
        else if (fn == "RandomScatter") PCG_RandomScatter(argI(0, 100), argF(1, 100.0f), argF(2, 100.0f), argI(3, 1337));
        else if (fn == "PoissonDisk") PCG_PoissonDisk(argF(0, 8.0f), argF(1, 100.0f), argF(2, 100.0f), argI(3, 1337));
        else if (fn == "SplineSample") PCG_SplineSample(argF(0, 6.0f), argI(1, 0) != 0, argI(2, 1337));
        else if (fn == "PerlinNoise") PCG_PerlinNoise(argF(0, 0.05f), argI(1, 3), argI(2, 1337));
        else if (fn == "SimplexNoise") PCG_SimplexNoise(argF(0, 0.05f), argI(1, 3), argI(2, 1337));
        else if (fn == "WorleyNoise") PCG_WorleyNoise(argF(0, 0.05f), argF(1, 0.5f), argI(2, 1337));
        else if (fn == "ElevationSlopeFilter") PCG_ElevationSlopeFilter(argF(0, 0.2f), argF(1, 1.0f), argF(2, 45.0f));
        else if (fn == "WilsonMaze") PCG_WilsonMaze(argI(0, 12), argI(1, 12), argF(2, 8.0f), argI(3, 1337));
        else if (fn == "CellularAutomata") PCG_CellularAutomata(argI(0, 16), argI(1, 16), argF(2, 0.55f), argI(3, 3), argI(4, 1337));
        else if (fn == "BSPRooms") PCG_BSPRooms(argI(0, 20), argI(1, 20), argI(2, 4), argI(3, 6), argI(4, 1337));
        else if (fn == "DrunkardWalk") PCG_DrunkardWalk(argI(0, 80), argF(1, 6.0f), argI(2, 1337));
        else if (fn == "WaveFunctionCollapse") PCG_WaveFunctionCollapse(argI(0, 12), argI(1, 12), argI(2, 1337));
        else if (fn == "DensityFilter") PCG_DensityFilter(argF(0, 0.15f), argF(1, 1.0f));
        else if (fn == "TransformPoints") PCG_TransformPoints(argF(0, 360.0f), argF(1, 0.8f), argF(2, 1.4f), argI(3, 1337));
        else if (fn == "BoundsExclusion") PCG_BoundsExclusion(argF(0, -20.0f), argF(1, -20.0f), argF(2, 20.0f), argF(3, 20.0f));
        else if (fn == "PhysicsRelax") PCG_PhysicsRelax(argI(0, 3), argF(1, 6.0f));
        else if (fn == "VoronoiPartition") PCG_VoronoiPartition(argI(0, 5), argI(1, 1337));
        else if (fn == "SpawnEntities") PCG_SpawnEntities(argS(0));
        else if (fn == "SpawnTilemap") PCG_SpawnTilemap(argS(0), argI(1, 0));
        else if (fn == "AddCustomPoint") PCG_AddCustomPoint(argF(0, 0.0f), argF(1, 0.0f), argF(2, 1.0f), argF(3, 1.0f), argS(4));
        else if (fn == "AddRegion") PCG_AddRegion(argS(0), argF(1, -20.0f), argF(2, -20.0f), argF(3, 20.0f), argF(4, 20.0f));
        else if (fn == "FilterByRegion") PCG_FilterByRegion(argS(0));
        else if (fn == "ExcludeRegion") PCG_ExcludeRegion(argS(0));
        else if (fn == "AssignBiome") PCG_AssignBiome(argS(0), argF(1, 0.0f), argF(2, 1.0f), argI(3, 1337));
    }

    m_Regions = s_ActiveRegions;
    m_Biomes = s_ActiveBiomes;
    s_LastBakedOrExecutedPoints = *m_PreviewPoints;

    // Update preview bounds from variables or generated point cloud
    m_PreviewBoundsW = Max(20.0f, ResolveNumericExpr("bounds_w", 0.0f));
    m_PreviewBoundsH = Max(20.0f, ResolveNumericExpr("bounds_h", 0.0f));
    if (ResolveNumericExpr("bounds_w", -1.0f) < 0.0f && !m_PreviewPoints->IsEmpty())
    {
        TEVector bMin, bMax;
        m_PreviewPoints->GetBounds(bMin, bMax);
        m_PreviewBoundsW = Max(20.0f, (bMax.x - bMin.x) * 1.15f);
        m_PreviewBoundsH = Max(20.0f, (bMax.y - bMin.y) * 1.15f);
    }

    s_ActivePCGPoints = nullptr;
}

void PCGAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "PCGPlugin/PluginIcon", min, max);
}

void PCGAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    (void)size;
    EditorUtils::DrawSectionHeader("Live Generation Preview");

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float previewW = Max(80.0f, avail.x);
    float legendReserve = m_Biomes.IsEmpty() ? 4.0f : 24.0f;
    float previewH = Max(120.0f, avail.y - legendReserve);
    TEVector2 pMin = TimeGUI::GetCursorScreenPos();
    TEVector2 pMax(pMin.x + previewW, pMin.y + previewH);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    dl.AddRectFilled(pMin, pMax, TIMEGUI_COL32(15, 20, 18, 255), 4.0f);

    float cx = pMin.x + previewW * 0.5f;
    float cy = pMin.y + previewH * 0.5f;
    dl.AddLine(TEVector2(pMin.x, cy), TEVector2(pMax.x, cy), TIMEGUI_COL32(40, 65, 55, 255), 1.0f);
    dl.AddLine(TEVector2(cx, pMin.y), TEVector2(cx, pMax.y), TIMEGUI_COL32(40, 65, 55, 255), 1.0f);

    // Draw bounds box scaled to fit preview
    float scale = Min((previewW - 24.0f) / Max(10.0f, m_PreviewBoundsW), (previewH - 24.0f) / Max(10.0f, m_PreviewBoundsH));
    float bw = m_PreviewBoundsW * scale * 0.5f;
    float bh = m_PreviewBoundsH * scale * 0.5f;
    dl.AddRect(TEVector2(cx - bw, cy - bh), TEVector2(cx + bw, cy + bh), TIMEGUI_COL32(70, 160, 110, 180), 2.0f, 0, 1.5f);

    // Draw Region overlays with crisp label backdrop
    for (const auto &reg : m_Regions)
    {
        TEVector2 rMin(cx + reg.MinX * scale, cy + reg.MinY * scale);
        TEVector2 rMax(cx + reg.MaxX * scale, cy + reg.MaxY * scale);
        dl.AddRectFilled(rMin, rMax, TIMEGUI_COL32(255, 190, 60, 22), 2.0f);
        dl.AddRect(rMin, rMax, TIMEGUI_COL32(255, 190, 60, 190), 2.0f, 0, 1.5f);
        TEVector2 lblSz = TimeGUI::CalcTextSize(reg.Name);
        dl.AddRectFilled(TEVector2(rMin.x + 2.0f, rMin.y + 2.0f),
                         TEVector2(rMin.x + lblSz.x + 10.0f, rMin.y + lblSz.y + 6.0f),
                         TIMEGUI_COL32(15, 18, 22, 220), 3.0f);
        dl.AddText(TEVector2(rMin.x + 6.0f, rMin.y + 4.0f), TIMEGUI_COL32(255, 215, 100, 255), reg.Name.c_str());
    }

    if (m_PreviewPoints)
    {
        for (const auto &pt : m_PreviewPoints->GetPoints())
        {
            float px = cx + pt.Position.x * scale;
            float py = cy + pt.Position.y * scale;
            if (px < pMin.x || px > pMax.x || py < pMin.y || py > pMax.y)
                continue;
            float radius = Max(2.5f, Min(7.0f, pt.Scale.x * 3.0f));
            uint32_t col = TIMEGUI_COL32(60, TECast<uint8_t>(140.0f + 115.0f * Max(0.0f, Min(1.0f, pt.Density))), 150, 230);
            if (pt.HasAttribute("tag"))
                col = TIMEGUI_COL32(255, 215, 70, 255);
            else if (pt.HasAttribute("biome"))
                col = TimeGUI::ColorConvertFloat4ToU32(pt.Color);
            dl.AddCircleFilled(TEVector2(px, py), radius, col);
        }
    }

    TimeGUI::Dummy(TEVector2(previewW, previewH));

    // Compact Biome Legend
    if (!m_Biomes.IsEmpty())
    {
        for (size_t b = 0; b < m_Biomes.Size(); ++b)
        {
            if (b > 0) TimeGUI::SameLine();
            TimeGUI::TextColored(m_Biomes[b].Color, "[%s]", m_Biomes[b].Name.c_str());
        }
    }
}

bool PCGAssetEditor::BakePoints(const TEString &assetPath) const
{
    if (!m_PreviewPoints) return false;
    TEString outPath = assetPath.IsEmpty() ? ("Artifacts/PCG/" + m_RuleName + ".pcgbake") : (assetPath + ".pcgbake");
    TEString data = "# TimeEngine PCG Baked Point Cloud\n";
    for (const auto &pt : m_PreviewPoints->GetPoints())
    {
        const auto *biome = pt.GetAttribute("biome");
        const auto *tag = pt.GetAttribute("tag");
        data += TEString::FromFloat(pt.Position.x) + "," + TEString::FromFloat(pt.Position.y) + "," +
                TEString::FromFloat(pt.Scale.x) + "," + TEString::FromFloat(pt.Density) + "," +
                (biome ? biome->AsString() : "") + "," + (tag ? tag->AsString() : "") + "\n";
    }
    return TEFileSystem::WriteAllText(outPath, data);
}

void PCGAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    EditorUtils::DrawSectionHeader("PCG Pipeline Execution");

    float pcgAvailX = Max(120.0f, TimeGUI::GetContentRegionAvail().x);
    float halfBtnW = Max(90.0f, (pcgAvailX - 8.0f) * 0.5f);
    if (EditorUtils::SuccessIconButton("Execute", "Playback/PlayButtonIcon", TEVector2(halfBtnW, 26.0f)))
    {
        ExecutePipelineFromScript(m_CodeEditor.GetText());
        TE_CORE_INFO("[PCGAssetEditor] Executed PCG pipeline: {0} points generated.",
                     m_PreviewPoints ? m_PreviewPoints->GetCount() : 0);
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Bake Points", "UI/PackageIcon", TEVector2(halfBtnW, 26.0f)))
    {
        if (BakePoints(tab.AssetPath))
        {
            m_LastBakedCount = m_PreviewPoints ? m_PreviewPoints->GetCount() : 0;
            TE_CORE_INFO("[PCGAssetEditor] Baked {0} PCG points.", m_LastBakedCount);
        }
    }

    TimeGUI::Spacing();
    size_t count = m_PreviewPoints ? m_PreviewPoints->GetCount() : 0;
    TimeGUI::TextColored(TEColor(0.2f, 0.9f, 0.5f, 1.0f), "Points: %zu | Regions: %zu | Biomes: %zu",
                         count, m_Regions.Size(), m_Biomes.Size());
    if (m_LastBakedCount > 0)
        TimeGUI::TextDisabled("Last Baked: %zu points", m_LastBakedCount);
    TimeGUI::Separator();

    EditorUtils::DrawSectionHeader("Variables (Local Registry)");

    float availW = TimeGUI::GetContentRegionAvail().x;
    float rowStartX = TimeGUI::GetCursorPosX();
    float delBtnX = rowStartX + Max(160.0f, availW - 24.0f);
    float typeComboW = 74.0f;
    float nameInputW = Max(60.0f, delBtnX - rowStartX - typeComboW - 16.0f);

    TimeGUI::SetNextItemWidth(nameInputW);
    TimeGUI::InputTextWithHint("##PCGVarName", "Var name", m_NewVarName);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(typeComboW);
    static TEString s_NewPCGVarType = "Float";
    EditorUtils::DrawTypePicker("##PCGVarType", s_NewPCGVarType, nullptr, TETypeFilter_All);
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(delBtnX);
    bool changed = false;
    if (TimeGUI::InvisibleButton("##PCGAddVar", TEVector2(20.0f, 20.0f)) && !m_NewVarName.IsEmpty())
    {
        PCGExportVar v;
        v.Name = m_NewVarName;
        if (s_NewPCGVarType.Equals("Int", ESearchCase::IgnoreCase) || s_NewPCGVarType.Equals("Int64", ESearchCase::IgnoreCase))
            v.Type = EPCGVarType::Int;
        else if (s_NewPCGVarType.Equals("Bool", ESearchCase::IgnoreCase))
            v.Type = EPCGVarType::Bool;
        else if (s_NewPCGVarType.Equals("Float", ESearchCase::IgnoreCase) || s_NewPCGVarType.Equals("Double", ESearchCase::IgnoreCase))
            v.Type = EPCGVarType::Float;
        else
            v.Type = EPCGVarType::String;
        m_Vars.Add(v);
        changed = true;
    }
    {
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 rMin = TimeGUI::GetItemRectMin();
        TEVector2 rMax = TimeGUI::GetItemRectMax();
        TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
        UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                    TEVector2(center.x + 6.0f, center.y + 6.0f), TIMEGUI_COL32(80, 210, 120, 255));
    }

    float labelColW = 92.0f;
    float inputColX = rowStartX + labelColW;
    float inputW = Max(70.0f, delBtnX - inputColX - 8.0f);

    int removeIdx = -1;
    for (size_t i = 0; i < m_Vars.Size(); ++i)
    {
        TimeGUI::PushID(TECast<int>(i));
        PCGExportVar &v = m_Vars[i];
        TimeGUI::Text("%s", v.Name.c_str());
        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(inputColX);
        TimeGUI::SetNextItemWidth(inputW);
        if (v.Type == EPCGVarType::Float)
        {
            if (TimeGUI::DragFloat("##VFloat", &v.FloatVal, 0.05f, -10000.0f, 10000.0f, "%.2f")) changed = true;
        }
        else if (v.Type == EPCGVarType::Int)
        {
            if (TimeGUI::DragInt("##VInt", &v.IntVal, 1.0f, -999999, 999999)) changed = true;
        }
        else if (v.Type == EPCGVarType::Bool)
        {
            if (TimeGUI::Checkbox("##VBool", &v.BoolVal)) changed = true;
        }
        else
        {
            if (TimeGUI::InputText("##VStr", v.StringVal)) changed = true;
        }

        TimeGUI::SameLine();
        TimeGUI::SetCursorPosX(delBtnX);
        if (TimeGUI::InvisibleButton("##PCGDelVar", TEVector2(20.0f, 20.0f)))
            removeIdx = TECast<int>(i);
        {
            TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            TEVector2 rMin = TimeGUI::GetItemRectMin();
            TEVector2 rMax = TimeGUI::GetItemRectMax();
            TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                        TEVector2(center.x + 6.0f, center.y + 6.0f), TIMEGUI_COL32(235, 95, 95, 255));
        }
        TimeGUI::PopID();
    }
    if (removeIdx >= 0)
    {
        m_Vars.RemoveAt(TECast<size_t>(removeIdx));
        changed = true;
    }

    if (changed)
    {
        TEString updated;
        OnGraphToScript(m_WorkingGraph, updated);
        m_CodeEditor.SetText(updated);
        m_TabScripts[tab.AssetPath] = updated;
        ExecutePipelineFromScript(updated);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void PCGAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    (void)graph;
    TEString ruleName = m_RuleName.IsEmpty() ? "Sample_PCG" : m_RuleName;
    outScript = "// TimeEngine Procedural Content Generation Rules\n"
                "class " + ruleName + " : PCGRule\n\n";

    for (const auto &v : m_Vars)
    {
        if (v.Type == EPCGVarType::Float)
            outScript += "    float " + v.Name + " = " + TEString::FromFloat(v.FloatVal) + "\n";
        else if (v.Type == EPCGVarType::Int)
            outScript += "    int " + v.Name + " = " + TEString::FromInt(v.IntVal) + "\n";
        else if (v.Type == EPCGVarType::Bool)
            outScript += "    bool " + v.Name + " = " + TEString(v.BoolVal ? "true" : "false") + "\n";
        else
            outScript += "    string " + v.Name + " = \"" + v.StringVal + "\"\n";
    }

    TEString body = m_CachedGenerateBody.IsEmpty()
                        ? "    on_generate() {\n"
                          "        PCG.GenerateGrid(spacing, jitter, bounds_w, bounds_h, seed)\n"
                          "        PCG.DensityFilter(1.0 - density, 1.0)\n"
                          "        PCG.TransformPoints(360.0, 0.8, 1.4, seed)\n"
                          "        PCG.SpawnEntities(archetype)\n"
                          "    }\n"
                        : m_CachedGenerateBody;
    outScript += "\n" + body;
}

bool PCGAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    int braceDepth = 0;
    for (size_t i = 0; i < inScript.Length(); ++i)
    {
        if (inScript[i] == '{') ++braceDepth;
        else if (inScript[i] == '}') --braceDepth;
        if (braceDepth < 0) { outError = "Syntax error: unexpected '}'"; return false; }
    }
    if (braceDepth != 0) { outError = "Syntax error: unclosed '{'"; return false; }

    m_Vars.Clear();
    int genIdx = inScript.Find("on_generate()");
    if (genIdx != -1)
        m_CachedGenerateBody = inScript.Mid(TECast<size_t>(genIdx));

    TEArray<TEString> lines = inScript.Split('\n');
    int curDepth = 0;
    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (line.StartsWith("class "))
        {
            TEString rest = line.Mid(6).Trim();
            int colonIdx = rest.Find(":");
            TEString name = (colonIdx != -1) ? rest.Mid(0, TECast<size_t>(colonIdx)).Trim() : rest;
            if (!name.IsEmpty()) m_RuleName = name;
        }
        else if (curDepth == 0 && (line.StartsWith("float ") || line.StartsWith("int ") || line.StartsWith("bool ") || line.StartsWith("string ")))
        {
            int eqIdx = line.Find("=");
            if (eqIdx != -1)
            {
                TEString lhs = line.Mid(0, TECast<size_t>(eqIdx)).Trim();
                TEString rhs = line.Mid(TECast<size_t>(eqIdx + 1)).Trim();
                int spIdx = lhs.Find(" ");
                if (spIdx != -1)
                {
                    TEString typeStr = lhs.Mid(0, TECast<size_t>(spIdx)).Trim();
                    TEString varName = lhs.Mid(TECast<size_t>(spIdx + 1)).Trim();
                    PCGExportVar v;
                    v.Name = varName;
                    if (typeStr == "float") { v.Type = EPCGVarType::Float; v.FloatVal = strtof(rhs.c_str(), nullptr); }
                    else if (typeStr == "int") { v.Type = EPCGVarType::Int; v.IntVal = TECast<int>(strtol(rhs.c_str(), nullptr, 10)); }
                    else if (typeStr == "bool") { v.Type = EPCGVarType::Bool; v.BoolVal = (rhs == "true" || rhs == "1"); }
                    else { v.Type = EPCGVarType::String; rhs.Replace("\"", ""); v.StringVal = rhs; }
                    m_Vars.Add(v);
                }
            }
        }
        for (size_t c = 0; c < line.Length(); ++c)
        {
            if (line[c] == '{') ++curDepth;
            else if (line[c] == '}') --curDepth;
        }
    }

    ExecutePipelineFromScript(inScript);
    (void)outGraph;
    return true;
}

TE_REGISTER_ASSET_EDITOR(PCGAssetEditor);
