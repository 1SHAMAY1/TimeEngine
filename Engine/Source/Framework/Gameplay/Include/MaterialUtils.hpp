#pragma once
#include "EngineTypes/TEString.hpp"
#include "Material.hpp"
#include "MaterialInstance.hpp"
#include "MaterialLibrary.hpp"
#include "MaterialParamCollection.hpp"
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_CLASS()
class TE_API MaterialUtils
{
public:
    TE_FUNCTION()
    static TERef<Material> GetMaterial(const TEString &pathOrName);

    TE_FUNCTION()
    static TERef<MaterialParamCollection> GetCollection(const TEString &pathOrName);

    TE_FUNCTION()
    static TERef<MaterialInstance> CreateDynamicInstance(const TERef<Material> &baseMaterial);

    TE_FUNCTION()
    static void SetCollectionFloat(const TEString &collectionPath, const TEString &paramName, float32 value);

    TE_FUNCTION()
    static void SetCollectionColor(const TEString &collectionPath, const TEString &paramName, const TEColor &color);

    TE_FUNCTION()
    static void LerpInstanceFloat(const TERef<MaterialInstance> &target, const TEString &paramName, float32 fromVal,
                                  float32 toVal, float32 alpha);

    TE_FUNCTION()
    static void SetMaterialQuality(int32 qualityLevel);

    TE_FUNCTION()
    static int32 GetMaterialQuality();

    TE_FUNCTION()
    static float32 GetMaterialMemoryUsageMB();
};
