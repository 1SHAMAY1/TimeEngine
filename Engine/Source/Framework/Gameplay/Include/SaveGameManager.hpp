#pragma once

#include "PreRequisites.h"
#include "SaveGame.hpp"

class TE_API SaveGameManager
{
public:
    static bool SaveGameToSlot(TERef<SaveGame> saveObject, const TEString &slotName, int userIndex = 0);
    static TERef<SaveGame> LoadGameFromSlot(const TEString &slotName, int userIndex = 0);
    static bool DoesSaveExist(const TEString &slotName, int userIndex = 0);
    static bool DeleteSaveSlot(const TEString &slotName, int userIndex = 0);
    static TEArray<TEString> GetAllSaveSlots();
    static TEString GetSaveDirectory();

    static bool SaveInt(const TEString &slotName, const TEString &key, int64_t val);
    static int64_t GetInt(const TEString &slotName, const TEString &key, int64_t defaultVal = 0);
    static bool SaveFloat(const TEString &slotName, const TEString &key, double val);
    static double GetFloat(const TEString &slotName, const TEString &key, double defaultVal = 0.0);
    static bool SaveString(const TEString &slotName, const TEString &key, const TEString &val);
    static TEString GetString(const TEString &slotName, const TEString &key, const TEString &defaultVal = "");
    static bool SaveBool(const TEString &slotName, const TEString &key, bool val);
    static bool GetBool(const TEString &slotName, const TEString &key, bool defaultVal = false);

    // Async Non-Blocking Operations
    static void SaveGameToSlotAsync(TERef<SaveGame> saveObject, const TEString &slotName,
                                   TEFunction<void(bool success)> onComplete = nullptr, int userIndex = 0);
    static void LoadGameFromSlotAsync(const TEString &slotName,
                                   TEFunction<void(TERef<SaveGame> loaded)> onComplete = nullptr, int userIndex = 0);

private:
    static TEString GetSlotFilePath(const TEString &slotName, int userIndex = 0);
};
