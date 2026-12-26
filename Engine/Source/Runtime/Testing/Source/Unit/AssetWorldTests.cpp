#include "PreRequisites.h"
#include "TestRegistry.hpp"
#include "AssetWorld.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetSystems.hpp"
#include "EngineTypes/TEObjectPtr.hpp"

struct TestPureAssetData
{
    int32 Version = 1;
    TEString Payload;
};

TE_TEST_CASE(AssetWorldSuite, PureECSAssetLifecycleAndDependencies)
{
    AssetWorld world;
    auto &reg = AssetTypeRegistry::Get();

    AssetTypeDescriptor desc;
    desc.TypeName = "TestPureAsset";
    desc.OwnerModule = "TestPlugin";
    desc.DataComponentID = ComponentTypeID::Get<TestPureAssetData>();
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<TestPureAssetData>(h);
        if (!data)
            return false;
        data->Version = 2;
        data->Payload = name;
        return true;
    };
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<TestPureAssetData>(h);
        if (!data)
            data = w.AddData<TestPureAssetData>(h);
        if (!data)
            return false;
        data->Version = 3;
        data->Payload = path;
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<TestPureAssetData>(h);
        return data != nullptr && !path.IsEmpty();
    };

    AssetTypeID typeID = reg.RegisterType(desc);
    TE_CHECK(typeID != NullAssetTypeID);
    TE_CHECK(reg.FindByName("TestPureAsset") != nullptr);
    TE_CHECK(reg.FindByID(typeID) != nullptr);

    // Create default asset entity
    AssetHandle h1 = 1001;
    AssetHandle h2 = 1002;
    TE_CHECK_EQ(AssetLoadSystem::CreateDefault(world, h1, "TestPureAsset", "HeroData", "Assets/Hero.teasset"), h1);
    TE_CHECK_EQ(AssetLoadSystem::Load(world, h2, "Assets/Weapon.teasset", "TestPureAsset"), h2);

    auto *d1 = world.GetData<TestPureAssetData>(h1);
    auto *d2 = world.GetData<TestPureAssetData>(h2);
    TE_CHECK(d1 != nullptr);
    TE_CHECK(d2 != nullptr);
    if (d1)
    {
        TE_CHECK_EQ(d1->Version, 2);
        TE_CHECK_EQ(d1->Payload, TEString("HeroData"));
    }
    if (d2)
    {
        TE_CHECK_EQ(d2->Version, 3);
        TE_CHECK_EQ(d2->Payload, TEString("Assets/Weapon.teasset"));
    }

    // Dependency graph & GC protection
    world.AddDependency(h1, h2);
    if (auto *m1 = world.GetMeta(h1))
        m1->RefCount = 1;
    if (auto *m2 = world.GetMeta(h2))
        m2->RefCount = 0;

    // h2 has dependent h1, so GC must not collect h2
    TE_CHECK_EQ(AssetGCSystem::CollectUnused(world), 0u);
    TE_CHECK(world.HasAssetEntity(h2));

    // Save dirty
    if (auto *m1 = world.GetMeta(h1))
        m1->Dirty = true;
    TE_CHECK_EQ(AssetSaveSystem::SaveAllDirty(world), 1u);
    TE_CHECK(!world.GetMeta(h1)->Dirty);

    // Reload
    TE_CHECK(AssetReloadSystem::Reload(world, h1));
    TE_CHECK_EQ(world.GetData<TestPureAssetData>(h1)->Version, 3);

    // Drop ref + dependency -> GC collects both
    world.RemoveDependency(h1, h2);
    world.GetMeta(h1)->RefCount = 0;
    TE_CHECK_EQ(AssetGCSystem::CollectUnused(world), 2u);
    TE_CHECK_EQ(world.GetAssetCount(), 0u);

    // Clean plugin teardown
    reg.UnregisterByOwner("TestPlugin");
    TE_CHECK(reg.FindByName("TestPureAsset") == nullptr);
}

TE_TEST_CASE(AssetWorldSuite, CanonicalHandleTypesAndEditorMeta)
{
    static_assert(sizeof(TEObjectPtr<TestPureAssetData>) == sizeof(uint64));
    static_assert(sizeof(TEClassPtr<TestPureAssetData>) == sizeof(uint64));

    TEObjectPtr<TestPureAssetData> hardObj(42);
    TEClassPtr<TestPureAssetData> hardCls(99);
    TE_CHECK(hardObj.IsValid() && hardObj.Handle == 42u);
    TE_CHECK(hardCls.IsValid() && hardCls.Handle == 99u);

    TESoftObjectPtr<TestPureAssetData> softObj(0, "Resources/Assets/Test.teasset");
    TESoftClassPtr<TestPureAssetData> softCls(0, "Resources/Assets/TestClass.teasset");
    TE_CHECK(softObj.IsValid() && !softObj.IsLoaded());
    TE_CHECK(softCls.IsValid() && !softCls.IsLoaded());

    AssetWorld world;
    AssetTypeID id = AssetTypeRegistry::ComputeTypeID("EditorMetaTest");
    AssetHandle h = 777;
    world.CreateAssetEntity(h, id, "EditorMetaTest", "PreviewAsset", "Assets/Preview.teasset");
    TE_CHECK(world.HasAssetEntity(h));
#if !defined(TE_DIST)
    auto *edMeta = world.GetEditorMeta(h);
    TE_CHECK(edMeta != nullptr);
    if (edMeta)
    {
        edMeta->HoverDescription = "Pure-ECS asset";
        TE_CHECK_EQ(edMeta->HoverDescription, TEString("Pure-ECS asset"));
    }
#endif
    TE_CHECK(world.DestroyAssetEntity(h));
    TE_CHECK(!world.HasAssetEntity(h));
}
