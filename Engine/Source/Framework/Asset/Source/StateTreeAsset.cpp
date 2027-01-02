#include "PreRequisites.h"
#include "StateTreeAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

StateTreeAsset::StateTreeAsset() { Graph = CreateRef<StateTreeGraph>(Name); }

StateTreeAsset::StateTreeAsset(const TEString &name) : Name(name) { Graph = CreateRef<StateTreeGraph>(Name); }

bool StateTreeAsset::LoadFromFile(StateTreeAsset &outAsset, const TEString &path)
{
    if (!outAsset.Graph)
        outAsset.Graph = CreateRef<StateTreeGraph>(outAsset.Name);

    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_WARN("[StateTreeAsset] File not found: '{0}'", path.c_str());
        return false;
    }

    outAsset.Graph->Clear();
    bool ok = TEFileSystem::ForEachLine(path,
                                        [&outAsset](const TEString &rawLine)
                                        {
                                            TEString line = rawLine.Trim();
                                            if (line.StartsWith("StateTreeAsset:") || line.StartsWith("StateTree:"))
                                            {
                                                int32 colon = line.Find(":");
                                                if (colon >= 0)
                                                {
                                                    TEString parsed = line.Mid(colon + 1).Trim();
                                                    if (!parsed.IsEmpty())
                                                    {
                                                        outAsset.Name = parsed;
                                                        outAsset.Graph->Name = parsed;
                                                    }
                                                }
                                            }
                                            else if (line.StartsWith("Name:"))
                                            {
                                                TEString parsed = line.Mid(5).Trim();
                                                outAsset.Name = parsed;
                                                outAsset.Graph->Name = parsed;
                                            }
                                            else if (line.StartsWith("Initial:"))
                                            {
                                                outAsset.Graph->InitialStateNodeID =
                                                    TECast<uint64>(line.Mid(8).Trim().ToInt64());
                                            }
                                            else if (line.StartsWith("State:"))
                                            {
                                                auto parts = line.Mid(6).Trim().Split('|');
                                                if (parts.Size() >= 2)
                                                {
                                                    auto state = outAsset.Graph->CreateState(parts[1], {0.0f, 0.0f});
                                                    state->ID = TECast<uint64>(parts[0].ToInt64());
                                                    if (parts.Size() >= 3)
                                                        state->ParentStateID = TECast<uint64>(parts[2].ToInt64());
                                                }
                                            }
                                            else if (line.StartsWith("Transition:"))
                                            {
                                                auto parts = line.Mid(11).Trim().Split('|');
                                                if (parts.Size() >= 2)
                                                {
                                                    outAsset.Graph->ConnectStates(TECast<uint64>(parts[0].ToInt64()),
                                                                                  TECast<uint64>(parts[1].ToInt64()));
                                                }
                                            }
                                            return true;
                                        });

    if (ok)
        TE_CORE_INFO("[StateTreeAsset] Loaded StateTree from '{0}'", path.c_str());
    return ok;
}

bool StateTreeAsset::SaveToFile(const StateTreeAsset &asset, const TEString &path)
{
    if (!asset.Graph)
        return false;

    TEString headerName = asset.Graph->Name.IsEmpty() ? asset.Name : asset.Graph->Name;
    TEString out;
    out += "StateTreeAsset: " + headerName + "\n";
    out += "Name: " + headerName + "\n";
    out += "Initial: " + TEString::FromInt64(TECast<int64>(asset.Graph->InitialStateNodeID)) + "\n";
    for (const auto &state : asset.Graph->States)
    {
        if (!state)
            continue;
        out += "State: " + TEString::FromInt64(TECast<int64>(state->ID)) + "|" + state->StateName + "|" +
               TEString::FromInt64(TECast<int64>(state->ParentStateID)) + "\n";
    }
    for (const auto &tr : asset.Graph->Transitions)
    {
        out += "Transition: " + TEString::FromInt64(TECast<int64>(tr.FromStateID)) + "|" +
               TEString::FromInt64(TECast<int64>(tr.ToStateID)) + "\n";
    }

    bool ok = TEFileSystem::WriteAllText(path, out);
    if (ok)
        TE_CORE_INFO("[StateTreeAsset] Saved StateTree to '{0}'", path.c_str());
    else
        TE_CORE_WARN("[StateTreeAsset] Failed to save StateTree to '{0}'", path.c_str());
    return ok;
}

static AssetTypeDescriptor MakeStateTreeAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "StateTreeAsset";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<StateTreeAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/StateTreeIcon.png";
    desc.DefaultHoverDescription = "TimeEngine Hierarchical State Tree AI Asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<StateTreeAsset>(h);
        if (!data)
            data = w.AddData<StateTreeAsset>(h);
        return data && StateTreeAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<StateTreeAsset>(h);
        return data && StateTreeAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<StateTreeAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<StateTreeAsset>(dst);
        if (!dstData)
            dstData = w.AddData<StateTreeAsset>(dst);
        if (!dstData)
            return false;
        dstData->Name = srcData->Name;
        if (srcData->Graph)
            dstData->Graph = srcData->Graph->Clone();
        else
            dstData->Graph = nullptr;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<StateTreeAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewStateTree" : name;
        data->Graph = CreateRef<StateTreeGraph>(data->Name);
        auto root = data->Graph->CreateRootNode({50.0f, 100.0f});
        auto patrol = data->Graph->CreateState("Patrol", {300.0f, 100.0f});
        patrol->AddTickTask(StateTreeNodeRegistry::CreateTaskInstance("STPlayAnimationTask"));
        data->Graph->ConnectStates(root->ID, patrol->ID);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        StateTreeAsset asset(path.GetStem());
        auto root = asset.Graph->CreateRootNode({50.0f, 100.0f});
        auto patrol = asset.Graph->CreateState("Patrol", {300.0f, 100.0f});
        patrol->AddTickTask(StateTreeNodeRegistry::CreateTaskInstance("STPlayAnimationTask"));
        asset.Graph->ConnectStates(root->ID, patrol->ID);
        StateTreeAsset::SaveToFile(asset, path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(StateTreeAsset, MakeStateTreeAssetDescriptor())
