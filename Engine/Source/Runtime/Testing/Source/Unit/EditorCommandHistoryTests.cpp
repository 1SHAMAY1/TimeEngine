#include "PreRequisites.h"
#include "Editor/History/EditorCommandHistory.hpp"
#include "Editor/History/Commands/EntityTransformCommand.hpp"
#include "Editor/History/Commands/EntityHierarchyCommand.hpp"
#include "Editor/History/Commands/PropertyChangeCommand.hpp"
#include "Editor/History/Commands/CreateEntityCommand.hpp"
#include "Editor/History/Commands/DestroyEntityCommand.hpp"
#include "Editor/History/Commands/ChangeAssetTextureCommand.hpp"
#include "Sprite.hpp"
#include "SpriteSheet.hpp"
#include "Scene.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_PushUndoRedo)
{
    auto &history = EditorCommandHistory::Get();
    history.Clear();
    TE_CHECK_EQ(history.GetCommandCount(), 0u);
    TE_CHECK_EQ(history.GetCurrentIndex(), 0u);
    TE_CHECK(!history.CanUndo());
    TE_CHECK(!history.CanRedo());

    int testValue = 10;
    auto cmd1 = CreateRef<PropertyChangeCommand<int>>("TestVal", &testValue, 10, 20);
    history.ExecuteCommand(cmd1);

    TE_CHECK_EQ(testValue, 20);
    TE_CHECK_EQ(history.GetCommandCount(), 1u);
    TE_CHECK_EQ(history.GetCurrentIndex(), 1u);
    TE_CHECK(history.CanUndo());
    TE_CHECK(!history.CanRedo());

    // Undo
    TE_CHECK(history.Undo());
    TE_CHECK_EQ(testValue, 10);
    TE_CHECK_EQ(history.GetCurrentIndex(), 0u);
    TE_CHECK(!history.CanUndo());
    TE_CHECK(history.CanRedo());

    // Redo
    TE_CHECK(history.Redo());
    TE_CHECK_EQ(testValue, 20);
    TE_CHECK_EQ(history.GetCurrentIndex(), 1u);
    TE_CHECK(history.CanUndo());
    TE_CHECK(!history.CanRedo());
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_ContinuousMerge)
{
    auto &history = EditorCommandHistory::Get();
    history.Clear();

    int testVal = 0;
    auto cmd1 = CreateRef<PropertyChangeCommand<int>>("MergeVal", &testVal, 0, 5);
    auto cmd2 = CreateRef<PropertyChangeCommand<int>>("MergeVal", &testVal, 5, 10);

    history.ExecuteCommand(cmd1);
    TE_CHECK_EQ(testVal, 5);
    TE_CHECK_EQ(history.GetCommandCount(), 1u);

    // Second command on same target merges with first
    history.ExecuteCommand(cmd2);
    TE_CHECK_EQ(testVal, 10);
    TE_CHECK_EQ(history.GetCommandCount(), 1u); // Merged into 1 slot

    // Single undo should revert all the way to 0
    history.Undo();
    TE_CHECK_EQ(testVal, 0);

    // Single redo should jump all the way to 10
    history.Redo();
    TE_CHECK_EQ(testVal, 10);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_JumpToIndex)
{
    auto &history = EditorCommandHistory::Get();
    history.Clear();

    int v1 = 0, v2 = 0, v3 = 0;
    history.ExecuteCommand(CreateRef<PropertyChangeCommand<int>>("V1", &v1, 0, 100));
    history.ExecuteCommand(CreateRef<PropertyChangeCommand<int>>("V2", &v2, 0, 200));
    history.ExecuteCommand(CreateRef<PropertyChangeCommand<int>>("V3", &v3, 0, 300));

    TE_CHECK_EQ(history.GetCommandCount(), 3u);
    TE_CHECK_EQ(history.GetCurrentIndex(), 3u);
    TE_CHECK_EQ(v1, 100);
    TE_CHECK_EQ(v2, 200);
    TE_CHECK_EQ(v3, 300);

    // Jump back to index 1 (only V1 executed)
    history.JumpToIndex(1);
    TE_CHECK_EQ(history.GetCurrentIndex(), 1u);
    TE_CHECK_EQ(v1, 100);
    TE_CHECK_EQ(v2, 0);
    TE_CHECK_EQ(v3, 0);

    // Jump back to initial state 0
    history.JumpToIndex(0);
    TE_CHECK_EQ(history.GetCurrentIndex(), 0u);
    TE_CHECK_EQ(v1, 0);
    TE_CHECK_EQ(v2, 0);
    TE_CHECK_EQ(v3, 0);

    // Jump forward to index 3 (all applied)
    history.JumpToIndex(3);
    TE_CHECK_EQ(history.GetCurrentIndex(), 3u);
    TE_CHECK_EQ(v1, 100);
    TE_CHECK_EQ(v2, 200);
    TE_CHECK_EQ(v3, 300);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_CreateAndDestroyEntity)
{
    auto &history = EditorCommandHistory::Get();
    history.Clear();

    auto scene = CreateRef<Scene>("TestScene");
    EntityManager &em = scene->GetEntityManager();

    // 1. Create Entity via command
    auto createCmd = CreateRef<CreateEntityCommand>(scene, "PlayerHero");
    history.ExecuteCommand(createCmd);

    EntityID createdID = createCmd->GetCreatedEntityID();
    TE_CHECK(em.IsValid(createdID));
    TE_CHECK_EQ(history.GetCommandCount(), 1u);
    TE_CHECK_EQ(history.GetCurrentIndex(), 1u);

    // 2. Undo entity creation -> Entity is destroyed
    TE_CHECK(history.Undo());
    TE_CHECK(!em.IsValid(createdID));
    TE_CHECK_EQ(history.GetCurrentIndex(), 0u);

    // 3. Redo entity creation -> Entity is resurrected
    TE_CHECK(history.Redo());
    EntityID redoneID = createCmd->GetCreatedEntityID();
    TE_CHECK(em.IsValid(redoneID));
    TE_CHECK_EQ(history.GetCurrentIndex(), 1u);

    // 4. Delete Entity via command
    Entity e(redoneID, &em);
    auto destroyCmd = CreateRef<DestroyEntityCommand>(scene, e);
    history.ExecuteCommand(destroyCmd);

    TE_CHECK(!em.IsValid(redoneID));
    TE_CHECK_EQ(history.GetCommandCount(), 2u);
    TE_CHECK_EQ(history.GetCurrentIndex(), 2u);

    // 5. Undo deletion -> Entity is restored
    TE_CHECK(history.Undo());
    EntityID restoredID = destroyCmd->GetEntityID();
    TE_CHECK(em.IsValid(restoredID));
    TE_CHECK_EQ(history.GetCurrentIndex(), 1u);

    // 6. Redo deletion -> Entity is deleted again
    TE_CHECK(history.Redo());
    TE_CHECK(!em.IsValid(restoredID));
    TE_CHECK_EQ(history.GetCurrentIndex(), 2u);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_ChangeSpriteTextureCommand)
{
    auto &history = EditorCommandHistory::Get();
    history.Clear();

    auto sprite = CreateRef<Sprite>();
    AssetHandle handleA = 1001;
    AssetHandle handleB = 2002;

    sprite->SetTextureHandle(handleA);
    TE_CHECK_EQ(sprite->GetTextureHandle(), handleA);

    // Execute change to handleB
    auto cmd = CreateRef<ChangeAssetTextureCommand<Sprite>>(sprite, handleA, handleB);
    history.ExecuteCommand(cmd);

    TE_CHECK_EQ(sprite->GetTextureHandle(), handleB);
    TE_CHECK_EQ(history.GetCommandCount(), 1u);
    TE_CHECK_EQ(history.GetCurrentIndex(), 1u);

    // Undo -> reverts to handleA
    TE_CHECK(history.Undo());
    TE_CHECK_EQ(sprite->GetTextureHandle(), handleA);

    // Redo -> re-applies handleB
    TE_CHECK(history.Redo());
    TE_CHECK_EQ(sprite->GetTextureHandle(), handleB);
}

TE_TEST_CASE(EditorCommandHistorySuite, CommandHistory_ChangeSpriteSheetTextureCommand)
{
    auto &history = EditorCommandHistory::Get();
    history.Clear();

    auto sheet = CreateRef<SpriteSheet>();
    AssetHandle handleA = 5001;
    AssetHandle handleB = 5002;

    sheet->SetTextureHandle(handleA);
    TE_CHECK_EQ(sheet->GetTextureHandle(), handleA);

    // Execute change to handleB
    auto cmd = CreateRef<ChangeAssetTextureCommand<SpriteSheet>>(sheet, handleA, handleB);
    history.ExecuteCommand(cmd);

    TE_CHECK_EQ(sheet->GetTextureHandle(), handleB);
    TE_CHECK_EQ(history.GetCommandCount(), 1u);

    // Undo
    TE_CHECK(history.Undo());
    TE_CHECK_EQ(sheet->GetTextureHandle(), handleA);

    // Redo
    TE_CHECK(history.Redo());
    TE_CHECK_EQ(sheet->GetTextureHandle(), handleB);
}


