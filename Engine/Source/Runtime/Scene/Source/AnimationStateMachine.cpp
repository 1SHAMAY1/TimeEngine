#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

TE_REGISTER_ASSET(AnimationStateMachine);

TEString AnimationStateMachine::EvaluateNextState(const TEString &currentState, float normalizedTime)
{
    for (size_t i = 0; i < m_Transitions.Size(); ++i)
    {
        const auto &trans = m_Transitions[i];
        if (trans.SourceState == currentState || trans.SourceState == "AnyState" || trans.SourceState == "*")
        {
            if (trans.HasExitTime && normalizedTime < trans.ExitTime)
                continue;

            if (trans.EvaluateConditions(m_Parameters))
            {
                // Reset consumed triggers
                for (size_t c = 0; c < trans.Conditions.Size(); ++c)
                {
                    if (trans.Conditions[c].Op == AnimTransitionConditionOp::TriggerSet)
                    {
                        ResetTrigger(trans.Conditions[c].ParameterName);
                    }
                }
                return trans.TargetState;
            }
        }
    }
    return currentState;
}

bool AnimationStateMachine::SaveToFile(const TEString &filePath)
{
    TEString json = "{\n";
    json += "  \"AnimationStateMachine\": {\n";
    json += "    \"Name\": \"" + m_Name + "\",\n";
    json += "    \"EntryState\": \"" + m_EntryState + "\"\n";
    json += "  }\n";
    json += "}\n";
    return TEFileSystem::WriteAllText(filePath, json);
}

bool AnimationStateMachine::LoadFromFile(const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;
    m_Name = filePath.GetStem();
    return true;
}
