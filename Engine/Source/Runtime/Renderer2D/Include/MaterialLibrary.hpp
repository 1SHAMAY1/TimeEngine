#pragma once
#include "EngineTypes/TEMap.hpp"
#include "Material.hpp"
#include "MaterialInstance.hpp"
#include "MaterialParamCollection.hpp"
#include "PreRequisites.h"

class TE_API MaterialLibrary
{
public:
    static void Register(const TEString &name, const TERef<Material> &material);
    static TERef<Material> Get(const TEString &name);
    static bool Exists(const TEString &name);
    static void Clear();

    // MaterialParamCollection Cache (O(1) shared global parameters)
    static void RegisterCollection(const TEString &nameOrPath, const TERef<MaterialParamCollection> &collection);
    static TERef<MaterialParamCollection> GetCollection(const TEString &nameOrPath);

    // Dynamic Instance Factory
    static TERef<MaterialInstance> CreateDynamicInstance(const TERef<Material> &baseMaterial);

    // Scalability & Potato-PC Quality Control
    static void SetQualityLevel(EMaterialQualityLevel level);
    static EMaterialQualityLevel GetQualityLevel();
    static EMaterialQualityLevel GetEffectiveQualityLevel();
    static const MaterialScalabilityProfile &GetScalabilityProfile();
    static MaterialMemoryStats GetMemoryStats();

private:
    static TEMap<TEString, TERef<Material>> s_Materials;
    static TEMap<TEString, TERef<MaterialParamCollection>> s_Collections;
    static MaterialScalabilityProfile s_Scalability;
    static uint32 s_ActiveDynamicInstances;
};
