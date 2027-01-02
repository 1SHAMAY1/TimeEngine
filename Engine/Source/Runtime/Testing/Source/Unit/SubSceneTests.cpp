#include "PreRequisites.h"
#include "AmbientLightComponent.hpp"
#include "ComponentRegistry.hpp"
#include "DynamicSchemaComponent.hpp"
#include "Plugin/GameplayMessageBus.hpp"
#include "Plugin/PluginManager.hpp"
#include "Scene.hpp"
#include "SceneManager.hpp"
#include "SceneSerializer.hpp"
#include "SpriteComponent.hpp"
#include "SubSceneComponent.hpp"
#include "TagComponent.hpp"
#include "TilemapComponent.hpp"
#include "TransformComponent.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptParser.hpp"
#include "WorldPartitionSubsystem.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(SubSceneSystem, SubScene_InstantiateRemapClearAndSaveSkip)
{
    const TEString tempDir = "Artifacts/Intermediate/TempTest_SubScene";
    TEFileSystem::CreateDirectories(tempDir);
    const TEString subScenePath = tempDir + "/EnemyTemplate.teasset";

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
    TE_CHECK(subA->Instantiate(&em, spawnerA.GetID()));
    TE_CHECK_EQ(subA->GetSpawnedRoots().Num(), 1u);
    TE_CHECK_EQ(subA->GetAllSpawnedEntities().Num(), 2u);

    Entity spawnerB = mainScene->CreateEntity("SpawnerB");
    auto *subB = em.AddComponent<SubSceneComponent>(spawnerB.GetID());
    subB->ScenePath = subScenePath;
    subB->bAutoLoad = false;
    TE_CHECK(subB->Instantiate(&em, spawnerB.GetID()));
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
    subA->ClearInstance(&em);
    TE_CHECK(!subA->IsInstantiated());
    TE_CHECK(em.IsValid(spawnerA.GetID()));
    TE_CHECK(subB->IsInstantiated());

    sm.UnloadAllScenes();
}

TE_TEST_CASE(WorldSystems, WorldPartition_ChunkStreamingCallbacksAndOriginRebase)
{
    WorldPartitionSubsystem part;
    part.ChunkSize = 64.0f;
    part.LoadRadiusChunks = 1;
    part.UnloadRadiusChunks = 2;
    part.OriginRebaseThreshold = 500.0f;

    uint32 activatedCount = 0;
    uint32 deactivatedCount = 0;
    part.OnChunkActivated = [&activatedCount](const WorldChunkCoord2D &) { activatedCount++; };
    part.OnChunkDeactivated = [&deactivatedCount](const WorldChunkCoord2D &) { deactivatedCount++; };

    TEArray<WorldChunkCoord2D> toLoad;
    TEArray<WorldChunkCoord2D> toUnload;
    part.UpdateStreaming(TEVector2(0.0f, 0.0f), toLoad, toUnload);
    TE_CHECK_EQ(toLoad.Num(), 9u); // 3x3 chunk grid
    TE_CHECK_EQ(activatedCount, 9u);
    TE_CHECK_EQ(toUnload.Num(), 0u);

    // Move within hysteresis band (1 chunk east) -> loads 3 new chunks, unloads 0
    part.UpdateStreaming(TEVector2(65.0f, 0.0f), toLoad, toUnload);
    TE_CHECK_EQ(toLoad.Num(), 3u);
    TE_CHECK_EQ(toUnload.Num(), 0u);

    // Move far east -> unloads out-of-range chunks and fires OnChunkDeactivated
    part.UpdateStreaming(TEVector2(320.0f, 0.0f), toLoad, toUnload);
    TE_CHECK(deactivatedCount > 0u);

    TEVector2 farPos(600.0f, 0.0f);
    TEVector2 shift;
    TE_CHECK(part.TryRebaseOrigin(farPos, shift));
    TE_CHECK_EQ(farPos.x, 0.0f);
    TE_CHECK_EQ(part.GetAccumulatedOriginOffset().x, 600.0f);
}

TE_TEST_CASE(MaterialBinding, SpriteAndTilemap_MaterialHandlePersistence)
{
    auto scene = CreateRef<Scene>("MaterialHandleTest");
    Entity e = scene->CreateEntity("LitSpriteAndMap");
    scene->GetEntityManager().AddComponent<SpriteComponent>(e.GetID());
    scene->GetEntityManager().AddComponent<TilemapComponent>(e.GetID());
    auto *sp = scene->GetEntityManager().GetComponent<SpriteComponent>(e.GetID());
    auto *tm = scene->GetEntityManager().GetComponent<TilemapComponent>(e.GetID());
    TE_CHECK(sp != nullptr && tm != nullptr);
    if (!sp || !tm)
        return;

    sp->MaterialHandle = static_cast<AssetHandle>(9001);
    tm->MaterialHandle = static_cast<AssetHandle>(9002);

    TEString serialized;
    SceneSerializer writer(scene);
    TE_CHECK(writer.SerializeToString(serialized));
    TE_CHECK(serialized.Find("MaterialHandle: 9001") >= 0);
    TE_CHECK(serialized.Find("MaterialHandle: 9002") >= 0);
}

TE_TEST_CASE(UserPluginSDK, DesignerCreated_AbilityAndInventoryPlugins_EndToEnd)
{
    const TEString userPluginsRoot = "Artifacts/Intermediate/TempTest_UserPlugins/Plugins";
    TEFileSystem::CreateDirectories(userPluginsRoot);
    GameplayMessageBus::Get().Clear();

    // 1. User creates two completely separate zero-C++ plugins using the Plugin Wizard backend
    TEString abilityDescPath;
    TEString inventoryDescPath;
    TE_CHECK(PluginManager::CreateUserPlugin(userPluginsRoot, "UserAbilityPlugin", "IndieDesigner",
                                             "User-authored ability system plugin", "Script", false, abilityDescPath));
    TE_CHECK(PluginManager::CreateUserPlugin(userPluginsRoot, "UserInventoryPlugin", "IndieDesigner",
                                             "User-authored inventory container plugin", "Script", false,
                                             inventoryDescPath));

    // Author custom designer ComponentSchema (.teasset) files inside each user plugin
    const TEString abilityCompSchema = "Component: UserAbilityCaster\n"
                                       "DisplayName: Ability Caster\n"
                                       "Category: User Gameplay\n"
                                       "Prop: Mana|float|Current Mana|100.0\n"
                                       "Prop: ActiveSkill|string|Active Skill|Fireball\n";
    TE_CHECK(TEFileSystem::WriteAllText(userPluginsRoot + "/UserAbilityPlugin/Components/UserAbilityCaster.teasset",
                                        abilityCompSchema));

    const TEString inventoryCompSchema = "Component: UserItemBag\n"
                                         "DisplayName: Item Bag\n"
                                         "Category: User Gameplay\n"
                                         "Prop: Gold|int|Gold Coins|250\n"
                                         "Prop: ManaPotions|int|Mana Potions|3\n";
    TE_CHECK(TEFileSystem::WriteAllText(userPluginsRoot + "/UserInventoryPlugin/Components/UserItemBag.teasset",
                                        inventoryCompSchema));

    // 2. Hot-load both zero-C++ user plugins
    PluginManager::LoadPlugin(abilityDescPath);
    PluginManager::LoadPlugin(inventoryDescPath);
    TE_CHECK(PluginManager::IsPluginLoaded("UserAbilityPlugin"));
    TE_CHECK(PluginManager::IsPluginLoaded("UserInventoryPlugin"));
    TE_CHECK(ComponentRegistry::Get().GetMetadata("UserAbilityCaster") != nullptr);
    TE_CHECK(ComponentRegistry::Get().GetMetadata("UserItemBag") != nullptr);

    // 3. Build a scene where an entity uses BOTH user-plugin components + drives custom Day/Night via TScript
    auto srcScene = CreateRef<Scene>("DesignerPluginProof");
    Entity hero = srcScene->CreateEntity("Hero");
    srcScene->GetEntityManager().AddComponent<AmbientLightComponent>(hero.GetID());

    const TEString gameplayScript =
        "class HeroAbilityProof\n"
        "    on_ready() {\n"
        "        GameplayUtils.AddComponentByName(scene, self_entity, \"UserAbilityCaster\")\n"
        "        GameplayUtils.AddComponentByName(scene, self_entity, \"UserItemBag\")\n"
        "        var mana = GameplayUtils.GetComponentProperty(scene, self_entity, \"UserAbilityCaster\", \"Mana\")\n"
        "        var pots = GameplayUtils.GetComponentProperty(scene, self_entity, \"UserItemBag\", \"ManaPotions\")\n"
        "        if (mana >= 30 && pots > 0) {\n"
        "            GameplayUtils.SetComponentProperty(scene, self_entity, \"UserAbilityCaster\", \"Mana\", mana - 30 "
        "+ 50)\n"
        "            GameplayUtils.SetComponentProperty(scene, self_entity, \"UserItemBag\", \"ManaPotions\", pots - "
        "1)\n"
        "        }\n"
        "        var duskIntensity = 0.15 + (1.0 - 0.15) * 0.5\n"
        "        GameplayUtils.SetComponentProperty(scene, self_entity, \"AmbientLightComponent\", \"Intensity\", "
        "duskIntensity)\n"
        "    }\n";

    auto prog = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(gameplayScript, nullptr, prog.get()));
    TScriptInterpreter interp;
    interp.LoadProgram(prog);
    interp.BindEntity(hero.GetID(), srcScene);
    interp.DispatchReady();
    TE_CHECK(!interp.HasError());

    // Verify cross-plugin GameplayMessageBus communication
    GameplayMessagePayload sentPayload;
    sentPayload.SetString("skill", "Fireball");
    sentPayload.SetInt("potions_left", 2);
    GameplayMessageBus::Get().Broadcast("Ability.Cast", sentPayload);
    GameplayMessagePayload msg;
    TE_CHECK(GameplayMessageBus::Get().TryGetLastPayload("Ability.Cast", msg));
    TE_CHECK_EQ(msg.GetString("skill"), TEString("Fireball"));
    TE_CHECK_EQ(msg.GetInt("potions_left"), 2);

    // 4. Serialize & reload scene -> verify user-created ComponentSchema (.teasset) components persist identically in
    // Scene .teasset!
    TEString savedScene;
    SceneSerializer writer(srcScene);
    TE_CHECK(writer.SerializeToString(savedScene));
    TE_CHECK(savedScene.Find("UserAbilityCaster:") >= 0);
    TE_CHECK(savedScene.Find("UserItemBag:") >= 0);

    auto loadedScene = CreateRef<Scene>("LoadedDesignerProof");
    SceneSerializer reader(loadedScene);
    TE_CHECK(reader.DeserializeFromString(savedScene));

    EntityID loadedHeroID = 0;
    loadedScene->GetEntityManager().ForEachAliveEntity(
        [&](EntityID id)
        {
            if (loadedHeroID != 0)
                return;
            auto *tag = loadedScene->GetEntityManager().GetComponent<TagComponent>(id);
            if (tag && tag->Tag == "Hero")
            {
                loadedHeroID = id;
            }
        });
    TE_CHECK(loadedHeroID != 0);

    // Read persisted properties back via TScript on the reloaded entity
    const TEString verifyScript =
        "class VerifyProof\n"
        "    float outMana = 0\n"
        "    float outPots = 0\n"
        "    float outAmb = 0\n"
        "    on_ready() {\n"
        "        outMana = GameplayUtils.GetComponentProperty(scene, self_entity, \"UserAbilityCaster\", \"Mana\")\n"
        "        outPots = GameplayUtils.GetComponentProperty(scene, self_entity, \"UserItemBag\", \"ManaPotions\")\n"
        "        outAmb  = GameplayUtils.GetComponentProperty(scene, self_entity, \"AmbientLightComponent\", "
        "\"Intensity\")\n"
        "    }\n";
    auto verifyProg = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(verifyScript, nullptr, verifyProg.get()));
    TScriptInterpreter verifyInterp;
    verifyInterp.LoadProgram(verifyProg);
    verifyInterp.BindEntity(loadedHeroID, loadedScene);
    verifyInterp.DispatchReady();
    TE_CHECK_EQ(static_cast<int>(verifyInterp.GetPropertyValue("outMana").AsNumber()), 120);
    TE_CHECK_EQ(static_cast<int>(verifyInterp.GetPropertyValue("outPots").AsNumber()), 2);
    TE_CHECK(verifyInterp.GetPropertyValue("outAmb").AsNumber() > 0.56 &&
             verifyInterp.GetPropertyValue("outAmb").AsNumber() < 0.59);

    // 5. Scoped hot-unload: unloading UserInventoryPlugin removes ONLY UserItemBag, leaving UserAbilityCaster intact!
    PluginManager::UnloadPlugin("UserInventoryPlugin");
    TE_CHECK(!PluginManager::IsPluginLoaded("UserInventoryPlugin"));
    TE_CHECK(ComponentRegistry::Get().GetMetadata("UserItemBag") == nullptr);
    TE_CHECK(ComponentRegistry::Get().GetMetadata("UserAbilityCaster") != nullptr);

    PluginManager::UnloadPlugin("UserAbilityPlugin");
    TE_CHECK(ComponentRegistry::Get().GetMetadata("UserAbilityCaster") == nullptr);
}
