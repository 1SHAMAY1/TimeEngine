#pragma once

#include "DataAsset.hpp"
#include "Core/DialogueTypes.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "Reflection/TEReflection.hpp"
#include <cstdint>

TE_CLASS()
class DialogueAsset : public DataAsset
{
public:
    GENERATED_BODY(DialogueAsset)

    DialogueAsset() = default;
    ~DialogueAsset() override = default;

    // ── Asset Interface ─────────────────────────────────────────────────
    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    const TEString &GetType() const override
    {
        static TEString s_Type = "Dialogue";
        return s_Type;
    }

    const TEString &GetName() const override { return DialogueName; }
    void SetName(const TEString &name) { DialogueName = name; }

    const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc =
            "Dialogue Asset: Lightweight multi-author FSM dialogue with branching, input mapping, and TScript hooks.";
        return s_Desc;
    }

    TERef<Asset> Clone() const override
    {
        TERef<DialogueAsset> clone = CreateRef<DialogueAsset>();
        clone->DeserializeFromText(SerializeToText());
        return clone;
    }

    bool LoadFromFile(const TEString &path) override { return LoadFromPath(path); }
    bool SaveToFile(const TEString &path) override { return SaveToPath(path); }

    // ── Reflected Properties (Auto-drawn by DataAssetEditor) ────────────
    TE_PROPERTY(DisplayName = "Dialogue Name", Category = "Dialogue")
    TEString DialogueName = "Untitled Dialogue";

    TE_PROPERTY(DisplayName = "Entry State ID", Category = "Dialogue")
    uint64_t EntryStateID = 0;

    TE_PROPERTY(DisplayName = "Authors", Category = "Dialogue")
    TEArray<DialogueAuthor> Authors;

    TE_PROPERTY(DisplayName = "States", Category = "Dialogue")
    TEArray<DialogueState> States;

    // ── Authors ─────────────────────────────────────────────────────────
    DialogueAuthor &AddAuthor(const TEString &displayName, const TEString &tag = "");
    bool RemoveAuthor(uint64_t authorID);
    DialogueAuthor *FindAuthor(uint64_t authorID);
    const DialogueAuthor *FindAuthor(uint64_t authorID) const;

    // ── States ──────────────────────────────────────────────────────────
    DialogueState &AddState(uint64_t authorID, const TEString &text);
    bool RemoveState(uint64_t stateID);
    DialogueState *FindState(uint64_t stateID);
    const DialogueState *FindState(uint64_t stateID) const;

    // ── Asset-Specific TE_FUNCTION API (callable from TScript & C++) ────
    TE_FUNCTION(Category = "Dialogue|Lifecycle")
    bool Execute(uint64_t startStateID = 0);

    TE_FUNCTION(Category = "Dialogue|Lifecycle")
    void Stop();

    TE_FUNCTION(Category = "Dialogue|Lifecycle")
    bool Restart();

    TE_FUNCTION(Category = "Dialogue|Flow")
    bool Advance();

    TE_FUNCTION(Category = "Dialogue|Flow")
    bool SelectBranch(uint64_t branchID);

    TE_FUNCTION(Category = "Dialogue|Input")
    bool HandleInput(const TEString &inputAction);

    TE_FUNCTION(Category = "Dialogue|Query")
    uint64_t GetCurrentStateID() const;

    TE_FUNCTION(Category = "Dialogue|Query")
    EDialogueLifecycleState GetLifecycleState() const;

    TE_FUNCTION(Category = "Dialogue|Query")
    bool IsRunning() const;

    TE_FUNCTION(Category = "Dialogue|Comms")
    void SendAssetMessage(const TEString &message, const TEString &payload = "");

    // ── Serialization (TimeEngine Key-Value + '|' Pipe Format) ──────────
    TEString SerializeToText() const;
    bool DeserializeFromText(const TEString &text);

    bool SaveToPath(const TEString &path) const;
    bool LoadFromPath(const TEString &path);

    TEFunction<void(uint64_t stateID)> OnStateEntered;
    TEFunction<void(uint64_t stateID)> OnStateExited;
    TEFunction<void(uint64_t branchID, const TEString &label)> OnBranchSelected;
    TEFunction<void()> OnFinished;
    TEFunction<void()> OnStopped;
    TEFunction<void(const TEString &message, const TEString &payload)> OnAssetMessage;

private:
    void TransitionToState(uint64_t nextStateID);

    static TEString EscapeField(const TEString &value);
    static TEString UnescapeField(const TEString &value);
    static TEArray<TEString> SplitPipe(const TEString &line);

    AssetHandle m_Handle = 0;
    uint64_t m_NextAuthorID = 1;
    uint64_t m_NextStateID = 1;
    uint64_t m_NextBranchID = 1;

    uint64_t m_StartStateID = 0;
    uint64_t m_CurrentStateID = 0;
    EDialogueLifecycleState m_LifecycleState = EDialogueLifecycleState::Idle;
};
