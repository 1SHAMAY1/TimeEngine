#pragma once

#include "Core/DialogueAsset.hpp"
#include "Core/DialogueTypes.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEString.hpp"
#include "GameplayUtils.hpp"
#include <cstdint>

class TE_API DialogueFSMRunner
{
public:
    DialogueFSMRunner() = default;
    ~DialogueFSMRunner() = default;

    // ── Lifecycle Controls ──────────────────────────────────────────────
    bool Execute(TERef<DialogueAsset> asset, uint64_t startStateID = 0);
    void Stop();
    bool Restart();

    // ── Stepping & Branching ────────────────────────────────────────────
    bool Advance();
    bool SelectBranch(uint64_t branchID);
    bool HandleInput(const TEString &inputAction);

    // ── Queries ─────────────────────────────────────────────────────────
    EDialogueLifecycleState GetLifecycleState() const { return m_LifecycleState; }
    bool IsRunning() const { return m_LifecycleState == EDialogueLifecycleState::Running; }
    uint64_t GetCurrentStateID() const { return m_CurrentStateID; }
    const DialogueState *GetCurrentState() const;
    const DialogueAuthor *GetCurrentAuthor() const;
    TEArray<DialogueBranch> GetAvailableBranches() const;
    TERef<DialogueAsset> GetAsset() const { return m_Asset; }

    // ── Asset-Only Communication & Lifecycle Hooks ──────────────────────
    void SendAssetMessage(const TEString &message, const TEString &payload = "");

    TEFunction<void(uint64_t stateID)> OnStateEntered;
    TEFunction<void(uint64_t stateID)> OnStateExited;
    TEFunction<void(uint64_t branchID, const TEString &label)> OnBranchSelected;
    TEFunction<void()> OnFinished;
    TEFunction<void()> OnStopped;
    TEFunction<void(const TEString &message, const TEString &payload)> OnAssetMessage;

private:
    void TransitionToState(uint64_t nextStateID);

    TERef<DialogueAsset> m_Asset;
    uint64_t m_StartStateID = 0;
    uint64_t m_CurrentStateID = 0;
    EDialogueLifecycleState m_LifecycleState = EDialogueLifecycleState::Idle;
};
