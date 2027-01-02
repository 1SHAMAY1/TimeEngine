#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "TagComponent.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInterpreter.hpp"

TE_TEST_CASE(TScriptGameplayIntegration, TransformDirectMutationViaScript)
{
    TERef<Scene> scene = CreateRef<Scene>("TestScene");
    Entity entity = scene->CreateEntity("Player");
    auto *tc = entity.GetComponent<TransformComponent>();
    TE_CHECK(tc != nullptr);
    tc->Transform.Position = TEVector(0.0f, 0.0f, 0.0f);

    TEString scriptCode = R"(
        class PlayerMovement
            on_update(float dt) {
                transform.position.x += 100.0 * dt
                transform.position.y += 50.0 * dt
            }
    )";

    TScriptAsset asset(scriptCode);
    TE_CHECK(asset.ASTValid);

    TScriptInterpreter interpreter;
    interpreter.LoadProgram(asset.GetSharedAST());
    interpreter.BindEntity(entity.GetID(), scene);

    interpreter.DispatchReady();
    interpreter.DispatchUpdate(0.1f);

    // After 0.1s update, X should be 10.0 and Y should be 5.0
    TE_CHECK_EQ(tc->Transform.Position.x, 10.0f);
    TE_CHECK_EQ(tc->Transform.Position.y, 5.0f);

    interpreter.DispatchUpdate(0.1f);
    TE_CHECK_EQ(tc->Transform.Position.x, 20.0f);
    TE_CHECK_EQ(tc->Transform.Position.y, 10.0f);
}

TE_TEST_CASE(TScriptGameplayIntegration, SpawningAndFindingEntitiesViaScript)
{
    TERef<Scene> scene = CreateRef<Scene>("TestScene");
    Entity player = scene->CreateEntity("TargetPlayer");
    auto *playerTag = player.AddComponent<TagComponent>("TargetPlayer");
    TE_CHECK(playerTag != nullptr);

    auto *playerTC = player.GetComponent<TransformComponent>();
    TE_CHECK(playerTC != nullptr);
    playerTC->Transform.Position = TEVector(150.0f, 75.0f, 0.0f);

    Entity spawner = scene->CreateEntity("Spawner");

    TEString scriptCode = R"(
        class SpawnerScript
            on_ready() {
                var found = GameplayUtils.FindEntity(scene, "TargetPlayer")
                if (found.is_valid) {
                    GameplayUtils.SpawnEntity(scene, "Bullet", found.position)
                }
            }
    )";

    TScriptAsset asset(scriptCode);
    TE_CHECK(asset.ASTValid);

    TScriptInterpreter interpreter;
    interpreter.LoadProgram(asset.GetSharedAST());
    interpreter.BindEntity(spawner.GetID(), scene);

    size_t countBefore = scene->GetEntityManager().GetAliveCount();
    interpreter.DispatchReady();
    size_t countAfter = scene->GetEntityManager().GetAliveCount();

    // Spawner should have spawned Bullet, increasing alive count by 1
    TE_CHECK_EQ(countAfter, countBefore + 1);

    Entity bullet;
    scene->GetEntityManager().ForEachAliveEntity(
        [&](EntityID id)
        {
            if (bullet.IsValid() || id == player.GetID() || id == spawner.GetID())
                return;
            auto *tc = scene->GetEntityManager().GetComponent<TransformComponent>(id);
            if (tc && tc->Transform.Position.x == 150.0f && tc->Transform.Position.y == 75.0f)
            {
                bullet = Entity(id, &scene->GetEntityManager());
            }
        });
    TE_CHECK(bullet.IsValid());
    auto *bulletTC = bullet.GetComponent<TransformComponent>();
    TE_CHECK(bulletTC != nullptr);
    if (bulletTC)
    {
        TE_CHECK_EQ(bulletTC->Transform.Position.x, 150.0f);
        TE_CHECK_EQ(bulletTC->Transform.Position.y, 75.0f);
    }
}
