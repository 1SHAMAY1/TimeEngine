#pragma once

#include "Core/DialogueAsset.hpp"
#include "Core/DialogueFSMRunner.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "Reflection/TEReflection.hpp"

// Global TE_FUNCTION utility library for DialogueRunnerPlugin:
// cross-dialogue communication, active registry, and global helpers.
TE_CLASS()
class TE_API DialogueUtils
{
public:
    GENERATED_BODY(DialogueUtils)

    TE_FUNCTION(Category = "Dialogue|Global")
    static void RegisterActiveDialogue(const TEString &dialogueID, DialogueFSMRunner *runner);

    TE_FUNCTION(Category = "Dialogue|Global")
    static void UnregisterActiveDialogue(const TEString &dialogueID);

    TE_FUNCTION(Category = "Dialogue|Global")
    static void ClearRegistry();

    TE_FUNCTION(Category = "Dialogue|Comms")
    static bool SendDialogueMessage(const TEString &targetDialogueID, const TEString &message,
                                    const TEString &payload = "");

    TE_FUNCTION(Category = "Dialogue|Comms")
    static void BroadcastDialogueEvent(const TEString &channel, const TEString &payload = "");

    static void AddGlobalEventListener(TEFunction<void(const TEString &channel, const TEString &payload)> listener);

    TE_FUNCTION(Category = "Dialogue|Query")
    static bool IsAnyDialogueRunning();

    TE_FUNCTION(Category = "Dialogue|Query")
    static TEArray<TEString> GetActiveDialogueIDs();

private:
    static TEMap<TEString, DialogueFSMRunner *> &GetRegistry();
    static TEArray<TEFunction<void(const TEString &channel, const TEString &payload)>> &GetListeners();
};
