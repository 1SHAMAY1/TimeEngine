#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "TagComponent.hpp"
#include "SpriteComponent.hpp"
#include "ECS/ComponentTypeID.hpp"
#include "ECS/ComponentMask.hpp"
#include "ECS/Archetype.hpp"
#include "ECS/Query.hpp"
#include "ECS/SystemScheduler.hpp"
#include "ECS/RenderWorld.hpp"
#include "DynamicSchemaComponent.hpp"
#include "BoxComponent.hpp"
#include "LightComponent.hpp"
#include "AmbientLightComponent.hpp"

struct TestPositionComponent
{
    float X = 0.0f;
    float Y = 0.0f;
};

struct TestVelocityComponent
{
    float Vx = 1.0f;
    float Vy = 2.0f;
};

struct TestHeavyPayloadComponent
{
    uint8_t Data[1024];
    TestHeavyPayloadComponent()
    {
        for (size_t i = 0; i < 1024; ++i)
            Data[i] = static_cast<uint8_t>(i % 256);
    }
};

TE_TEST_CASE(PureECS, ComponentTypeIDAndMask)
{
    ComponentID id1 = ComponentTypeID::Get<TestPositionComponent>();
    ComponentID id2 = ComponentTypeID::Get<TestVelocityComponent>();
    ComponentID id1_again = ComponentTypeID::Get<TestPositionComponent>();

    TE_CHECK_NE(id1, id2);
    TE_CHECK_EQ(id1, id1_again);

    ComponentMask mask = MakeComponentBitSet<TestPositionComponent, TestVelocityComponent>();
    TE_CHECK(mask.Test(id1));
    TE_CHECK(mask.Test(id2));
    TE_CHECK_EQ(mask.Count(), 2);
}

TE_TEST_CASE(PureECS, ArchetypeEntityCreationAndQuery)
{
    EntityManager em;

    Entity e1 = em.CreateEntity();
    auto *pos1 = e1.AddComponent<TestPositionComponent>();
    pos1->X = 10.0f;
    pos1->Y = 20.0f;

    auto *vel1 = e1.AddComponent<TestVelocityComponent>();
    vel1->Vx = 5.0f;
    vel1->Vy = 15.0f;

    Entity e2 = em.CreateEntity();
    auto *pos2 = e2.AddComponent<TestPositionComponent>();
    pos2->X = 100.0f;
    pos2->Y = 200.0f;

    TE_CHECK(e1.HasComponent<TestPositionComponent>());
    TE_CHECK(e1.HasComponent<TestVelocityComponent>());
    TE_CHECK(e2.HasComponent<TestPositionComponent>());
    TE_CHECK(!e2.HasComponent<TestVelocityComponent>());

    size_t posCount = 0;
    ComponentQuery<TestPositionComponent> qPos(em);
    qPos.ForEach([&](EntityID id, TestPositionComponent &pos) { posCount++; });
    TE_CHECK_EQ(posCount, 2);

    size_t posVelCount = 0;
    ComponentQuery<TestPositionComponent, TestVelocityComponent> qPosVel(em);
    qPosVel.ForEach(
        [&](EntityID id, TestPositionComponent &pos, TestVelocityComponent &vel)
        {
            pos.X += vel.Vx;
            pos.Y += vel.Vy;
            posVelCount++;
        });
    TE_CHECK_EQ(posVelCount, 1);
    auto *checkPos = e1.GetComponent<TestPositionComponent>();
    TE_CHECK(checkPos != nullptr);
    TE_CHECK_EQ(checkPos->X, 15.0f);
    TE_CHECK_EQ(checkPos->Y, 35.0f);
}

TE_TEST_CASE(PureECS, EntityRemovalAndSwapLast)
{
    EntityManager em;
    Entity e1 = em.CreateEntity();
    Entity e2 = em.CreateEntity();
    Entity e3 = em.CreateEntity();

    auto *p1 = e1.AddComponent<TestPositionComponent>();
    p1->X = 1.0f;
    auto *p2 = e2.AddComponent<TestPositionComponent>();
    p2->X = 2.0f;
    auto *p3 = e3.AddComponent<TestPositionComponent>();
    p3->X = 3.0f;

    TE_CHECK_EQ(em.GetAliveCount(), 3);

    em.DestroyEntity(e2);
    TE_CHECK_EQ(em.GetAliveCount(), 2);
    TE_CHECK(!em.IsValid(e2.GetID()));
    TE_CHECK(em.IsValid(e1.GetID()));
    TE_CHECK(em.IsValid(e3.GetID()));

    auto *checkP3 = e3.GetComponent<TestPositionComponent>();
    TE_CHECK(checkP3 != nullptr);
    TE_CHECK_EQ(checkP3->X, 3.0f);
}

TE_STRESS_TEST_CASE(PureECS, MassiveEntityStress100K)
{
    EntityManager em;
    constexpr size_t EntityCount = 100000;

    TEArray<Entity> entities;

    TE_BENCHMARK("Spawn 100k Entities with Position and Velocity", EntityCount,
                 (
                     [&]()
                     {
                         for (size_t i = 0; i < EntityCount; ++i)
                         {
                             Entity e = em.CreateEntityWith<TestPositionComponent, TestVelocityComponent>();
                             auto *pos = e.GetComponent<TestPositionComponent>();
                             if (pos)
                             {
                                 pos->X = static_cast<float>(i);
                                 pos->Y = static_cast<float>(i * 2);
                             }
                             auto *vel = e.GetComponent<TestVelocityComponent>();
                             if (vel)
                             {
                                 vel->Vx = 1.0f;
                                 vel->Vy = 1.0f;
                             }
                             entities.Add(e);
                         }
                     }));

    TE_CHECK_EQ(em.GetAliveCount(), EntityCount);

    TE_BENCHMARK("Query and Iterate 100k Entities in ECS", EntityCount,
                 (
                     [&]()
                     {
                         ComponentQuery<TestPositionComponent, TestVelocityComponent> q(em);
                         q.ForEach(
                             [](EntityID id, TestPositionComponent &pos, TestVelocityComponent &vel)
                             {
                                 pos.X += vel.Vx;
                                 pos.Y += vel.Vy;
                             });
                     }));

    TE_BENCHMARK("Destroy 100k Entities in ECS", EntityCount,
                 (
                     [&]()
                     {
                         for (auto &e : entities)
                         {
                             em.DestroyEntity(e);
                         }
                     }));

    TE_CHECK_EQ(em.GetAliveCount(), 0);
}

TE_TEST_CASE(PureECS, MemoryLeakAndHeavyPayloadIntegrity)
{
    EntityManager em;
    constexpr size_t BatchSize = 10000;

    for (int cycle = 0; cycle < 5; ++cycle)
    {
        TEArray<Entity> entities;

        for (size_t i = 0; i < BatchSize; ++i)
        {
            Entity e = em.CreateEntity();
            auto *heavy = e.AddComponent<TestHeavyPayloadComponent>();
            TE_CHECK_EQ(heavy->Data[0], 0);
            TE_CHECK_EQ(heavy->Data[255], 255);
            entities.Add(e);
        }

        TE_CHECK_EQ(em.GetAliveCount(), BatchSize);

        for (auto &e : entities)
        {
            em.DestroyEntity(e);
        }

        TE_CHECK_EQ(em.GetAliveCount(), 0);
    }
}

TE_TEST_CASE(PureECS, DeepEntityHierarchyNoStackOverflow)
{
    EntityManager em;
    constexpr size_t Depth = 10000;

    Entity parent = em.CreateEntity();
    parent.AddComponent<TransformComponent>();

    Entity current = parent;
    for (size_t i = 1; i < Depth; ++i)
    {
        Entity child = em.CreateEntity();
        child.AddComponent<TransformComponent>();
        TETransformHierarchyLinkChild(em, current.GetID(), child.GetID());

        current = child;
    }

    TE_CHECK_EQ(em.GetAliveCount(), Depth);

    size_t count = 0;
    Entity traverse = parent;
    while (traverse.IsValid())
    {
        count++;
        auto *tc = traverse.GetComponent<TransformComponent>();
        if (tc && tc->FirstChild != NullEntity)
        {
            traverse = Entity(tc->FirstChild, &em);
        }
        else
        {
            break;
        }
    }

    TE_CHECK_EQ(count, Depth);
}

TE_TEST_CASE(PureECS, GenerationalEntityIDReuseAndStaleRejection)
{
    EntityManager em;
    Entity e1 = em.CreateEntity();
    const EntityID id1 = e1.GetID();
    TE_CHECK(em.IsValid(id1));

    em.DestroyEntity(e1);
    TE_CHECK(!em.IsValid(id1));

    Entity e2 = em.CreateEntity();
    const EntityID id2 = e2.GetID();
    TE_CHECK(em.IsValid(id2));
    TE_CHECK(!em.IsValid(id1));
    TE_CHECK_NE(id1, id2);
    TE_CHECK_EQ(GetEntitySlotIndex(id1), GetEntitySlotIndex(id2));
    TE_CHECK(GetEntityGeneration(id2) > GetEntityGeneration(id1));
}

TE_TEST_CASE(PureECS, Chunked100kEntityTightIteration)
{
    EntityManager em;
    constexpr size_t Count = 100000;
    for (size_t i = 0; i < Count; ++i)
    {
        Entity e = em.CreateEntityWith<TestPositionComponent, TestVelocityComponent>();
        if (auto *p = e.GetComponent<TestPositionComponent>())
            p->X = static_cast<float>(i);
    }

    TE_CHECK_EQ(em.GetAliveCount(), Count);

    ComponentQuery<TestPositionComponent, TestVelocityComponent> query(em);
    size_t visited = 0;
    query.ForEach(
        [&](EntityID, TestPositionComponent &pos, TestVelocityComponent &vel)
        {
            pos.X += vel.Vx;
            pos.Y += vel.Vy;
            ++visited;
        });

    TE_CHECK_EQ(visited, Count);
}

TE_TEST_CASE(PureECS, DynamicSchemaCompilerUnlimited40Schemas)
{
    EntityManager em;
    auto &compiler = DynamicSchemaCompiler::Get();
    const TEString owner = "ECSTestUnlimitedSchemas";

    TEArray<TEString> classNames;
    for (int i = 0; i < 40; ++i)
    {
        TEString cls = "UnlimitedTestSchema_" + TEString::FromInt(i);
        classNames.Add(cls);
        TEString src = "AssetType: ComponentSchema\n"
                       "Component: " +
                       cls +
                       "\n"
                       "DisplayName: " +
                       cls +
                       "\n"
                       "Prop: Value|float|Value|1.0\n";
        TE_CHECK(compiler.RegisterSchemaFromString(src, owner));
    }

    Entity e = em.CreateEntity();
    const DynamicComponentSchema *last = compiler.FindSchema(classNames[39]);
    TE_CHECK(last != nullptr);
    const ComponentMetadata *meta = ComponentRegistry::Get().GetMetadata(classNames[39]);
    TE_CHECK(meta != nullptr && meta->Factory != nullptr);
    void *raw = meta->Factory(&em, e.GetID());
    TE_CHECK(raw != nullptr);
    TE_CHECK(em.GetComponentRaw(e.GetID(), last->ID) == raw);

    em.DestroyEntity(e);
    compiler.UnloadPluginSchemas(owner);
}

TE_TEST_CASE(PureECS, SystemSchedulerDAGOrdering)
{
    EntityManager em;
    SystemScheduler sched;
    TEArray<int> order;

    SystemDescriptor sC;
    sC.Name = "TestDAG_C";
    sC.Phase = ESystemPhase::Logic;
    sC.RunAfter.Add("TestDAG_B");
    sC.Func = [&order](EntityManager &, float) { order.Add(3); };

    SystemDescriptor sA;
    sA.Name = "TestDAG_A";
    sA.Phase = ESystemPhase::Logic;
    sA.Func = [&order](EntityManager &, float) { order.Add(1); };

    SystemDescriptor sB;
    sB.Name = "TestDAG_B";
    sB.Phase = ESystemPhase::Logic;
    sB.RunAfter.Add("TestDAG_A");
    sB.Func = [&order](EntityManager &, float) { order.Add(2); };

    // Register out of order; DAG topological sort must execute A -> B -> C
    sched.RegisterLocal(sC);
    sched.RegisterLocal(sA);
    sched.RegisterLocal(sB);

    sched.ExecutePhase(ESystemPhase::Logic, em, 0.016f);
    TE_CHECK_EQ(order.Num(), 3u);
    TE_CHECK_EQ(order[0], 1);
    TE_CHECK_EQ(order[1], 2);
    TE_CHECK_EQ(order[2], 3);
}

TE_TEST_CASE(PureECS, RenderWorldDoubleBufferAndHiddenMask)
{
    EntityManager em;
    Entity e = em.CreateEntity();
    e.AddComponent<TransformComponent>(TEVector(1.0f, 2.0f, 0.0f));
    e.AddComponent<SpriteComponent>();
    e.AddComponent<BoxComponent>();
    e.AddComponent<LightComponent>();
    e.AddComponent<AmbientLightComponent>();

    RenderWorld rw;
    rw.ExtractFrom(em);
    rw.SwapBuffers();

    const RenderFrameData &frame1 = rw.GetReadFrame();
    TE_CHECK(frame1.HasAmbient);
    TE_CHECK_EQ(frame1.Lights.Num(), 1u);
    TE_CHECK_EQ(frame1.Packets.Num(), 2u); // Sprite + Box

    // Verify HiddenComponents mask filters out BoxComponent cleanly
    ComponentMask hidden;
    hidden.Set(ComponentTypeID::Get<BoxComponent>());
    rw.ExtractFrom(em, &hidden);
    rw.SwapBuffers();

    const RenderFrameData &frame2 = rw.GetReadFrame();
    TE_CHECK_EQ(frame2.Packets.Num(), 1u); // Sprite only
}
