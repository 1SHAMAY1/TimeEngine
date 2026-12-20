#include "PreRequisites.h"
#include "AttributeSetComponent.hpp"
#include "DayNightCycleComponent.hpp"
#include "InventoryComponent.hpp"
#include "RoomTransitionPortalComponent.hpp"
#include "RoomVolumeComponent.hpp"
#include "Scene.hpp"
#include "SceneManager.hpp"
#include "SceneSerializer.hpp"
#include "SubSceneComponent.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "WorldPartitionSubsystem.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(SubSceneSystem, SubScene_InstantiateRemapClearAndSaveSkip)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_SubScene";
    TEFileSystem::CreateDirectories(tempDir);
    const TEString subScenePath = tempDir + "/EnemyTemplate.tescene";

    // Create a minimal sub-scene with a root and child
    {
        auto templateScene = CreateRef<Scene>("EnemyTemplate");
        Entity root = templateScene->CreateEntity("EnemyRoot");
        Entity child = templateScene->CreateEntity("EnemyWeapon");
        templateScene->SetParent(child, root);

        SceneSerializer ser(templateScene);
        TE_CHECK(ser.Serialize(subScenePath));
    }

    auto &sm = SceneManager::Get();
    sm.UnloadAllScenes();
    auto mainRes = sm.CreateNewScene("MainWorld", SceneLoadMode::Single);
    TE_CHECK(mainRes.HasValue());
    auto mainScene = sm.GetActiveScene();
    auto &em = mainScene->GetEntityManager();

    // Instantiate two separate SubSceneComponents pointing to the same template sub-scene
    Entity spawnerA = mainScene->CreateEntity("SpawnerA");
    auto *subA = em.AddComponent<SubSceneComponent>(spawnerA.GetID());
    subA->ScenePath = subScenePath;
    subA->bAutoLoad = false;
    TE_CHECK(subA->Instantiate());
    TE_CHECK_EQ(subA->GetSpawnedRoots().Num(), 1u);
    TE_CHECK_EQ(subA->GetAllSpawnedEntities().Num(), 2u);

    Entity spawnerB = mainScene->CreateEntity("SpawnerB");
    auto *subB = em.AddComponent<SubSceneComponent>(spawnerB.GetID());
    subB->ScenePath = subScenePath;
    subB->bAutoLoad = false;
    TE_CHECK(subB->Instantiate());
    TE_CHECK_EQ(subB->GetSpawnedRoots().Num(), 1u);
    TE_CHECK_EQ(subB->GetAllSpawnedEntities().Num(), 2u);

    // Distinct remapped IDs
    TE_CHECK(subA->GetSpawnedRoots()[0] != subB->GetSpawnedRoots()[0]);

    // Save parent scene -> transient sub-scene entities must be omitted
    TEString savedParent;
    SceneSerializer parentSer(mainScene);
    TE_CHECK(parentSer.SerializeToString(savedParent));
    TE_CHECK(savedParent.Find("SpawnerA") >= 0);
    TE_CHECK(savedParent.Find("SpawnerB") >= 0);
    TE_CHECK(savedParent.Find("EnemyRoot") < 0);
    TE_CHECK(savedParent.Find("EnemyWeapon") < 0);

    // ClearInstance removes only spawned entities
    subA->ClearInstance();
    TE_CHECK(!subA->IsInstantiated());
    TE_CHECK(em.IsValid(spawnerA.GetID()));
    TE_CHECK(subB->IsInstantiated());

    sm.UnloadAllScenes();
}

TE_TEST_CASE(WorldSystems, DayNightCycle_DeterminismAndGradients)
{
    DayNightCycleComponent dn;
    dn.DayLengthSeconds = 240.0f;
    dn.SetTimeOfDay(12.0f);
    TE_CHECK(!dn.IsNight());
    TE_CHECK(dn.GetAmbientIntensity() > 0.9f);

    dn.SetTimeOfDay(0.0f);
    TE_CHECK(dn.IsNight());
    TE_CHECK(dn.GetAmbientIntensity() < 0.25f);

    dn.Tick(60.0f); // +6 hours -> 06:00
    TE_CHECK(dn.TimeOfDayHours > 5.9f && dn.TimeOfDayHours < 6.1f);
}

TE_TEST_CASE(WorldSystems, RoomVolume_Portal_WorldMap_And_Partition)
{
    RoomVolumeComponent room;
    room.RoomID = "cavern_01";
    room.MinBounds = TEVector2(-10.0f, -10.0f);
    room.MaxBounds = TEVector2(10.0f, 10.0f);
    room.AddAdjacentRoom("cavern_02");
    TE_CHECK(room.ContainsPoint(TEVector2(0.0f, 0.0f)));
    TE_CHECK(!room.ContainsPoint(TEVector2(20.0f, 0.0f)));
    TE_CHECK_EQ(room.AdjacentRoomIDs.Num(), 1u);

    RoomTransitionPortalComponent portal;
    portal.TargetRoomID = "cavern_02";
    TE_CHECK(portal.IsConfigured());

    WorldMapSubsystem map;
    map.MarkRoomDiscovered("cavern_01");
    map.MarkRoomDiscovered("cavern_01");
    TE_CHECK(map.IsRoomDiscovered("cavern_01"));
    TE_CHECK_EQ(map.GetDiscoveredRoomCount(), 1u);

    WorldPartitionSubsystem part;
    part.ChunkSize = 64.0f;
    part.LoadRadiusChunks = 1;
    part.UnloadRadiusChunks = 2;
    part.OriginRebaseThreshold = 500.0f;

    TEArray<WorldChunkCoord2D> toLoad;
    TEArray<WorldChunkCoord2D> toUnload;
    part.UpdateStreaming(TEVector2(0.0f, 0.0f), toLoad, toUnload);
    TE_CHECK_EQ(toLoad.Num(), 9u); // 3x3 chunk grid
    TE_CHECK_EQ(toUnload.Num(), 0u);

    TEVector2 farPos(600.0f, 0.0f);
    TEVector2 shift;
    TE_CHECK(part.TryRebaseOrigin(farPos, shift));
    TE_CHECK_EQ(farPos.x, 0.0f);
    TE_CHECK_EQ(part.GetAccumulatedOriginOffset().x, 600.0f);
}

TE_TEST_CASE(RPGSystems, AttributeSet_And_Inventory)
{
    AttributeSetComponent stats;
    stats.MaxHealth = 100.0f;
    stats.Health = 100.0f;
    stats.Defense = 5.0f;
    float dmg = stats.ApplyDamage(25.0f);
    TE_CHECK_EQ(dmg, 20.0f);
    TE_CHECK_EQ(stats.Health, 80.0f);
    TE_CHECK(stats.IsAlive());
    stats.Heal(15.0f);
    TE_CHECK_EQ(stats.Health, 95.0f);
    TE_CHECK(stats.SpendMana(20.0f));
    TE_CHECK(!stats.SpendMana(999.0f));

    InventoryComponent inv;
    inv.MaxSlots = 2;
    TE_CHECK(inv.AddItem("potion", 5, 10));
    TE_CHECK_EQ(inv.GetItemCount("potion"), 5);
    TE_CHECK(inv.AddItem("potion", 8, 10));
    TE_CHECK_EQ(inv.Slots.Num(), 2u);
    TE_CHECK_EQ(inv.GetItemCount("potion"), 13);
    TE_CHECK(inv.RemoveItem("potion", 10));
    TE_CHECK_EQ(inv.GetItemCount("potion"), 3);
    TE_CHECK(inv.HasItem("potion", 3));
}
