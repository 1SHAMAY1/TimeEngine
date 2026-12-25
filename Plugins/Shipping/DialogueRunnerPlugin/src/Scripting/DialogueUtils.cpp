#include "Scripting/DialogueUtils.hpp"

TEMap<TEString, DialogueFSMRunner *> &DialogueUtils::GetRegistry()
{
    static TEMap<TEString, DialogueFSMRunner *> s_Registry;
    return s_Registry;
}

TEArray<TEFunction<void(const TEString &channel, const TEString &payload)>> &DialogueUtils::GetListeners()
{
    static TEArray<TEFunction<void(const TEString &channel, const TEString &payload)>> s_Listeners;
    return s_Listeners;
}

void DialogueUtils::RegisterActiveDialogue(const TEString &dialogueID, DialogueFSMRunner *runner)
{
    if (dialogueID.IsEmpty() || !runner)
        return;
    GetRegistry()[dialogueID] = runner;
}

void DialogueUtils::UnregisterActiveDialogue(const TEString &dialogueID) { GetRegistry().Remove(dialogueID); }

void DialogueUtils::ClearRegistry()
{
    GetRegistry().Clear();
    GetListeners().Clear();
}

bool DialogueUtils::SendDialogueMessage(const TEString &targetDialogueID, const TEString &message,
                                        const TEString &payload)
{
    TEMap<TEString, DialogueFSMRunner *> &reg = GetRegistry();
    if (!reg.Contains(targetDialogueID))
        return false;
    DialogueFSMRunner *target = reg[targetDialogueID];
    if (!target)
        return false;
    target->SendAssetMessage(message, payload);
    return true;
}

void DialogueUtils::BroadcastDialogueEvent(const TEString &channel, const TEString &payload)
{
    TEArray<TEFunction<void(const TEString &channel, const TEString &payload)>> &listeners = GetListeners();
    for (size_t i = 0; i < listeners.Size(); ++i)
    {
        if (listeners[i])
            listeners[i](channel, payload);
    }
}

void DialogueUtils::AddGlobalEventListener(
    TEFunction<void(const TEString &channel, const TEString &payload)> listener)
{
    if (listener)
        GetListeners().Add(listener);
}

bool DialogueUtils::IsAnyDialogueRunning()
{
    TEMap<TEString, DialogueFSMRunner *> &reg = GetRegistry();
    for (auto it = reg.begin(); it != reg.end(); ++it)
    {
        if (it->second && it->second->IsRunning())
            return true;
    }
    return false;
}

TEArray<TEString> DialogueUtils::GetActiveDialogueIDs()
{
    TEArray<TEString> ids;
    TEMap<TEString, DialogueFSMRunner *> &reg = GetRegistry();
    for (auto it = reg.begin(); it != reg.end(); ++it)
    {
        ids.Add(it->first);
    }
    return ids;
}
