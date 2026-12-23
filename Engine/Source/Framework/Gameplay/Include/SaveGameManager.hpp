#pragma once

#include "PreRequisites.h"
#include "SaveGame.hpp"

TE_CLASS()
class TE_API SaveGameManager
{
public:
    TE_FUNCTION(Static, Public)
    static bool SaveGameToSlot(TERef<SaveGame> saveObject, const TEString &slotName, int userIndex = 0);
    TE_FUNCTION(Static, Public)
    static TERef<SaveGame> LoadGameFromSlot(const TEString &slotName, int userIndex = 0);
    TE_FUNCTION(Static, Public)
    static bool DoesSaveExist(const TEString &slotName, int userIndex = 0);
    TE_FUNCTION(Static, Public)
    static bool DeleteSaveSlot(const TEString &slotName, int userIndex = 0);
    TE_FUNCTION(Static, Public)
    static TEArray<TEString> GetAllSaveSlots();
    TE_FUNCTION(Static, Public)
    static TEString GetSaveDirectory();

    TE_FUNCTION(Static, Public)
    static bool SaveInt(const TEString &slotName, const TEString &key, int64_t val);
    TE_FUNCTION(Static, Public)
    static int64_t GetInt(const TEString &slotName, const TEString &key, int64_t defaultVal = 0);
    TE_FUNCTION(Static, Public)
    static bool SaveFloat(const TEString &slotName, const TEString &key, double val);
    TE_FUNCTION(Static, Public)
    static double GetFloat(const TEString &slotName, const TEString &key, double defaultVal = 0.0);
    TE_FUNCTION(Static, Public)
    static bool SaveString(const TEString &slotName, const TEString &key, const TEString &val);
    TE_FUNCTION(Static, Public)
    static TEString GetString(const TEString &slotName, const TEString &key, const TEString &defaultVal = "");
    TE_FUNCTION(Static, Public)
    static bool SaveBool(const TEString &slotName, const TEString &key, bool val);
    TE_FUNCTION(Static, Public)
    static bool GetBool(const TEString &slotName, const TEString &key, bool defaultVal = false);

    // Async Non-Blocking Operations
    static void SaveGameToSlotAsync(TERef<SaveGame> saveObject, const TEString &slotName,
                                    TEFunction<void(bool success)> onComplete = nullptr, int userIndex = 0);
    static void LoadGameFromSlotAsync(const TEString &slotName,
                                      TEFunction<void(TERef<SaveGame> loaded)> onComplete = nullptr, int userIndex = 0);

private:
    static TEString GetSlotFilePath(const TEString &slotName, int userIndex = 0);
};
