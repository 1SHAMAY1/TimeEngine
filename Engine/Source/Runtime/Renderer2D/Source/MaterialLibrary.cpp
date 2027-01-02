#include "PreRequisites.h"
#include "MaterialLibrary.hpp"
#include "MaterialModule.hpp"
#include "Utils/TEFileSystem.hpp"

TEMap<TEString, TERef<Material>> MaterialLibrary::s_Materials;
TEMap<TEString, TERef<MaterialParamCollection>> MaterialLibrary::s_Collections;
MaterialScalabilityProfile MaterialLibrary::s_Scalability =
    MaterialScalabilityProfile::ForQuality(EMaterialQualityLevel::High);
uint32 MaterialLibrary::s_ActiveDynamicInstances = 0;

void MaterialLibrary::Register(const TEString &name, const TERef<Material> &material)
{
    if (!name.IsEmpty() && material)
        s_Materials[name] = material;
}

TERef<Material> MaterialLibrary::Get(const TEString &name)
{
    if (s_Materials.Contains(name))
        return s_Materials[name];

    if (TEFileSystem::Exists(name))
    {
        auto mat = CreateRef<Material>(nullptr);
        if (mat->LoadFromFile(name))
        {
            s_Materials[name] = mat;
            return mat;
        }
    }
    return nullptr;
}

bool MaterialLibrary::Exists(const TEString &name) { return s_Materials.Contains(name); }

void MaterialLibrary::Clear()
{
    s_Materials.Clear();
    s_Collections.Clear();
    s_ActiveDynamicInstances = 0;
    Material::ClearDefault();
}

void MaterialLibrary::RegisterCollection(const TEString &nameOrPath, const TERef<MaterialParamCollection> &collection)
{
    if (!nameOrPath.IsEmpty() && collection)
        s_Collections[nameOrPath] = collection;
}

TERef<MaterialParamCollection> MaterialLibrary::GetCollection(const TEString &nameOrPath)
{
    if (s_Collections.Contains(nameOrPath))
        return s_Collections[nameOrPath];

    if (TEFileSystem::Exists(nameOrPath))
    {
        auto col = CreateRef<MaterialParamCollection>();
        if (col->LoadFromFile(nameOrPath))
        {
            s_Collections[nameOrPath] = col;
            return col;
        }
    }
    return nullptr;
}

TERef<MaterialInstance> MaterialLibrary::CreateDynamicInstance(const TERef<Material> &baseMaterial)
{
    s_ActiveDynamicInstances++;
    return CreateRef<MaterialInstance>(baseMaterial);
}

void MaterialLibrary::SetQualityLevel(EMaterialQualityLevel level)
{
    s_Scalability = MaterialScalabilityProfile::ForQuality(level);
}

EMaterialQualityLevel MaterialLibrary::GetQualityLevel() { return s_Scalability.QualityLevel; }

EMaterialQualityLevel MaterialLibrary::GetEffectiveQualityLevel()
{
    if (s_Scalability.QualityLevel == EMaterialQualityLevel::Auto)
        return EMaterialQualityLevel::High;
    return s_Scalability.QualityLevel;
}

const MaterialScalabilityProfile &MaterialLibrary::GetScalabilityProfile() { return s_Scalability; }

MaterialMemoryStats MaterialLibrary::GetMemoryStats()
{
    MaterialMemoryStats stats;
    stats.LoadedMaterials = static_cast<uint32>(s_Materials.Size());
    stats.ActiveInstances = s_ActiveDynamicInstances;
    stats.LoadedCollections = static_cast<uint32>(s_Collections.Size());
    stats.RegisteredModules = MaterialModuleRegistry::GetModuleCount();
    uint64 bytes = 0;
    for (const auto &[k, mat] : s_Materials)
    {
        if (mat)
            bytes += static_cast<uint64>(mat->GetParams().Num()) * sizeof(MaterialParamEntry);
    }
    stats.EstimatedParamBytes = bytes;
    return stats;
}
