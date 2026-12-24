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
    TE_FUNCTION(Static, Public)
    static TERef<Material> GetMaterial(const TEString &pathOrName);

    TE_FUNCTION(Static, Public)
    static TERef<MaterialParamCollection> GetCollection(const TEString &pathOrName);

    TE_FUNCTION(Static, Public)
    static TERef<MaterialInstance> CreateDynamicInstance(const TERef<Material> &baseMaterial);

    TE_FUNCTION(Static, Public)
    static void SetCollectionFloat(const TEString &collectionPath, const TEString &paramName, float32 value);

    TE_FUNCTION(Static, Public)
    static void SetCollectionColor(const TEString &collectionPath, const TEString &paramName, const TEColor &color);

    TE_FUNCTION(Static, Public)
    static void LerpInstanceFloat(const TERef<MaterialInstance> &target, const TEString &paramName, float32 fromVal,
                                  float32 toVal, float32 alpha);

    TE_FUNCTION(Static, Public)
    static void SetMaterialQuality(int32 qualityLevel);

    TE_FUNCTION(Static, Public)
    static int32 GetMaterialQuality();

    TE_FUNCTION(Static, Public)
    static float32 GetMaterialMemoryUsageMB();
};
