#include "PreRequisites.h"
#include "AssetSystems.hpp"
#include "AssetRegistry.hpp"

AssetHandle AssetLoadSystem::Load(AssetWorld &world, AssetHandle handle, const TEString &path, const TEString &typeName)
{
    if (handle == NullAssetHandle || typeName.IsEmpty())
        return NullAssetHandle;

    const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByName(typeName);
    if (!desc)
        return NullAssetHandle;

    TEString name = path.GetFilename();
    world.CreateAssetEntity(handle, desc->TypeID, desc->TypeName, name, path);

    if (auto *meta = world.GetMeta(handle))
    {
        meta->LoadState = EAssetLoadState::Loading;
    }

#if !defined(TE_DIST)
    if (auto *ed = world.GetEditorMeta(handle))
    {
        ed->IconPath = desc->DefaultIconPath;
        ed->IconSize = desc->DefaultIconSize;
        ed->HoverDescription = desc->DefaultHoverDescription;
    }
#endif

    bool ok = true;
    if (desc->LoadFn)
    {
        ok = desc->LoadFn(world, handle, path);
    }

    if (auto *meta = world.GetMeta(handle))
    {
        meta->LoadState = ok ? EAssetLoadState::Loaded : EAssetLoadState::Failed;
        meta->Dirty = false;
    }

    return ok ? handle : NullAssetHandle;
}

AssetHandle AssetLoadSystem::CreateDefault(AssetWorld &world, AssetHandle handle, const TEString &typeName,
                                           const TEString &name, const TEString &path)
{
    if (handle == NullAssetHandle || typeName.IsEmpty())
        return NullAssetHandle;

    const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByName(typeName);
    if (!desc)
        return NullAssetHandle;

    world.CreateAssetEntity(handle, desc->TypeID, desc->TypeName, name, path);

#if !defined(TE_DIST)
    if (auto *ed = world.GetEditorMeta(handle))
    {
        ed->IconPath = desc->DefaultIconPath;
        ed->IconSize = desc->DefaultIconSize;
        ed->HoverDescription = desc->DefaultHoverDescription;
    }
#endif

    bool ok = true;
    if (desc->CreateDefaultFn)
    {
        ok = desc->CreateDefaultFn(world, handle, name);
    }

    if (auto *meta = world.GetMeta(handle))
    {
        meta->LoadState = ok ? EAssetLoadState::Loaded : EAssetLoadState::Failed;
    }

    return ok ? handle : NullAssetHandle;
}

bool AssetReloadSystem::Reload(AssetWorld &world, AssetHandle handle)
{
    auto *meta = world.GetMeta(handle);
    if (!meta || meta->Path.IsEmpty())
        return false;

    const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByID(meta->TypeID);
    if (!desc || !desc->LoadFn)
        return false;

    meta->LoadState = EAssetLoadState::Loading;
    bool ok = desc->LoadFn(world, handle, meta->Path);
    meta->LoadState = ok ? EAssetLoadState::Loaded : EAssetLoadState::Failed;
    if (ok)
        meta->Dirty = false;
    return ok;
}

bool AssetReloadSystem::Reimport(AssetWorld &world, AssetHandle handle, const TEString &path)
{
    auto *meta = world.GetMeta(handle);
    if (!meta)
        return false;

    const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByID(meta->TypeID);
    if (!desc)
        return false;

    if (desc->ReimportFn)
        return desc->ReimportFn(world, handle, path);

    return Reload(world, handle);
}

bool AssetSaveSystem::Save(AssetWorld &world, AssetHandle handle, const TEString &path)
{
    auto *meta = world.GetMeta(handle);
    if (!meta)
        return false;

    const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByID(meta->TypeID);
    if (!desc || !desc->SaveFn)
        return false;

    TEString targetPath = !path.IsEmpty() ? path : meta->Path;
    if (targetPath.IsEmpty())
        return false;

    bool ok = desc->SaveFn(world, handle, targetPath);
    if (ok)
    {
        meta->Path = targetPath;
        meta->Dirty = false;
    }
    return ok;
}

uint32 AssetSaveSystem::SaveAllDirty(AssetWorld &world)
{
    uint32 savedCount = 0;
    TEArray<AssetHandle> handles;
    world.GetAllHandles(handles);

    for (size_t i = 0; i < handles.Num(); ++i)
    {
        auto *meta = world.GetMeta(handles[i]);
        if (meta && meta->Dirty && !meta->Path.IsEmpty())
        {
            if (Save(world, handles[i], meta->Path))
                ++savedCount;
        }
    }
    return savedCount;
}

uint32 AssetStreamingSystem::LoadDependencies(AssetWorld &world, AssetHandle rootHandle)
{
    auto *deps = world.GetDependencies(rootHandle);
    if (!deps)
        return 0;

    uint32 loaded = 0;
    TEArray<AssetHandle> depList = deps->Dependencies;
    for (size_t i = 0; i < depList.Num(); ++i)
    {
        AssetHandle depHandle = depList[i];
        auto *depMeta = world.GetMeta(depHandle);
        if (depMeta && depMeta->LoadState == EAssetLoadState::Loaded)
            continue;

        TEString depPath = AssetRegistry::GetPath(depHandle);
        if (depPath.IsEmpty())
            continue;

        TEString depType = AssetRegistry::GetAssetType(depPath);
        if (depType.IsEmpty())
            continue;

        if (AssetLoadSystem::Load(world, depHandle, depPath, depType) != NullAssetHandle)
            ++loaded;
    }
    return loaded;
}

uint32 AssetGCSystem::CollectUnused(AssetWorld &world)
{
    TEArray<AssetHandle> handles;
    world.GetAllHandles(handles);

    TEArray<AssetHandle> toDestroy;
    for (size_t i = 0; i < handles.Num(); ++i)
    {
        auto *meta = world.GetMeta(handles[i]);
        auto *deps = world.GetDependencies(handles[i]);
        if (meta && meta->RefCount == 0 && !meta->Dirty && (!deps || deps->Dependents.IsEmpty()))
        {
            toDestroy.Add(handles[i]);
        }
    }

    for (size_t i = 0; i < toDestroy.Num(); ++i)
    {
        world.DestroyAssetEntity(toDestroy[i]);
    }
    return TECast<uint32>(toDestroy.Num());
}
