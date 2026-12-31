#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "Sprite.hpp"
#include "SpriteSheet.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_PushUndoRedo)
{
    auto &history = EditorWorld::GetUndoHistory();
    history.Clear();
    TE_CHECK_EQ(history.Count(), 0u);
    TE_CHECK_EQ(history.Cursor(), 0u);
    TE_CHECK(!history.CanUndo());
    TE_CHECK(!history.CanRedo());

    int testValue = 10;
    history.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("TestVal", &testValue, 10, 20));

    TE_CHECK_EQ(testValue, 20);
    TE_CHECK_EQ(history.Count(), 1u);
    TE_CHECK_EQ(history.Cursor(), 1u);
    TE_CHECK(history.CanUndo());
    TE_CHECK(!history.CanRedo());

    TE_CHECK(history.Undo());
    TE_CHECK_EQ(testValue, 10);
    TE_CHECK_EQ(history.Cursor(), 0u);
    TE_CHECK(!history.CanUndo());
    TE_CHECK(history.CanRedo());

    TE_CHECK(history.Redo());
    TE_CHECK_EQ(testValue, 20);
    TE_CHECK_EQ(history.Cursor(), 1u);
    TE_CHECK(history.CanUndo());
    TE_CHECK(!history.CanRedo());
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_ContinuousMerge)
{
    auto &history = EditorWorld::GetUndoHistory();
    history.Clear();

    int testVal = 0;
    history.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("MergeVal", &testVal, 0, 5));
    TE_CHECK_EQ(testVal, 5);
    TE_CHECK_EQ(history.Count(), 1u);

    // Second entry with matching MergeKey coalesces into first slot keeping original UndoFn
    history.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("MergeVal", &testVal, 5, 10));
    TE_CHECK_EQ(testVal, 10);
    TE_CHECK_EQ(history.Count(), 1u);

    TE_CHECK(history.Undo());
    TE_CHECK_EQ(testVal, 0);

    TE_CHECK(history.Redo());
    TE_CHECK_EQ(testVal, 10);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_JumpToIndex)
{
    auto &history = EditorWorld::GetUndoHistory();
    history.Clear();

    int v1 = 0, v2 = 0, v3 = 0;
    history.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("V1", &v1, 0, 100));
    history.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("V2", &v2, 0, 200));
    history.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("V3", &v3, 0, 300));

    TE_CHECK_EQ(history.Count(), 3u);
    TE_CHECK_EQ(history.Cursor(), 3u);
    TE_CHECK_EQ(v1, 100);
    TE_CHECK_EQ(v2, 200);
    TE_CHECK_EQ(v3, 300);

    history.JumpToIndex(1);
    TE_CHECK_EQ(history.Cursor(), 1u);
    TE_CHECK_EQ(v1, 100);
    TE_CHECK_EQ(v2, 0);
    TE_CHECK_EQ(v3, 0);

    history.JumpToIndex(0);
    TE_CHECK_EQ(history.Cursor(), 0u);
    TE_CHECK_EQ(v1, 0);
    TE_CHECK_EQ(v2, 0);
    TE_CHECK_EQ(v3, 0);

    history.JumpToIndex(3);
    TE_CHECK_EQ(history.Cursor(), 3u);
    TE_CHECK_EQ(v1, 100);
    TE_CHECK_EQ(v2, 200);
    TE_CHECK_EQ(v3, 300);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_CreateAndDestroyEntity)
{
    auto &history = EditorWorld::GetUndoHistory();
    history.Clear();

    auto scene = CreateRef<Scene>("TestScene");
    EntityManager &em = scene->GetEntityManager();

    TERef<EditorEntityUndoState> createState;
    history.PushAndExecute(EditorUndoActions::MakeCreateEntity(scene, "PlayerHero", nullptr, &createState));

    EntityID createdID = createState->EntityId;
    TE_CHECK(em.IsValid(createdID));
    TE_CHECK_EQ(history.Count(), 1u);
    TE_CHECK_EQ(history.Cursor(), 1u);

    TE_CHECK(history.Undo());
    TE_CHECK(!em.IsValid(createdID));
    TE_CHECK_EQ(history.Cursor(), 0u);

    TE_CHECK(history.Redo());
    EntityID redoneID = createState->EntityId;
    TE_CHECK(em.IsValid(redoneID));
    TE_CHECK_EQ(history.Cursor(), 1u);

    Entity e(redoneID, &em);
    TERef<EditorEntityUndoState> destroyState;
    history.PushAndExecute(EditorUndoActions::MakeDestroyEntity(scene, e, &destroyState));

    TE_CHECK(!em.IsValid(redoneID));
    TE_CHECK_EQ(history.Count(), 2u);
    TE_CHECK_EQ(history.Cursor(), 2u);

    TE_CHECK(history.Undo());
    EntityID restoredID = destroyState->EntityId;
    TE_CHECK(em.IsValid(restoredID));
    TE_CHECK_EQ(history.Cursor(), 1u);

    TE_CHECK(history.Redo());
    TE_CHECK(!em.IsValid(restoredID));
    TE_CHECK_EQ(history.Cursor(), 2u);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_ChangeSpriteTextureCommand)
{
    auto &history = EditorWorld::GetUndoHistory();
    history.Clear();

    auto sprite = CreateRef<Sprite>();
    AssetHandle handleA = 1001;
    AssetHandle handleB = 2002;

    sprite->SetTextureHandle(handleA);
    TE_CHECK_EQ(sprite->GetTextureHandle(), handleA);

    history.PushAndExecute(EditorUndoActions::MakeChangeAssetTexture(sprite, handleA, handleB));

    TE_CHECK_EQ(sprite->GetTextureHandle(), handleB);
    TE_CHECK_EQ(history.Count(), 1u);
    TE_CHECK_EQ(history.Cursor(), 1u);

    TE_CHECK(history.Undo());
    TE_CHECK_EQ(sprite->GetTextureHandle(), handleA);

    TE_CHECK(history.Redo());
    TE_CHECK_EQ(sprite->GetTextureHandle(), handleB);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_ChangeSpriteSheetTextureCommand)
{
    auto &history = EditorWorld::GetUndoHistory();
    history.Clear();

    auto sheet = CreateRef<SpriteSheet>();
    AssetHandle handleA = 5001;
    AssetHandle handleB = 5002;

    sheet->SetTextureHandle(handleA);
    TE_CHECK_EQ(sheet->GetTextureHandle(), handleA);

    history.PushAndExecute(EditorUndoActions::MakeChangeAssetTexture(sheet, handleA, handleB));

    TE_CHECK_EQ(sheet->GetTextureHandle(), handleB);
    TE_CHECK_EQ(history.Count(), 1u);

    TE_CHECK(history.Undo());
    TE_CHECK_EQ(sheet->GetTextureHandle(), handleA);

    TE_CHECK(history.Redo());
    TE_CHECK_EQ(sheet->GetTextureHandle(), handleB);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_RingBufferWrapAround)
{
    EditorUndoRingBuffer ring(3u);
    int changeCount = 0;
    ring.SetOnChanged([&changeCount]() { ++changeCount; });

    int a = 0, b = 0, c = 0, d = 0, e = 0;
    ring.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("A", &a, 0, 1));
    ring.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("B", &b, 0, 2));
    ring.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("C", &c, 0, 3));
    ring.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("D", &d, 0, 4));
    ring.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("E", &e, 0, 5));

    TE_CHECK_EQ(ring.Count(), 3u);
    TE_CHECK_EQ(ring.Cursor(), 3u);
    TE_CHECK_EQ(changeCount, 5);

    // Undoing all 3 surviving entries reverts E, D, C while evicted A & B remain applied
    TE_CHECK(ring.Undo());
    TE_CHECK_EQ(e, 0);
    TE_CHECK(ring.Undo());
    TE_CHECK_EQ(d, 0);
    TE_CHECK(ring.Undo());
    TE_CHECK_EQ(c, 0);
    TE_CHECK(!ring.Undo());
    TE_CHECK_EQ(a, 1);
    TE_CHECK_EQ(b, 2);

    // Jump forward restores C, D, E
    ring.JumpToIndex(3u);
    TE_CHECK_EQ(c, 3);
    TE_CHECK_EQ(d, 4);
    TE_CHECK_EQ(e, 5);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_BreakMergeChainAndNextLabels)
{
    EditorUndoRingBuffer ring(16u);
    int v = 0;
    ring.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("DragX", &v, 0, 5));
    TE_CHECK_EQ(ring.Count(), 1u);
    TE_CHECK_EQ(ring.GetNextUndoLabel(), "Edit Property 'DragX'");
    TE_CHECK_EQ(ring.GetNextRedoLabel(), "");

    ring.BreakMergeChain();
    ring.PushAndExecute(EditorUndoActions::MakePropertyChange<int>("DragX", &v, 5, 10));
    TE_CHECK_EQ(ring.Count(), 2u);
    TE_CHECK_EQ(v, 10);

    TE_CHECK(ring.Undo());
    TE_CHECK_EQ(v, 5);
    TE_CHECK_EQ(ring.GetNextRedoLabel(), "Edit Property 'DragX'");
    TE_CHECK(ring.Undo());
    TE_CHECK_EQ(v, 0);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_BatchAndReparentAndSnapshot)
{
    auto &history = EditorWorld::GetUndoHistory();
    history.Clear();

    auto scene = CreateRef<Scene>("HierarchyUndoTest");
    EntityManager &em = scene->GetEntityManager();

    Entity parentA = scene->CreateEntity("ParentA");
    Entity child = scene->CreateEntity("Child");
    Entity grandChild = scene->CreateEntity("GrandChild");
    scene->SetParent(grandChild, child);

    // 1. Reparent child under parentA
    history.PushAndExecute(
        EditorUndoActions::MakeReparentEntity(scene, child.GetID(), NullEntity, parentA.GetID(), "Child"));
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(child)->Parent, parentA.GetID());

    TE_CHECK(history.Undo());
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(child)->Parent, NullEntity);

    TE_CHECK(history.Redo());
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(child)->Parent, parentA.GetID());

    // 2. Archetype-safe entity snapshot preserves Parent and Child links
    TEString beforeSnap;
    TEString afterSnap;
    SceneSerializer::SerializeEntityToString(scene.get(), child, beforeSnap);
    em.GetComponent<TagComponent>(child)->Tag = "ChildRenamed";
    SceneSerializer::SerializeEntityToString(scene.get(), child, afterSnap);

    history.PushExecuted(EditorUndoActions::MakeEntitySnapshot("Rename Child", scene, child.GetID(), beforeSnap,
                                                               afterSnap));
    TE_CHECK(history.Undo());
    TE_CHECK_EQ(em.GetComponent<TagComponent>(child)->Tag, "Child");
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(child)->Parent, parentA.GetID());
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(grandChild)->Parent, child.GetID());

    TE_CHECK(history.Redo());
    TE_CHECK_EQ(em.GetComponent<TagComponent>(child)->Tag, "ChildRenamed");
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(child)->Parent, parentA.GetID());
    TE_CHECK_EQ(em.GetComponent<TransformComponent>(grandChild)->Parent, child.GetID());

    // 3. Batch undo/redo executes forward and reverts in reverse
    int x = 0;
    TEArray<EditorUndoEntry> batch;
    batch.Add(EditorUndoActions::MakePropertyChange<int>("Step1", &x, 0, 1));
    batch.Add(EditorUndoActions::MakePropertyChange<int>("Step2", &x, 1, 2));
    history.PushAndExecute(EditorUndoActions::MakeBatch("TwoSteps", TEMove(batch)));
    TE_CHECK_EQ(x, 2);
    TE_CHECK(history.Undo());
    TE_CHECK_EQ(x, 0);
    TE_CHECK(history.Redo());
    TE_CHECK_EQ(x, 2);
}
