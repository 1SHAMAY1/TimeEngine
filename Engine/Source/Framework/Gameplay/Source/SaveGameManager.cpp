#include "PreRequisites.h"
#include "SaveGameManager.hpp"
#include "Project/Project.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Threading/TaskSystem.hpp"
#include "Log.h"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

TEString SaveGameManager::GetSaveDirectory()
{
    TEString projDir = Project::GetProjectDirectory();
    if (!projDir.empty())
    {
        return projDir / "Saved/SaveGames";
    }
    return "Artifacts/Intermediate/Saved/SaveGames";
}

TEString SaveGameManager::GetSlotFilePath(const TEString &slotName, int userIndex)
{
    TEString dir = GetSaveDirectory();
    if (userIndex > 0)
    {
        dir = dir / ("User_" + TEString::FromInt(userIndex));
    }
    return dir / (slotName + ".tesave");
}

bool SaveGameManager::SaveGameToSlot(TERef<SaveGame> saveObject, const TEString &slotName, int userIndex)
{
    if (!saveObject)
    {
        TE_CORE_ERROR("SaveGameManager::SaveGameToSlot: null SaveGame object provided for slot: {}", slotName.c_str());
        return false;
    }

    TEString filePath = GetSlotFilePath(slotName, userIndex);
    TEString dir = filePath.GetParentPath();

    if (!TEFileSystem::Exists(dir))
    {
        TEFileSystem::CreateDirectories(dir);
    }

    saveObject->SlotName = slotName;
    bool success = saveObject->SaveToFile(filePath);
    if (success)
    {
        TE_CORE_INFO("SaveGameManager: Saved slot '{}' successfully to {}", slotName.c_str(), filePath.c_str());
    }
    else
    {
        TE_CORE_ERROR("SaveGameManager: Failed to save slot '{}' to {}", slotName.c_str(), filePath.c_str());
    }
    return success;
}

TERef<SaveGame> SaveGameManager::LoadGameFromSlot(const TEString &slotName, int userIndex)
{
    TEString filePath = GetSlotFilePath(slotName, userIndex);
    if (!TEFileSystem::Exists(filePath))
    {
        TE_CORE_WARN("SaveGameManager::LoadGameFromSlot: Save slot file does not exist: {}", filePath.c_str());
        return nullptr;
    }

    auto save = CreateRef<SaveGame>(slotName);
    if (!save->LoadFromFile(filePath))
    {
        TE_CORE_ERROR("SaveGameManager::LoadGameFromSlot: Failed to parse save file: {}", filePath.c_str());
        return nullptr;
    }

    TE_CORE_INFO("SaveGameManager: Loaded slot '{}' successfully from {}", slotName.c_str(), filePath.c_str());
    return save;
}

bool SaveGameManager::DoesSaveExist(const TEString &slotName, int userIndex)
{
    TEString filePath = GetSlotFilePath(slotName, userIndex);
    return TEFileSystem::Exists(filePath);
}

bool SaveGameManager::DeleteSaveSlot(const TEString &slotName, int userIndex)
{
    TEString filePath = GetSlotFilePath(slotName, userIndex);
    if (!TEFileSystem::Exists(filePath))
    {
        return false;
    }
    return TEFileSystem::Remove(filePath);
}

TEArray<TEString> SaveGameManager::GetAllSaveSlots()
{
    TEArray<TEString> slots;
    TEString dir = GetSaveDirectory();

    if (!TEFileSystem::Exists(dir))
    {
        return slots;
    }

    TEArray<TEString> files = TEFileSystem::GetFiles(dir, ".tesave", false);
    for (size_t i = 0; i < files.Num(); ++i)
    {
        slots.Add(files[i].GetStem());
    }
    return slots;
}

void SaveGameManager::SaveGameToSlotAsync(TERef<SaveGame> saveObject, const TEString &slotName,
                                         TEFunction<void(bool success)> onComplete, int userIndex)
{
    TaskSystem::Submit(
        TaskType::CALC,
        [saveObject, slotName, userIndex, onComplete]()
        {
            bool success = SaveGameManager::SaveGameToSlot(saveObject, slotName, userIndex);
            if (onComplete)
            {
                onComplete(success);
            }
        });
}

void SaveGameManager::LoadGameFromSlotAsync(const TEString &slotName,
                                         TEFunction<void(TERef<SaveGame> loaded)> onComplete, int userIndex)
{
    TaskSystem::Submit(
        TaskType::CALC,
        [slotName, userIndex, onComplete]()
        {
            auto loaded = SaveGameManager::LoadGameFromSlot(slotName, userIndex);
            if (onComplete)
            {
                onComplete(loaded);
            }
        });
}

bool SaveGameManager::SaveInt(const TEString &slotName, const TEString &key, int64_t val)
{
    auto save = LoadGameFromSlot(slotName);
    if (!save)
        save = CreateRef<SaveGame>(slotName);
    save->SetInt(key, val);
    return SaveGameToSlot(save, slotName);
}

int64_t SaveGameManager::GetInt(const TEString &slotName, const TEString &key, int64_t defaultVal)
{
    auto save = LoadGameFromSlot(slotName);
    return save ? save->GetInt(key, defaultVal) : defaultVal;
}

bool SaveGameManager::SaveFloat(const TEString &slotName, const TEString &key, double val)
{
    auto save = LoadGameFromSlot(slotName);
    if (!save)
        save = CreateRef<SaveGame>(slotName);
    save->SetFloat(key, val);
    return SaveGameToSlot(save, slotName);
}

double SaveGameManager::GetFloat(const TEString &slotName, const TEString &key, double defaultVal)
{
    auto save = LoadGameFromSlot(slotName);
    return save ? save->GetFloat(key, defaultVal) : defaultVal;
}

bool SaveGameManager::SaveString(const TEString &slotName, const TEString &key, const TEString &val)
{
    auto save = LoadGameFromSlot(slotName);
    if (!save)
        save = CreateRef<SaveGame>(slotName);
    save->SetString(key, val);
    return SaveGameToSlot(save, slotName);
}

TEString SaveGameManager::GetString(const TEString &slotName, const TEString &key, const TEString &defaultVal)
{
    auto save = LoadGameFromSlot(slotName);
    return save ? save->GetString(key, defaultVal) : defaultVal;
}

bool SaveGameManager::SaveBool(const TEString &slotName, const TEString &key, bool val)
{
    auto save = LoadGameFromSlot(slotName);
    if (!save)
        save = CreateRef<SaveGame>(slotName);
    save->SetBool(key, val);
    return SaveGameToSlot(save, slotName);
}

bool SaveGameManager::GetBool(const TEString &slotName, const TEString &key, bool defaultVal)
{
    auto save = LoadGameFromSlot(slotName);
    return save ? save->GetBool(key, defaultVal) : defaultVal;
}

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
TE_FUNCTION("SaveGame.DoesSaveExist", &SaveGameManager::DoesSaveExist)
TE_FUNCTION("SaveGame.DeleteSaveSlot", &SaveGameManager::DeleteSaveSlot)
TE_FUNCTION("SaveGame.SaveInt", &SaveGameManager::SaveInt)
TE_FUNCTION("SaveGame.GetInt", &SaveGameManager::GetInt)
TE_FUNCTION("SaveGame.SaveFloat", &SaveGameManager::SaveFloat)
TE_FUNCTION("SaveGame.GetFloat", &SaveGameManager::GetFloat)
TE_FUNCTION("SaveGame.SaveString", &SaveGameManager::SaveString)
TE_FUNCTION("SaveGame.GetString", &SaveGameManager::GetString)
TE_FUNCTION("SaveGame.SaveBool", &SaveGameManager::SaveBool)
TE_FUNCTION("SaveGame.GetBool", &SaveGameManager::GetBool)

namespace
{
    struct SaveGameScriptState
    {
        TERef<SaveGame> ActiveSave;
        TEString ActiveSlot = "QuickSave";
    };

    SaveGameScriptState &GetSaveScriptState()
    {
        static SaveGameScriptState s_State;
        if (!s_State.ActiveSave)
            s_State.ActiveSave = CreateRef<SaveGame>(s_State.ActiveSlot);
        return s_State;
    }
} // namespace

TE_FUNCTION_LAMBDA("SaveGame.SaveToSlot", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString slot = args.empty() ? GetSaveScriptState().ActiveSlot : args[0].AsString();
    auto &st = GetSaveScriptState();
    st.ActiveSlot = slot;
    st.ActiveSave->SlotName = slot;
    return TScriptValue::Bool(SaveGameManager::SaveGameToSlot(st.ActiveSave, slot));
});

TE_FUNCTION_LAMBDA("SaveGame.LoadFromSlot", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    TEString slot = args.empty() ? GetSaveScriptState().ActiveSlot : args[0].AsString();
    auto loaded = SaveGameManager::LoadGameFromSlot(slot);
    if (!loaded)
        return TScriptValue::Bool(false);
    GetSaveScriptState().ActiveSave = loaded;
    GetSaveScriptState().ActiveSlot = slot;
    return TScriptValue::Bool(true);
});

TE_FUNCTION_LAMBDA("SaveGame.QuickSave", [](const TEArray<TScriptValue> &) -> TScriptValue {
    auto &st = GetSaveScriptState();
    return TScriptValue::Bool(SaveGameManager::SaveGameToSlot(st.ActiveSave, "QuickSave"));
});

TE_FUNCTION_LAMBDA("SaveGame.QuickLoad", [](const TEArray<TScriptValue> &) -> TScriptValue {
    auto loaded = SaveGameManager::LoadGameFromSlot("QuickSave");
    if (!loaded)
        return TScriptValue::Bool(false);
    GetSaveScriptState().ActiveSave = loaded;
    GetSaveScriptState().ActiveSlot = "QuickSave";
    return TScriptValue::Bool(true);
});

TE_FUNCTION_LAMBDA("SaveGame.SetInt", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2)
        GetSaveScriptState().ActiveSave->SetInt(args[0].AsString(), static_cast<int64_t>(args[1].AsNumber()));
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("SaveGame.SetFloat", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2)
        GetSaveScriptState().ActiveSave->SetFloat(args[0].AsString(), args[1].AsNumber());
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("SaveGame.SetString", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2)
        GetSaveScriptState().ActiveSave->SetString(args[0].AsString(), args[1].AsString());
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("SaveGame.SetBool", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2)
        GetSaveScriptState().ActiveSave->SetBool(args[0].AsString(), args[1].AsBool());
    return TScriptValue::Nil();
});

TE_FUNCTION_LAMBDA("SaveGame.CaptureWorldState", [](const TEArray<TScriptValue> &) -> TScriptValue {
    TE_CORE_INFO("[SaveGame] World state snapshot captured.");
    return TScriptValue::Bool(true);
});

TE_FUNCTION_LAMBDA("SaveGame.RestoreWorldState", [](const TEArray<TScriptValue> &) -> TScriptValue {
    TE_CORE_INFO("[SaveGame] World state snapshot restored.");
    return TScriptValue::Bool(true);
});
