#include "PreRequisites.h"
#include "SaveGame.hpp"
#include "SaveGameManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(SaveGameSystem, SaveGame_CreateAndPopulate)
{
    auto save = CreateRef<SaveGame>("TestSlot");
    TE_CHECK_EQ(save->SlotName, "TestSlot");
    TE_CHECK_EQ(save->Version, 1u);

    save->SetInt("PlayerLevel", 42);
    save->SetInt("Score", 9999);
    save->SetFloat("Health", 87.5);
    save->SetFloat("Speed", 350.0);
    save->SetString("PlayerName", "Hero");
    save->SetBool("HasKeycard", true);
    save->SetBool("IsHardMode", false);
    save->SetSerializedWorldState("{\"Entities\":[{\"ID\":1,\"Tag\":\"Player\"}]}");

    TE_CHECK(save->HasInt("PlayerLevel"));
    TE_CHECK_EQ(save->GetInt("PlayerLevel"), 42);
    TE_CHECK_EQ(save->GetInt("Score"), 9999);
    TE_CHECK_EQ(save->GetInt("NonExistent", -1), -1);

    TE_CHECK(save->HasFloat("Health"));
    TE_CHECK_EQ(save->GetFloat("Health"), 87.5);

    TE_CHECK(save->HasString("PlayerName"));
    TE_CHECK_EQ(save->GetString("PlayerName"), "Hero");

    TE_CHECK(save->HasBool("HasKeycard"));
    TE_CHECK(save->GetBool("HasKeycard"));
    TE_CHECK(!save->GetBool("IsHardMode"));

    TE_CHECK_EQ(save->GetSerializedWorldState(), "{\"Entities\":[{\"ID\":1,\"Tag\":\"Player\"}]}");
}

TE_TEST_CASE(SaveGameSystem, SaveGame_SerializeAndDeserialize)
{
    TEString testDir = "Artifacts/Intermediate/Saved/TestTemp";
    TEString testPath = testDir / "Unit_SaveGameTest.teasset";
    if (!TEFileSystem::Exists(testDir))
    {
        TEFileSystem::CreateDirectories(testDir);
    }

    auto saveOut = CreateRef<SaveGame>("UnitSlot");
    saveOut->PlaytimeSeconds = 125.5f;
    saveOut->SetInt("Coins", 500);
    saveOut->SetFloat("Mana", 100.0);
    saveOut->SetString("QuestStage", "FindTheCrystal");
    saveOut->SetBool("BossDefeated", true);
    saveOut->SetSerializedWorldState("{\"Scene\":\"Level01\"}");

    bool saved = saveOut->SaveToFile(testPath);
    TE_CHECK(saved);
    TE_CHECK(TEFileSystem::Exists(testPath));

    auto saveIn = CreateRef<SaveGame>();
    bool loaded = saveIn->LoadFromFile(testPath);
    TE_CHECK(loaded);

    TE_CHECK_EQ(saveIn->SlotName, "UnitSlot");
    TE_CHECK_EQ(saveIn->GetInt("Coins"), 500);
    TE_CHECK_EQ(saveIn->GetFloat("Mana"), 100.0);
    TE_CHECK_EQ(saveIn->GetString("QuestStage"), "FindTheCrystal");
    TE_CHECK(saveIn->GetBool("BossDefeated"));
    TE_CHECK_EQ(saveIn->GetSerializedWorldState(), "{\"Scene\":\"Level01\"}");

    // Cleanup
    TEFileSystem::Remove(testPath);
    if (TEFileSystem::Exists(testDir))
    {
        TEFileSystem::RemoveAll(testDir);
    }
}

TE_TEST_CASE(SaveGameSystem, SaveGameManager_SlotOperations)
{
    TEString slotName = "Slot_IntegrationTest";

    // Ensure clean state
    if (SaveGameManager::DoesSaveExist(slotName))
    {
        SaveGameManager::DeleteSaveSlot(slotName);
    }
    TE_CHECK(!SaveGameManager::DoesSaveExist(slotName));

    auto save = CreateRef<SaveGame>(slotName);
    save->SetInt("SaveVersion", 2);
    save->SetString("Location", "Castle");

    bool saved = SaveGameManager::SaveGameToSlot(save, slotName);
    TE_CHECK(saved);
    TE_CHECK(SaveGameManager::DoesSaveExist(slotName));

    auto loaded = SaveGameManager::LoadGameFromSlot(slotName);
    TE_CHECK(loaded != nullptr);
    if (loaded)
    {
        TE_CHECK_EQ(loaded->GetInt("SaveVersion"), 2);
        TE_CHECK_EQ(loaded->GetString("Location"), "Castle");
    }

    TEArray<TEString> allSlots = SaveGameManager::GetAllSaveSlots();
    TE_CHECK(allSlots.Contains(slotName));

    bool deleted = SaveGameManager::DeleteSaveSlot(slotName);
    TE_CHECK(deleted);
    TE_CHECK(!SaveGameManager::DoesSaveExist(slotName));

    // Clean up created save directory
    TEString saveDir = SaveGameManager::GetSaveDirectory();
    if (TEFileSystem::Exists(saveDir))
    {
        TEFileSystem::RemoveAll(saveDir);
        TEString parentDir = saveDir.GetParentPath();
        if (parentDir.Contains("Artifacts") && TEFileSystem::Exists(parentDir))
        {
            TEFileSystem::RemoveAll(parentDir);
        }
    }
}
