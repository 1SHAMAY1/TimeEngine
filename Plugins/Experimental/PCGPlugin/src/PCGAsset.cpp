#include "PreRequisites.h"
#include "PCGAsset.hpp"
#include "EngineTypes/TETime.hpp"
#include "Log.h"
#include "PCGModuleAsset.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Threading/Threading.hpp"

static TEMutex s_PCGScriptCacheMutex;
static TEMap<TEString, TERef<TScriptAsset>> s_PCGScriptCache;

static TERef<TScriptAsset> GetOrCompilePCGScript(const TEString &source)
{
    TELockGuard<TEMutex> lock(s_PCGScriptCacheMutex);
    if (TERef<TScriptAsset> *found = s_PCGScriptCache.Find(source); found && *found)
        return *found;
    auto asset = CreateRef<TScriptAsset>(source);
    if (s_PCGScriptCache.Size() > 256)
        s_PCGScriptCache.Clear();
    s_PCGScriptCache[source] = asset;
    return asset;
}

bool PCGAsset::LoadFromFile(const TEString &path)
{
    if (!PCGEngine::LoadAssetFromFile(path, m_Config))
        return false;
    m_SourcePath = path;
    return true;
}

bool PCGAsset::SaveToFile(const TEString &path)
{
    if (!PCGEngine::SaveAssetToFile(m_Config, path))
        return false;
    m_SourcePath = path;
    return true;
}

bool PCGAsset::LoadAsset(const TEString &path) { return LoadFromFile(PCGEngine::ResolveAssetPath(path, m_SourcePath)); }

void PCGAsset::Begin(int32 seed)
{
    m_Config.Seed = TECast<uint32>(seed);
    Clear();
}

void PCGAsset::Clear()
{
    m_Result.Points.Clear();
    m_Result.Grid.Clear();
    m_Result.Rooms.Clear();
    m_Result.Paths.Clear();
    m_Result.NoiseTexture.AlphaValues.Clear();
    m_Result.NoiseTexture.Width = 0;
    m_Result.NoiseTexture.Height = 0;
    m_Result.ElapsedMs = 0.0;
}

void PCGAsset::SyncParamsToScript(TScriptInstance &inst) const
{
    inst.SetPropertyValue("seed", TScriptValue::Number(TECast<float64>(m_Config.Seed)));
    inst.SetPropertyValue("chunk_x", TScriptValue::Number(TECast<float64>(m_Config.ChunkX)));
    inst.SetPropertyValue("chunk_y", TScriptValue::Number(TECast<float64>(m_Config.ChunkY)));
    inst.SetPropertyValue("grid_width", TScriptValue::Number(TECast<float64>(m_Config.GridWidth)));
    inst.SetPropertyValue("grid_height", TScriptValue::Number(TECast<float64>(m_Config.GridHeight)));
    inst.SetPropertyValue("spacing", TScriptValue::Number(TECast<float64>(m_Config.Spacing)));
    inst.SetPropertyValue("target_count", TScriptValue::Number(TECast<float64>(m_Config.TargetCount)));
    inst.SetPropertyValue("room_count", TScriptValue::Number(TECast<float64>(m_Config.RoomCount)));
    inst.SetPropertyValue("noise_frequency", TScriptValue::Number(TECast<float64>(m_Config.NoiseFrequency)));
    inst.SetPropertyValue("noise_octaves", TScriptValue::Number(TECast<float64>(m_Config.NoiseOctaves)));
    inst.SetPropertyValue("noise_threshold", TScriptValue::Number(TECast<float64>(m_Config.NoiseThreshold)));

    for (auto it = m_Params.GetAll().begin(); it != m_Params.GetAll().end(); ++it)
    {
        const PCGParamEntry &e = it->second;
        switch (e.Type)
        {
        case EPCGParamType::Float:
            inst.SetPropertyValue(it->first, TScriptValue::Number(TECast<float64>(e.FloatValue)));
            break;
        case EPCGParamType::Int:
            inst.SetPropertyValue(it->first, TScriptValue::Number(TECast<float64>(e.IntValue)));
            break;
        case EPCGParamType::Bool:
            inst.SetPropertyValue(it->first, TScriptValue::Bool(e.BoolValue));
            break;
        case EPCGParamType::String:
            inst.SetPropertyValue(it->first, TScriptValue::String(e.StringValue));
            break;
        case EPCGParamType::Vector2:
            inst.SetPropertyValue(it->first, TScriptValue::Vec2(e.Vec2Value));
            break;
        }
    }
}

void PCGAsset::RunScriptSource(const TEString &source, const char *entryFuncName, const TEString &label)
{
    if (source.Trim().IsEmpty())
        return;

    TERef<TScriptAsset> scriptAsset = GetOrCompilePCGScript(source);
    if (!scriptAsset || !scriptAsset->ASTValid)
    {
        TE_CORE_WARN("[PCGPlugin] Failed to compile TScript in '{0}': {1}", label.c_str(),
                     scriptAsset ? scriptAsset->CompileError.c_str() : "null");
        return;
    }

    auto inst = CreateScope<TScriptInstance>();
    inst->LoadFromAsset(*scriptAsset);
    inst->BindObject(this, "PCGAsset");
    SyncParamsToScript(*inst);

    inst->DispatchReady();
    if (entryFuncName && entryFuncName[0] != '\0')
    {
        if (!inst->Interpreter.HasFunction(entryFuncName))
        {
            TE_CORE_WARN("[PCGPlugin] Script '{0}' missing entry function '{1}' (PCGAsset class={2})", label.c_str(),
                         entryFuncName, TEReflectionRegistry::Get().FindClass("PCGAsset") ? "ok" : "null");
        }
        else
        {
            inst->CallFunction(entryFuncName);
        }
    }
    const TEString &err = inst->Interpreter.GetRuntimeError();
    if (!err.IsEmpty())
        TE_CORE_WARN("[PCGPlugin] TScript runtime error in '{0}': {1}", label.c_str(), err.c_str());
}

void PCGAsset::Execute()
{
    if (m_IsExecutingScript)
    {
        PCGEngine::Execute(m_Config, m_Result, m_SourcePath);
        return;
    }

    const TETimePoint tStart = TETimePoint::Now();

    // 1. Hydrate runtime params: shared ParamCollection defaults, then per-asset overrides
    m_Params.Clear();
    if (!m_Config.ParamCollectionPath.IsEmpty())
    {
        const TEString resolvedCol = PCGEngine::ResolveAssetPath(m_Config.ParamCollectionPath, m_SourcePath);
        PCGParamCollection col;
        if (col.LoadFromFile(resolvedCol))
        {
            for (auto it = col.Params.GetAll().begin(); it != col.Params.GetAll().end(); ++it)
            {
                const PCGParamEntry &e = it->second;
                switch (e.Type)
                {
                case EPCGParamType::Float:
                    m_Params.SetFloat(it->first, e.FloatValue, e.MinValue, e.MaxValue);
                    break;
                case EPCGParamType::Int:
                    m_Params.SetInt(it->first, e.IntValue);
                    break;
                case EPCGParamType::Bool:
                    m_Params.SetBool(it->first, e.BoolValue);
                    break;
                case EPCGParamType::String:
                    m_Params.SetString(it->first, e.StringValue);
                    break;
                case EPCGParamType::Vector2:
                    m_Params.SetVec2(it->first, e.Vec2Value);
                    break;
                }
            }
        }
        else
        {
            TE_CORE_WARN("[PCGPlugin] ParamCollection not found: '{}'", m_Config.ParamCollectionPath.c_str());
        }
    }

    for (size_t i = 0; i < m_Config.Params.Size(); ++i)
    {
        const PCGParamEntry &e = m_Config.Params[i];
        switch (e.Type)
        {
        case EPCGParamType::Float:
            m_Params.SetFloat(e.Name, e.FloatValue, e.MinValue, e.MaxValue);
            break;
        case EPCGParamType::Int:
            m_Params.SetInt(e.Name, e.IntValue);
            break;
        case EPCGParamType::Bool:
            m_Params.SetBool(e.Name, e.BoolValue);
            break;
        case EPCGParamType::String:
            m_Params.SetString(e.Name, e.StringValue);
            break;
        case EPCGParamType::Vector2:
            m_Params.SetVec2(e.Name, e.Vec2Value);
            break;
        }
    }

    // 2. Run pure deterministic base generator
    PCGEngine::Execute(m_Config, m_Result, m_SourcePath);

    // 3. Execute chained PCGModule scripts & asset ---TSCRIPT--- bound directly to this PCGAsset
    if (m_Config.EnableTScript)
    {
        m_IsExecutingScript = true;

        for (size_t i = 0; i < m_Config.ModulePaths.Size(); ++i)
        {
            const TEString resolvedMod = PCGEngine::ResolveAssetPath(m_Config.ModulePaths[i], m_SourcePath);
            PCGModuleAsset mod;
            if (mod.LoadFromFile(resolvedMod))
                RunScriptSource(mod.GetTScriptCode(), "on_apply", m_Config.ModulePaths[i]);
            else
                TE_CORE_WARN("[PCGPlugin] PCGModule not found: '{}'", m_Config.ModulePaths[i].c_str());
        }

        if (!m_Config.TScriptCode.Trim().IsEmpty())
            RunScriptSource(m_Config.TScriptCode, "on_generate", m_Config.Name);

        m_IsExecutingScript = false;
    }

    const TETimePoint tEnd = TETimePoint::Now();
    m_Result.ElapsedMs = (tEnd - tStart).AsMilliseconds();
}

void PCGAsset::SetBounds(float32 minX, float32 minY, float32 maxX, float32 maxY)
{
    m_Config.BoundsMin = TEVector2(minX, minY);
    m_Config.BoundsMax = TEVector2(maxX, maxY);
}

void PCGAsset::SetChunk(int32 chunkX, int32 chunkY)
{
    m_Config.ChunkX = chunkX;
    m_Config.ChunkY = chunkY;
}

void PCGAsset::SetModeId(const TEString &modeId) { m_Config.ModeId = modeId; }

void PCGAsset::SetQualityTier(int32 tier)
{
    if (tier < 0)
        tier = 0;
    if (tier > 4)
        tier = 4;
    m_Config.QualityTier = TECast<EPCGQualityTier>(tier);
}

void PCGAsset::AddModule(const TEString &modulePath)
{
    if (!modulePath.IsEmpty())
        m_Config.ModulePaths.Add(modulePath);
}

void PCGAsset::ClearModules() { m_Config.ModulePaths.Clear(); }

void PCGAsset::GenerateOpenWorldChunk(int32 chunkX, int32 chunkY)
{
    m_Config.ChunkX = chunkX;
    m_Config.ChunkY = chunkY;
    PCGEngine::GenerateOpenWorldChunk(m_Config, chunkX, chunkY, m_Result);
}

void PCGAsset::GenerateOpenWorldWithSpine(int32 chunkX, int32 chunkY)
{
    m_Config.ChunkX = chunkX;
    m_Config.ChunkY = chunkY;
    PCGEngine::GenerateOpenWorldWithSpine(m_Config, chunkX, chunkY, m_Result);
}

void PCGAsset::GenerateLinearLevel(int32 roomCount)
{
    m_Config.RoomCount = roomCount;
    PCGEngine::GenerateLinearLevel(m_Config, m_Result);
}

void PCGAsset::GenerateSideScroller(int32 width, int32 height, float32 platformDensity)
{
    m_Config.GridWidth = width;
    m_Config.GridHeight = height;
    m_Config.PlatformDensity = platformDensity;
    PCGEngine::GenerateSideScroller(m_Config, m_Result);
}

void PCGAsset::SetNodeRoles(const TEString &pipeDelimitedRoles)
{
    m_Config.NodeLayout.RoleSequence.Clear();
    TEArray<TEString> parts = pipeDelimitedRoles.Split('|');
    for (size_t i = 0; i < parts.Size(); ++i)
    {
        const TEString trimmed = parts[i].Trim();
        if (!trimmed.IsEmpty())
            m_Config.NodeLayout.RoleSequence.Add(trimmed);
    }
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
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::GenerateRandom(int32 count)
{
    m_Config.TargetCount = count;
    PCGEngine::RandomScatter(m_Config, m_Result.Points);
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::GeneratePoisson(float32 minDistance, int32 maxCount)
{
    m_Config.Spacing = minDistance;
    m_Config.TargetCount = maxCount;
    PCGEngine::PoissonDisk(m_Config, m_Result.Points);
    return TECast<int32>(m_Result.Points.GetCount());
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
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::FilterPointsByAlphaMask(float32 threshold)
{
    PCGEngine::FilterByAlphaMask(m_Result.Points, m_Result.NoiseTexture, m_Config.BoundsMin, m_Config.BoundsMax,
                                 threshold);
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::FilterPointsByGrid(int32 disallowedFlags)
{
    PCGEngine::FilterPointsByGrid(m_Result.Points, m_Result.Grid, m_Config.BoundsMin, m_Config.BoundsMax,
                                  TECast<uint32>(disallowedFlags));
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::ExcludeCircle(float32 centerX, float32 centerY, float32 radius)
{
    PCGEngine::ExcludeCircleRegion(m_Result.Points, TEVector2(centerX, centerY), radius);
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::ExcludeRect(float32 centerX, float32 centerY, float32 halfW, float32 halfH)
{
    PCGRegionDef reg;
    reg.Shape = EPCGRegionShape::Rect;
    reg.Center = TEVector2(centerX, centerY);
    reg.HalfExtents = TEVector2(halfW, halfH);
    reg.Exclude = true;
    PCGEngine::ExcludeRegion(m_Result.Points, reg);
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::ExcludeSegment(float32 x0, float32 y0, float32 x1, float32 y1, float32 width)
{
    PCGRegionDef reg;
    reg.Shape = EPCGRegionShape::Segment;
    reg.Center = TEVector2(x0, y0);
    reg.EndPoint = TEVector2(x1, y1);
    reg.Width = width;
    reg.Exclude = true;
    PCGEngine::ExcludeRegion(m_Result.Points, reg);
    return TECast<int32>(m_Result.Points.GetCount());
}

void PCGAsset::AddExcludeCircle(const TEString &name, float32 centerX, float32 centerY, float32 radius)
{
    PCGRegionDef reg;
    reg.Name = name;
    reg.Shape = EPCGRegionShape::Circle;
    reg.Center = TEVector2(centerX, centerY);
    reg.Radius = radius;
    reg.Exclude = true;
    m_Config.Regions.Add(reg);
}

void PCGAsset::AddExcludeRect(const TEString &name, float32 centerX, float32 centerY, float32 halfW, float32 halfH)
{
    PCGRegionDef reg;
    reg.Name = name;
    reg.Shape = EPCGRegionShape::Rect;
    reg.Center = TEVector2(centerX, centerY);
    reg.HalfExtents = TEVector2(halfW, halfH);
    reg.Exclude = true;
    m_Config.Regions.Add(reg);
}

void PCGAsset::AddExcludeSegment(const TEString &name, float32 x0, float32 y0, float32 x1, float32 y1, float32 width)
{
    PCGRegionDef reg;
    reg.Name = name;
    reg.Shape = EPCGRegionShape::Segment;
    reg.Center = TEVector2(x0, y0);
    reg.EndPoint = TEVector2(x1, y1);
    reg.Width = width;
    reg.Exclude = true;
    m_Config.Regions.Add(reg);
}

void PCGAsset::ClearRegions() { m_Config.Regions.Clear(); }

void PCGAsset::ClearPaths()
{
    m_Config.InputPaths.Clear();
    m_Result.Paths.Clear();
}

int32 PCGAsset::AddPath(const TEString &name, int32 mode, bool closed, float32 cornerRadius, float32 defaultWidth)
{
    if (mode < 0)
        mode = 0;
    if (mode > 2)
        mode = 2;
    TEPath2D path;
    path.Name = name;
    path.Mode = TECast<EPath2DMode>(mode);
    path.Closed = closed;
    path.CornerRadius = cornerRadius;
    path.DefaultWidth = defaultWidth;
    m_Result.Paths.Add(path);
    return TECast<int32>(m_Result.Paths.Size() - 1);
}

int32 PCGAsset::AddPathPoint(int32 pathIndex, float32 x, float32 y, float32 width)
{
    if (pathIndex < 0 || TECast<size_t>(pathIndex) >= m_Result.Paths.Size())
        return -1;
    TEPath2D &path = m_Result.Paths[TECast<size_t>(pathIndex)];
    if (width > 0.0f)
        return path.AddPointWithWidth(TEVector2(x, y), width);
    return path.AddPoint(TEVector2(x, y));
}

void PCGAsset::StampPathOntoGrid(int32 pathIndex, int32 cellType, int32 setFlags, float32 widthOverride)
{
    if (pathIndex < 0 || TECast<size_t>(pathIndex) >= m_Result.Paths.Size())
        return;
    PCGEngine::StampPathOntoGrid(m_Result.Grid, m_Result.Paths[TECast<size_t>(pathIndex)], m_Config.BoundsMin,
                                 m_Config.BoundsMax, cellType, TECast<uint32>(setFlags), widthOverride);
}

int32 PCGAsset::ExcludeAlongPath(int32 pathIndex, float32 extraMargin)
{
    if (pathIndex < 0 || TECast<size_t>(pathIndex) >= m_Result.Paths.Size())
        return TECast<int32>(m_Result.Points.GetCount());
    PCGEngine::ExcludeAlongPath(m_Result.Points, m_Result.Paths[TECast<size_t>(pathIndex)], extraMargin);
    return TECast<int32>(m_Result.Points.GetCount());
}

int32 PCGAsset::ScatterAlongPath(int32 pathIndex, float32 spacing, float32 lateralOffset, const TEString &tag)
{
    if (pathIndex < 0 || TECast<size_t>(pathIndex) >= m_Result.Paths.Size())
        return TECast<int32>(m_Result.Points.GetCount());
    PCGEngine::ScatterAlongPath(m_Result.Points, m_Result.Paths[TECast<size_t>(pathIndex)], spacing, lateralOffset,
                                m_Config.Seed, tag);
    return TECast<int32>(m_Result.Points.GetCount());
}

void PCGAsset::ClearBiomes() { m_Config.Biomes.Clear(); }

void PCGAsset::AddBiome(const TEString &name, float32 minNoise, float32 maxNoise, float32 minMoisture,
                        float32 maxMoisture, int32 cellType, int32 elevation, int32 cellFlags, float32 r, float32 g,
                        float32 b, float32 a)
{
    PCGBiomeDef bDef;
    bDef.Name = name;
    bDef.MinNoise = minNoise;
    bDef.MaxNoise = maxNoise;
    bDef.MinMoisture = minMoisture;
    bDef.MaxMoisture = maxMoisture;
    bDef.CellType = cellType;
    bDef.Elevation = elevation;
    bDef.CellFlags = TECast<uint32>(cellFlags);
    bDef.DebugColor = TEVector4(r, g, b, a);
    m_Config.Biomes.Add(bDef);
}

void PCGAsset::AssignBiomes(float32 frequency)
{
    PCGEngine::AssignBiomes(m_Result.Points, m_Config.Seed, frequency, m_Config.Biomes);
}

void PCGAsset::AssignPointBiomesFromGrid()
{
    PCGEngine::AssignPointBiomesFromGrid(m_Result.Points, m_Result.Grid, m_Config.BoundsMin, m_Config.BoundsMax,
                                         m_Config.Biomes);
}

void PCGAsset::CreateGrid(int32 width, int32 height)
{
    const PCGScalabilityProfile prof = PCGScalabilityProfile::ForTier(m_Config.QualityTier);
    const int32 w = (width < prof.MaxGridSize) ? width : prof.MaxGridSize;
    const int32 h = (height < prof.MaxGridSize) ? height : prof.MaxGridSize;
    m_Result.Grid.Resize(w, h);
}

void PCGAsset::SetCell(int32 x, int32 y, int32 cellType, int32 elevation, int32 flags)
{
    if (!m_Result.Grid.IsValid(x, y))
        return;
    PCGCell &c = m_Result.Grid.At(x, y);
    c.CellType = cellType;
    c.Elevation = elevation;
    c.TagFlags = TECast<uint32>(flags);
}

int32 PCGAsset::GetCellType(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? m_Result.Grid.At(x, y).CellType : 0;
}

int32 PCGAsset::GetCellElevation(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? m_Result.Grid.At(x, y).Elevation : 0;
}

int32 PCGAsset::GetCellFlags(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? TECast<int32>(m_Result.Grid.At(x, y).TagFlags) : 0;
}

int32 PCGAsset::GetCellMask(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? TECast<int32>(m_Result.Grid.At(x, y).NeighborMask) : 0;
}

int32 PCGAsset::GetCellBiomeIndex(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? m_Result.Grid.At(x, y).BiomeIndex : 0;
}

TEString PCGAsset::GetCellTileTag(int32 x, int32 y) const
{
    return m_Result.Grid.IsValid(x, y) ? m_Result.Grid.At(x, y).ResolvedTileTag : TEString("");
}

bool PCGAsset::HasCellFlag(int32 x, int32 y, int32 flag) const
{
    return m_Result.Grid.IsValid(x, y) && ((m_Result.Grid.At(x, y).TagFlags & TECast<uint32>(flag)) != 0);
}

void PCGAsset::FillGridByNoise(float32 frequency, int32 octaves)
{
    const int32 gw = m_Result.Grid.GetWidth();
    const int32 gh = m_Result.Grid.GetHeight();
    for (int32 y = 0; y < gh; ++y)
    {
        for (int32 x = 0; x < gw; ++x)
        {
            const float32 n = PCGNoise::FBMNoise2D(TECast<float32>(x) * frequency, TECast<float32>(y) * frequency,
                                                   m_Config.Seed, octaves);
            const float32 m = m_Config.UseMoistureBiomeMap
                                  ? PCGNoise::FBMNoise2D(TECast<float32>(x) * m_Config.MoistureFrequency,
                                                         TECast<float32>(y) * m_Config.MoistureFrequency,
                                                         m_Config.Seed ^ 0x4B1D0E31u, m_Config.MoistureOctaves)
                                  : 0.5f;
            PCGCell &c = m_Result.Grid.At(x, y);
            if (!m_Config.Biomes.IsEmpty())
            {
                const int32 bi = PCGEngine::ClassifyBiome(n, m, m_Config.UseMoistureBiomeMap, m_Config.Biomes);
                const PCGBiomeDef &bd = m_Config.Biomes[TECast<size_t>(bi)];
                c.BiomeIndex = bi;
                c.CellType = bd.CellType;
                c.Elevation = bd.Elevation;
                c.TagFlags = bd.CellFlags;
            }
            else
            {
                // Neutral fallback when no biomes are authored (zero hardcoded water/land cutoffs)
                c.BiomeIndex = 0;
                c.CellType = 1;
                c.Elevation = (n >= 0.5f) ? 2 : 1;
                c.TagFlags = PCGCellFlag_Walkable;
            }
        }
    }
}

void PCGAsset::ClearAutoTileRules() { m_Config.AutoTileRules.Clear(); }

void PCGAsset::AddAutoTileRule(const TEString &name, int32 targetCellType, int32 reqMask, int32 forbidMask,
                               int32 minElevDelta, int32 maxElevDelta, const TEString &outputTag, int32 setFlags)
{
    PCGAutoTileRule rule;
    rule.Name = name;
    rule.TargetCellType = targetCellType;
    rule.RequiredMask = TECast<uint8>(reqMask);
    rule.ForbiddenMask = TECast<uint8>(forbidMask);
    rule.MinElevDelta = minElevDelta;
    rule.MaxElevDelta = maxElevDelta;
    rule.OutputTileTag = outputTag;
    rule.SetFlags = TECast<uint32>(setFlags);
    m_Config.AutoTileRules.Add(rule);
}

void PCGAsset::ApplyAutoTileRules() { m_Result.Grid.ApplyAutoTileRules(m_Config.AutoTileRules); }

int32 PCGAsset::PlaceStairs(int32 maxStairs)
{
    return m_Result.Grid.PlaceStairsBetweenElevations(m_Config.Seed, maxStairs);
}

void PCGAsset::AddRoom(const TEString &role, float32 cx, float32 cy, float32 w, float32 h, int32 connectToId)
{
    PCGRoomDef rm;
    rm.Id = TECast<int32>(m_Result.Rooms.Size());
    rm.Role = role;
    rm.Center = TEVector2(cx, cy);
    rm.Size = TEVector2(w, h);
    rm.ConnectedToId = connectToId;
    m_Result.Rooms.Add(rm);
}

void PCGAsset::SetParam(const TEString &name, float32 value) { m_Params.SetFloat(name, value); }
float32 PCGAsset::GetParam(const TEString &name, float32 defaultValue) const
{
    return m_Params.GetFloat(name, defaultValue);
}
void PCGAsset::SetParamInt(const TEString &name, int32 value) { m_Params.SetInt(name, value); }
int32 PCGAsset::GetParamInt(const TEString &name, int32 defaultValue) const
{
    return m_Params.GetInt(name, defaultValue);
}
void PCGAsset::SetParamBool(const TEString &name, bool value) { m_Params.SetBool(name, value); }
bool PCGAsset::GetParamBool(const TEString &name, bool defaultValue) const
{
    return m_Params.GetBool(name, defaultValue);
}
void PCGAsset::SetParamString(const TEString &name, const TEString &value) { m_Params.SetString(name, value); }
TEString PCGAsset::GetParamString(const TEString &name, const TEString &defaultValue) const
{
    return m_Params.GetString(name, defaultValue);
}
void PCGAsset::SetParamVec2(const TEString &name, float32 x, float32 y) { m_Params.SetVec2(name, TEVector2(x, y)); }
float32 PCGAsset::GetParamVec2X(const TEString &name, float32 defaultX) const
{
    return m_Params.GetVec2(name, TEVector2(defaultX, 0.0f)).x;
}
float32 PCGAsset::GetParamVec2Y(const TEString &name, float32 defaultY) const
{
    return m_Params.GetVec2(name, TEVector2(0.0f, defaultY)).y;
}

bool PCGAsset::LoadParamCollection(const TEString &path)
{
    PCGParamCollection col;
    if (!col.LoadFromFile(PCGEngine::ResolveAssetPath(path, m_SourcePath)))
        return false;
    for (auto it = col.Params.GetAll().begin(); it != col.Params.GetAll().end(); ++it)
    {
        const PCGParamEntry &e = it->second;
        switch (e.Type)
        {
        case EPCGParamType::Float:
            m_Params.SetFloat(it->first, e.FloatValue, e.MinValue, e.MaxValue);
            break;
        case EPCGParamType::Int:
            m_Params.SetInt(it->first, e.IntValue);
            break;
        case EPCGParamType::Bool:
            m_Params.SetBool(it->first, e.BoolValue);
            break;
        case EPCGParamType::String:
            m_Params.SetString(it->first, e.StringValue);
            break;
        case EPCGParamType::Vector2:
            m_Params.SetVec2(it->first, e.Vec2Value);
            break;
        }
    }
    return true;
}

float32 PCGAsset::GetPointX(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? pts[TECast<size_t>(index)].Position.x : 0.0f;
}
float32 PCGAsset::GetPointY(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? pts[TECast<size_t>(index)].Position.y : 0.0f;
}
float32 PCGAsset::GetPointScale(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? pts[TECast<size_t>(index)].Scale : 1.0f;
}
float32 PCGAsset::GetPointRotationDeg(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? pts[TECast<size_t>(index)].RotationDeg : 0.0f;
}
float32 PCGAsset::GetPointDensity(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? pts[TECast<size_t>(index)].Density : 0.0f;
}
int32 PCGAsset::GetPointBiomeIndex(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? pts[TECast<size_t>(index)].BiomeIndex : 0;
}
int32 PCGAsset::GetPointSeed(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? TECast<int32>(pts[TECast<size_t>(index)].Seed) : 0;
}
TEString PCGAsset::GetPointTag(int32 index) const
{
    const auto &pts = m_Result.Points.GetPoints();
    return (index >= 0 && TECast<size_t>(index) < pts.Size()) ? pts[TECast<size_t>(index)].Tag : TEString("");
}

TEString PCGAsset::GetRoomRole(int32 index) const
{
    return (index >= 0 && TECast<size_t>(index) < m_Result.Rooms.Size()) ? m_Result.Rooms[TECast<size_t>(index)].Role
                                                                         : TEString("");
}
float32 PCGAsset::GetRoomCenterX(int32 index) const
{
    return (index >= 0 && TECast<size_t>(index) < m_Result.Rooms.Size())
               ? m_Result.Rooms[TECast<size_t>(index)].Center.x
               : 0.0f;
}
float32 PCGAsset::GetRoomCenterY(int32 index) const
{
    return (index >= 0 && TECast<size_t>(index) < m_Result.Rooms.Size())
               ? m_Result.Rooms[TECast<size_t>(index)].Center.y
               : 0.0f;
}
float32 PCGAsset::GetRoomWidth(int32 index) const
{
    return (index >= 0 && TECast<size_t>(index) < m_Result.Rooms.Size()) ? m_Result.Rooms[TECast<size_t>(index)].Size.x
                                                                         : 0.0f;
}
float32 PCGAsset::GetRoomHeight(int32 index) const
{
    return (index >= 0 && TECast<size_t>(index) < m_Result.Rooms.Size()) ? m_Result.Rooms[TECast<size_t>(index)].Size.y
                                                                         : 0.0f;
}
int32 PCGAsset::GetRoomConnectedTo(int32 index) const
{
    return (index >= 0 && TECast<size_t>(index) < m_Result.Rooms.Size())
               ? m_Result.Rooms[TECast<size_t>(index)].ConnectedToId
               : -1;
}

TEString PCGAsset::GetPathName(int32 pathIndex) const
{
    return (pathIndex >= 0 && TECast<size_t>(pathIndex) < m_Result.Paths.Size())
               ? m_Result.Paths[TECast<size_t>(pathIndex)].Name
               : TEString("");
}
int32 PCGAsset::GetPathPointCount(int32 pathIndex) const
{
    return (pathIndex >= 0 && TECast<size_t>(pathIndex) < m_Result.Paths.Size())
               ? m_Result.Paths[TECast<size_t>(pathIndex)].GetPointCount()
               : 0;
}
float32 PCGAsset::GetPathLength(int32 pathIndex) const
{
    return (pathIndex >= 0 && TECast<size_t>(pathIndex) < m_Result.Paths.Size())
               ? m_Result.Paths[TECast<size_t>(pathIndex)].GetTotalLength()
               : 0.0f;
}
float32 PCGAsset::SamplePathX(int32 pathIndex, float32 distance) const
{
    return (pathIndex >= 0 && TECast<size_t>(pathIndex) < m_Result.Paths.Size())
               ? m_Result.Paths[TECast<size_t>(pathIndex)].EvaluateAtDistance(distance).x
               : 0.0f;
}
float32 PCGAsset::SamplePathY(int32 pathIndex, float32 distance) const
{
    return (pathIndex >= 0 && TECast<size_t>(pathIndex) < m_Result.Paths.Size())
               ? m_Result.Paths[TECast<size_t>(pathIndex)].EvaluateAtDistance(distance).y
               : 0.0f;
}
float32 PCGAsset::GetPathDistanceTo(int32 pathIndex, float32 x, float32 y) const
{
    return (pathIndex >= 0 && TECast<size_t>(pathIndex) < m_Result.Paths.Size())
               ? m_Result.Paths[TECast<size_t>(pathIndex)].DistanceTo(TEVector2(x, y))
               : 0.0f;
}
float32 PCGAsset::GetPathWidthAt(int32 pathIndex, float32 distance) const
{
    return (pathIndex >= 0 && TECast<size_t>(pathIndex) < m_Result.Paths.Size())
               ? m_Result.Paths[TECast<size_t>(pathIndex)].GetWidthAtDistance(distance)
               : 0.0f;
}

TEString PCGAsset::GetBiomeName(int32 index) const
{
    return (index >= 0 && TECast<size_t>(index) < m_Config.Biomes.Size()) ? m_Config.Biomes[TECast<size_t>(index)].Name
                                                                          : TEString("");
}
