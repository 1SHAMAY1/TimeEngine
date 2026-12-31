#include "PreRequisites.h"
#include "PCGUtils.hpp"
#include "PCGAsset.hpp"
#include "Reflection/TEReflection.hpp"
#include "Threading/Threading.hpp"

static TEMutex s_PCGCacheMutex;
static TEMap<uint64_t, TERef<PCGAsset>> s_PCGCachedAssets;

static TScriptValue RegisterAndWrapPCGAsset(const TERef<PCGAsset> &asset)
{
    if (!asset)
        return TScriptValue::Nil();
    const uint64_t key = reinterpret_cast<uint64_t>(asset.get());
    {
        TELockGuard<TEMutex> lock(s_PCGCacheMutex);
        s_PCGCachedAssets[key] = asset;
    }
    TETypeId typeId = TEReflectionRegistry::Get().FindTypeId("PCGAsset");
    if (typeId == TE_INVALID_TYPE_ID)
        typeId = TEReflectionRegistry::Get().InternTypeId("PCGAsset");
    return TScriptValue::ObjectRef(key, typeId);
}

float32 PCGUtils::EvaluateNoise2D(float32 x, float32 y, int32 seed, int32 octaves)
{
    return PCGNoise::FBMNoise2D(x, y, TECast<uint32>(seed), octaves);
}

int32 PCGUtils::Hash2D(int32 x, int32 y, int32 seed)
{
    return TECast<int32>(PCGNoise::Hash(TECast<uint32>(x), TECast<uint32>(y), TECast<uint32>(seed)));
}

int32 PCGUtils::EvaluateAssetPointCount(const TEString &assetPath, int32 seedOverride)
{
    auto asset = CreateRef<PCGAsset>();
    const TEString resolved = PCGEngine::ResolveAssetPath(assetPath);
    if (!asset->LoadFromFile(resolved))
        return 0;
    if (seedOverride >= 0)
        asset->GetConfig().Seed = TECast<uint32>(seedOverride);
    asset->Execute();
    return asset->GetPointCount();
}

TScriptValue PCGUtils::EvaluateAsset(const TEString &assetPath, int32 seedOverride)
{
    auto asset = CreateRef<PCGAsset>();
    const TEString resolved = PCGEngine::ResolveAssetPath(assetPath);
    if (!asset->LoadFromFile(resolved))
        return TScriptValue::Nil();
    if (seedOverride >= 0)
        asset->GetConfig().Seed = TECast<uint32>(seedOverride);
    asset->Execute();
    return RegisterAndWrapPCGAsset(asset);
}

TScriptValue PCGUtils::EvaluateChunk(const TEString &assetPath, int32 chunkX, int32 chunkY, int32 seedOverride)
{
    auto asset = CreateRef<PCGAsset>();
    const TEString resolved = PCGEngine::ResolveAssetPath(assetPath);
    if (!asset->LoadFromFile(resolved))
        return TScriptValue::Nil();
    asset->GetConfig().ChunkX = chunkX;
    asset->GetConfig().ChunkY = chunkY;
    if (seedOverride >= 0)
        asset->GetConfig().Seed = TECast<uint32>(seedOverride);
    asset->Execute();
    return RegisterAndWrapPCGAsset(asset);
}

void PCGUtils::ReleaseAsset(const TScriptValue &pcgObj)
{
    if (pcgObj.type != EScriptValueType::ObjectRef || pcgObj.handleVal.id == 0)
        return;
    TELockGuard<TEMutex> lock(s_PCGCacheMutex);
    s_PCGCachedAssets.Remove(pcgObj.handleVal.id);
}

void PCGUtils::ClearCachedAssets()
{
    TELockGuard<TEMutex> lock(s_PCGCacheMutex);
    s_PCGCachedAssets.Clear();
}
