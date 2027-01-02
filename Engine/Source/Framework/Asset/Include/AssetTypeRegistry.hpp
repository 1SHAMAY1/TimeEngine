#pragma once

#include "PreRequisites.h"
#include "AssetWorld.hpp"

struct AssetImportConfig;

using AssetLoadFn = TEFunction<bool(AssetWorld &, AssetHandle, const TEString &)>;
using AssetSaveFn = TEFunction<bool(const AssetWorld &, AssetHandle, const TEString &)>;
using AssetImportFn = TEFunction<bool(AssetWorld &, const TEString &, const AssetImportConfig &, const TEString &)>;
using AssetReimportFn = TEFunction<bool(AssetWorld &, AssetHandle, const TEString &)>;
using AssetCloneFn = TEFunction<bool(AssetWorld &, AssetHandle, AssetHandle)>;
using AssetCreateDefaultFn = TEFunction<bool(AssetWorld &, AssetHandle, const TEString &)>;
using AssetOnCreateFn = TEFunction<void(AssetWorld &, AssetHandle, const TEString &)>;

struct TE_API AssetTypeDescriptor
{
    AssetTypeID TypeID = NullAssetTypeID;
    TEString TypeName;
    TEString OwnerModule = "Engine";
    ComponentID DataComponentID = NullComponentID;

    AssetLoadFn LoadFn;
    AssetSaveFn SaveFn;
    AssetImportFn ImportFn;
    AssetReimportFn ReimportFn;
    AssetCloneFn CloneFn;
    AssetCreateDefaultFn CreateDefaultFn;
    AssetOnCreateFn OnContentBrowserCreateFn;

    TEArray<TEString> SupportedImportExts;

#if !defined(TE_DIST)
    TEString DefaultIconPath = "Resources/Editor/Icons/Assets/Core/FileIcon.png";
    TEVector2 DefaultIconSize = {64.0f, 64.0f};
    TEString DefaultHoverDescription;
#endif
};

class TE_API AssetTypeRegistry
{
public:
    static AssetTypeRegistry &Get();

    static AssetTypeID ComputeTypeID(const TEString &typeName);

    AssetTypeID RegisterType(const AssetTypeDescriptor &desc);
    void UnregisterType(const TEString &typeName);
    void UnregisterByOwner(const TEString &ownerModule);
    void Clear();

    const AssetTypeDescriptor *FindByName(const TEString &typeName) const;
    const AssetTypeDescriptor *FindByID(AssetTypeID typeID) const;
    const AssetTypeDescriptor *FindByImportExtension(const TEString &sourceExt) const;

    const TEMap<TEString, AssetTypeDescriptor> &GetAllTypes() const { return m_ByName; }
    uint32_t GetDuplicateRegistrationCount() const { return m_DuplicateRegistrationCount; }

private:
    AssetTypeRegistry() = default;

    TEMap<TEString, AssetTypeDescriptor> m_ByName;
    TEMap<AssetTypeID, TEString> m_IDToName;
    uint32_t m_DuplicateRegistrationCount = 0u;
};

#define TE_REGISTER_ASSET_TYPE(UniqueName, DescriptorExpr)                                                             \
    static struct TEAssetTypeRegistrar_##UniqueName                                                                    \
    {                                                                                                                  \
        TEAssetTypeRegistrar_##UniqueName() { AssetTypeRegistry::Get().RegisterType(DescriptorExpr); }                 \
    } g_TEAssetTypeRegistrar_##UniqueName;
