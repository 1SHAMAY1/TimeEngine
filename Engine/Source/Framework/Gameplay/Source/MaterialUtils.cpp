#include "PreRequisites.h"
#include "MaterialUtils.hpp"

TERef<Material> MaterialUtils::GetMaterial(const TEString &pathOrName) { return MaterialLibrary::Get(pathOrName); }

TERef<MaterialParamCollection> MaterialUtils::GetCollection(const TEString &pathOrName)
{
    return MaterialLibrary::GetCollection(pathOrName);
}

TERef<MaterialInstance> MaterialUtils::CreateDynamicInstance(const TERef<Material> &baseMaterial)
{
    return MaterialLibrary::CreateDynamicInstance(baseMaterial);
}

void MaterialUtils::SetCollectionFloat(const TEString &collectionPath, const TEString &paramName, float32 value)
{
    auto col = MaterialLibrary::GetCollection(collectionPath);
    if (col)
        col->SetFloat(paramName, value);
}

void MaterialUtils::SetCollectionColor(const TEString &collectionPath, const TEString &paramName, const TEColor &color)
{
    auto col = MaterialLibrary::GetCollection(collectionPath);
    if (col)
        col->SetColor(paramName, color);
}

void MaterialUtils::LerpInstanceFloat(const TERef<MaterialInstance> &target, const TEString &paramName, float32 fromVal,
                                      float32 toVal, float32 alpha)
{
    if (!target)
        return;
    float32 clamped = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
    target->SetFloat(paramName, fromVal + (toVal - fromVal) * clamped);
}

void MaterialUtils::SetMaterialQuality(int32 qualityLevel)
{
    if (qualityLevel < 0)
        qualityLevel = 0;
    if (qualityLevel > 4)
        qualityLevel = 4;
    MaterialLibrary::SetQualityLevel(static_cast<EMaterialQualityLevel>(qualityLevel));
}

int32 MaterialUtils::GetMaterialQuality() { return static_cast<int32>(MaterialLibrary::GetQualityLevel()); }

float32 MaterialUtils::GetMaterialMemoryUsageMB()
{
    auto stats = MaterialLibrary::GetMemoryStats();
    return static_cast<float32>(stats.EstimatedParamBytes) / (1024.0f * 1024.0f);
}
