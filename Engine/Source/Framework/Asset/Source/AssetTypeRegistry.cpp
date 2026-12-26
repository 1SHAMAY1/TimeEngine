#include "PreRequisites.h"
#include "AssetTypeRegistry.hpp"
#include "ECS/ComponentTypeID.hpp"
#include "Reflection/TEReflection.hpp"

AssetTypeRegistry &AssetTypeRegistry::Get()
{
    static AssetTypeRegistry s_Instance;
    return s_Instance;
}

AssetTypeID AssetTypeRegistry::ComputeTypeID(const TEString &typeName)
{
    if (typeName.IsEmpty())
        return NullAssetTypeID;
    return TEHashComponentTypeNameView(TEStringView(typeName.c_str(), typeName.Length()));
}

AssetTypeID AssetTypeRegistry::RegisterType(const AssetTypeDescriptor &desc)
{
    if (desc.TypeName.IsEmpty())
        return NullAssetTypeID;

    AssetTypeDescriptor copy = desc;
    if (copy.TypeID == NullAssetTypeID)
        copy.TypeID = ComputeTypeID(copy.TypeName);

    m_ByName[copy.TypeName] = copy;
    m_IDToName[copy.TypeID] = copy.TypeName;

    TEArray<TEString> exts;
    exts.Add(".teasset");
    for (size_t i = 0; i < copy.SupportedImportExts.Num(); ++i)
    {
        exts.Add(copy.SupportedImportExts[i]);
    }
#if !defined(TE_DIST)
    TEReflectionRegistry::Get().RegisterAssetType(copy.TypeName, exts, copy.DefaultIconPath, copy.OwnerModule);
#else
    TEReflectionRegistry::Get().RegisterAssetType(copy.TypeName, exts, "", copy.OwnerModule);
#endif
    return copy.TypeID;
}

void AssetTypeRegistry::UnregisterType(const TEString &typeName)
{
    auto it = m_ByName.find(typeName);
    if (it == m_ByName.end())
        return;

    m_IDToName.erase(it->second.TypeID);
    m_ByName.erase(it);
}

void AssetTypeRegistry::UnregisterByOwner(const TEString &ownerModule)
{
    TEArray<TEString> toRemove;
    for (const auto &kv : m_ByName)
    {
        if (kv.second.OwnerModule == ownerModule)
            toRemove.Add(kv.first);
    }

    for (size_t i = 0; i < toRemove.Num(); ++i)
    {
        UnregisterType(toRemove[i]);
    }
}

void AssetTypeRegistry::Clear()
{
    m_ByName.clear();
    m_IDToName.clear();
}

const AssetTypeDescriptor *AssetTypeRegistry::FindByName(const TEString &typeName) const
{
    auto it = m_ByName.find(typeName);
    return (it != m_ByName.end()) ? &it->second : nullptr;
}

const AssetTypeDescriptor *AssetTypeRegistry::FindByID(AssetTypeID typeID) const
{
    auto idIt = m_IDToName.find(typeID);
    if (idIt == m_IDToName.end())
        return nullptr;
    return FindByName(idIt->second);
}

const AssetTypeDescriptor *AssetTypeRegistry::FindByImportExtension(const TEString &sourceExt) const
{
    if (sourceExt.IsEmpty())
        return nullptr;

    for (const auto &kv : m_ByName)
    {
        const auto &exts = kv.second.SupportedImportExts;
        for (size_t i = 0; i < exts.Num(); ++i)
        {
            if (exts[i].Equals(sourceExt, ESearchCase::IgnoreCase))
                return &kv.second;
        }
    }
    return nullptr;
}
