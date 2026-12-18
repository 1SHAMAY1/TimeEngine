#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEFunction.hpp"

struct TE_API TEStateTransition
{
    uint64 FromStateID = 0;
    uint64 ToStateID = 0;
    float32 Duration = 0.0f;
    TEFunction<bool()> Condition;
};

struct TE_API TEStateNode
{
    uint64 ID = 0;
    TEString Name;
    TEFunction<void()> OnEnter;
    TEFunction<void(float32)> OnUpdate;
    TEFunction<void()> OnExit;
};

class TE_API TEStateMachine
{
public:
    TEStateMachine() = default;
    virtual ~TEStateMachine() = default;

    uint64 AddState(const TEString &name)
    {
        TEStateNode state;
        state.ID = m_NextStateID++;
        state.Name = name;
        m_States.Add(state);
        if (m_EntryStateID == 0)
        {
            m_EntryStateID = state.ID;
            m_CurrentStateID = state.ID;
        }
        return state.ID;
    }

    void AddTransition(uint64 fromId, uint64 toId, float32 duration = 0.0f, TEFunction<bool()> condition = nullptr)
    {
        TEStateTransition t;
        t.FromStateID = fromId;
        t.ToStateID = toId;
        t.Duration = duration;
        t.Condition = condition;
        m_Transitions.Add(t);
    }

    void SetEntryState(uint64 stateId)
    {
        m_EntryStateID = stateId;
        if (m_CurrentStateID == 0)
            m_CurrentStateID = stateId;
    }

    uint64 GetCurrentStateID() const { return m_CurrentStateID; }
    uint64 GetEntryStateID() const { return m_EntryStateID; }

    bool TransitionTo(uint64 targetStateId)
    {
        TEStateNode *nextState = FindState(targetStateId);
        if (!nextState)
            return false;

        TEStateNode *prevState = FindState(m_CurrentStateID);
        if (prevState && prevState->OnExit)
            prevState->OnExit();

        m_CurrentStateID = targetStateId;
        if (nextState->OnEnter)
            nextState->OnEnter();

        return true;
    }

    virtual void Update(float32 dt)
    {
        for (const auto &t : m_Transitions)
        {
            if (t.FromStateID == m_CurrentStateID && t.Condition && t.Condition())
            {
                TransitionTo(t.ToStateID);
                break;
            }
        }

        TEStateNode *cur = FindState(m_CurrentStateID);
        if (cur && cur->OnUpdate)
            cur->OnUpdate(dt);
    }

    TEStateNode *FindState(uint64 stateId)
    {
        for (auto &s : m_States)
        {
            if (s.ID == stateId)
                return &s;
        }
        return nullptr;
    }

    const TEArray<TEStateNode> &GetStates() const { return m_States; }
    const TEArray<TEStateTransition> &GetTransitions() const { return m_Transitions; }

    void Clear()
    {
        m_States.Clear();
        m_Transitions.Clear();
        m_CurrentStateID = 0;
        m_EntryStateID = 0;
        m_NextStateID = 1;
    }

protected:
    uint64 m_NextStateID = 1;
    uint64 m_EntryStateID = 0;
    uint64 m_CurrentStateID = 0;
    TEArray<TEStateNode> m_States;
    TEArray<TEStateTransition> m_Transitions;
};
