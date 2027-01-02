#include "Core/DialogueFSMRunner.hpp"

bool DialogueFSMRunner::Execute(TERef<DialogueAsset> asset, uint64_t startStateID)
{
    if (!asset || asset->States.Size() == 0)
        return false;

    m_Asset = asset;
    m_StartStateID = startStateID != 0 ? startStateID : asset->EntryStateID;
    if (m_StartStateID == 0)
        m_StartStateID = asset->States[0].StateID;

    if (!m_Asset->FindState(m_StartStateID))
        return false;

    m_LifecycleState = EDialogueLifecycleState::Running;
    m_CurrentStateID = m_StartStateID;
    if (OnStateEntered)
        OnStateEntered(m_CurrentStateID);
    return true;
}

void DialogueFSMRunner::Stop()
{
    if (m_LifecycleState == EDialogueLifecycleState::Idle || m_LifecycleState == EDialogueLifecycleState::Stopped)
        return;

    if (m_CurrentStateID != 0 && OnStateExited)
        OnStateExited(m_CurrentStateID);

    m_LifecycleState = EDialogueLifecycleState::Stopped;
    m_CurrentStateID = 0;
    if (OnStopped)
        OnStopped();
}

bool DialogueFSMRunner::Restart()
{
    if (!m_Asset)
        return false;
    return Execute(m_Asset, m_StartStateID);
}

bool DialogueFSMRunner::Advance()
{
    if (!IsRunning())
        return false;

    const DialogueState *state = GetCurrentState();
    if (!state)
        return false;

    if (state->Branches.Size() == 1)
    {
        return SelectBranch(state->Branches[0].BranchID);
    }

    if (state->Branches.Size() == 0)
    {
        if (OnStateExited)
            OnStateExited(m_CurrentStateID);
        m_CurrentStateID = 0;
        m_LifecycleState = EDialogueLifecycleState::Finished;
        if (OnFinished)
            OnFinished();
        return true;
    }

    return false;
}

bool DialogueFSMRunner::SelectBranch(uint64_t branchID)
{
    if (!IsRunning())
        return false;

    const DialogueState *state = GetCurrentState();
    if (!state)
        return false;

    for (size_t i = 0; i < state->Branches.Size(); ++i)
    {
        const DialogueBranch &br = state->Branches[i];
        if (br.BranchID == branchID)
        {
            if (OnBranchSelected)
                OnBranchSelected(br.BranchID, br.Label);
            TransitionToState(br.TargetStateID);
            return true;
        }
    }
    return false;
}

bool DialogueFSMRunner::HandleInput(const TEString &inputAction)
{
    if (!IsRunning() || inputAction.IsEmpty())
        return false;

    const DialogueState *state = GetCurrentState();
    if (!state)
        return false;

    for (size_t i = 0; i < state->Branches.Size(); ++i)
    {
        const DialogueBranch &br = state->Branches[i];
        if (br.InputAction == inputAction)
        {
            if (OnBranchSelected)
                OnBranchSelected(br.BranchID, br.Label);
            TransitionToState(br.TargetStateID);
            return true;
        }
    }
    return false;
}

const DialogueState *DialogueFSMRunner::GetCurrentState() const
{
    if (!m_Asset || m_CurrentStateID == 0)
        return nullptr;
    return m_Asset->FindState(m_CurrentStateID);
}

const DialogueAuthor *DialogueFSMRunner::GetCurrentAuthor() const
{
    const DialogueState *state = GetCurrentState();
    if (!state || !m_Asset)
        return nullptr;
    return m_Asset->FindAuthor(state->AuthorID);
}

TEArray<DialogueBranch> DialogueFSMRunner::GetAvailableBranches() const
{
    const DialogueState *state = GetCurrentState();
    if (!state)
        return {};
    return state->Branches;
}

void DialogueFSMRunner::SendAssetMessage(const TEString &message, const TEString &payload)
{
    if (OnAssetMessage)
        OnAssetMessage(message, payload);
}

void DialogueFSMRunner::TransitionToState(uint64_t nextStateID)
{
    if (m_CurrentStateID != 0 && OnStateExited)
        OnStateExited(m_CurrentStateID);

    if (nextStateID == 0 || !m_Asset || !m_Asset->FindState(nextStateID))
    {
        m_CurrentStateID = 0;
        m_LifecycleState = EDialogueLifecycleState::Finished;
        if (OnFinished)
            OnFinished();
        return;
    }

    m_CurrentStateID = nextStateID;
    if (OnStateEntered)
        OnStateEntered(m_CurrentStateID);
}
