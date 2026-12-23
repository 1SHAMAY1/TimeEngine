#pragma once
#include "PreRequisites.h"
#include "Asset.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MathUtils.hpp"

enum class AnimParamType
{
    Bool = 0,
    Int = 1,
    Float = 2,
    Trigger = 3,
    String = 4
};

struct AnimParameter
{
    TEString Name;
    AnimParamType Type = AnimParamType::Float;
    float FloatVal = 0.0f;
    int IntVal = 0;
    bool BoolVal = false;
    bool TriggerVal = false;
    TEString StringVal;
};

enum class AnimTransitionConditionOp
{
    Equal = 0,
    NotEqual = 1,
    Greater = 2,
    Less = 3,
    GreaterEqual = 4,
    LessEqual = 5,
    TriggerSet = 6
};

struct AnimTransitionCondition
{
    TEString ParameterName;
    AnimTransitionConditionOp Op = AnimTransitionConditionOp::Equal;
    float ThresholdFloat = 0.0f;
    int ThresholdInt = 0;
    bool ThresholdBool = false;

    bool Evaluate(const TEMap<TEString, AnimParameter> &blackboard) const
    {
        const AnimParameter *param = blackboard.Find(ParameterName);
        if (!param)
            return false;

        switch (param->Type)
        {
        case AnimParamType::Bool:
            if (Op == AnimTransitionConditionOp::Equal)
                return param->BoolVal == ThresholdBool;
            if (Op == AnimTransitionConditionOp::NotEqual)
                return param->BoolVal != ThresholdBool;
            return false;

        case AnimParamType::Int:
            if (Op == AnimTransitionConditionOp::Equal)
                return param->IntVal == ThresholdInt;
            if (Op == AnimTransitionConditionOp::NotEqual)
                return param->IntVal != ThresholdInt;
            if (Op == AnimTransitionConditionOp::Greater)
                return param->IntVal > ThresholdInt;
            if (Op == AnimTransitionConditionOp::Less)
                return param->IntVal < ThresholdInt;
            if (Op == AnimTransitionConditionOp::GreaterEqual)
                return param->IntVal >= ThresholdInt;
            if (Op == AnimTransitionConditionOp::LessEqual)
                return param->IntVal <= ThresholdInt;
            return false;

        case AnimParamType::Float:
            if (Op == AnimTransitionConditionOp::Equal)
                return Abs(param->FloatVal - ThresholdFloat) < 0.0001f;
            if (Op == AnimTransitionConditionOp::NotEqual)
                return Abs(param->FloatVal - ThresholdFloat) >= 0.0001f;
            if (Op == AnimTransitionConditionOp::Greater)
                return param->FloatVal > ThresholdFloat;
            if (Op == AnimTransitionConditionOp::Less)
                return param->FloatVal < ThresholdFloat;
            if (Op == AnimTransitionConditionOp::GreaterEqual)
                return param->FloatVal >= ThresholdFloat;
            if (Op == AnimTransitionConditionOp::LessEqual)
                return param->FloatVal <= ThresholdFloat;
            return false;

        case AnimParamType::Trigger:
            if (Op == AnimTransitionConditionOp::TriggerSet)
                return param->TriggerVal;
            return false;

        case AnimParamType::String:
            return false;
        }
        return false;
    }
};

struct AnimStateTransition
{
    TEString SourceState;
    TEString TargetState;
    float TransitionDuration = 0.0f; // Crossfade/blend time
    bool HasExitTime = false;
    float ExitTime = 1.0f; // Normalized time (0.0 - 1.0)
    TEArray<AnimTransitionCondition> Conditions;

    bool EvaluateConditions(const TEMap<TEString, AnimParameter> &blackboard) const
    {
        if (Conditions.IsEmpty())
            return true;
        for (size_t i = 0; i < Conditions.Size(); ++i)
        {
            if (!Conditions[i].Evaluate(blackboard))
                return false;
        }
        return true;
    }
};

struct AnimStateNode
{
    TEString Name;
    TEString AnimationAssetPath; // FlipBook or Skeletal Animation path
    AssetHandle AnimationHandle = 0;
    float PlaybackSpeed = 1.0f;
    bool Loop = true;
    TEVector2 GraphPosition = {0.0f, 0.0f}; // Position in visual graph editor
};

TE_CLASS()
class TE_API AnimationStateMachine : public Asset
{
public:
    GENERATED_BODY(AnimationStateMachine)

    AnimationStateMachine() = default;
    AnimationStateMachine(const TEString &name) : m_Name(name) {}
    virtual ~AnimationStateMachine() override = default;

    // Asset Interface Overrides
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return s_AssetType; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }
    virtual TEString GetDefaultExtension() const override { return ".teanimstate"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Gameplay/AnimationStateMachineIcon.png";
    }

    void SetHandle(AssetHandle handle) { m_Handle = handle; }
    void SetName(const TEString &name) { m_Name = name; }

    const TEString &GetEntryState() const { return m_EntryState; }
    void SetEntryState(const TEString &entry) { m_EntryState = entry; }

    // State Node Management
    void AddState(const AnimStateNode &state)
    {
        if (!m_States.Find(state.Name))
            m_StateOrder.Add(state.Name);
        m_States[state.Name] = state;
    }
    void RemoveState(const TEString &name)
    {
        m_States.Remove(name);
        for (size_t i = 0; i < m_StateOrder.Num(); ++i)
        {
            if (m_StateOrder[i] == name)
            {
                m_StateOrder.RemoveAt(i);
                break;
            }
        }
    }
    const AnimStateNode *GetState(const TEString &name) const { return m_States.Find(name); }
    const TEMap<TEString, AnimStateNode> &GetAllStates() const { return m_States; }
    const TEArray<TEString> &GetStateOrder() const { return m_StateOrder; }

    TEString GetNextStateName(const TEString &currentState) const
    {
        if (m_StateOrder.IsEmpty())
            return currentState;
        for (size_t i = 0; i < m_StateOrder.Num(); ++i)
        {
            if (m_StateOrder[i] == currentState)
                return m_StateOrder[(i + 1) % m_StateOrder.Num()];
        }
        return m_StateOrder[0];
    }

    TEString GetPrevStateName(const TEString &currentState) const
    {
        if (m_StateOrder.IsEmpty())
            return currentState;
        for (size_t i = 0; i < m_StateOrder.Num(); ++i)
        {
            if (m_StateOrder[i] == currentState)
                return m_StateOrder[(i + m_StateOrder.Num() - 1) % m_StateOrder.Num()];
        }
        return m_StateOrder[0];
    }

    // Transition Management
    void AddTransition(const AnimStateTransition &trans) { m_Transitions.Add(trans); }
    const TEArray<AnimStateTransition> &GetTransitions() const { return m_Transitions; }

    // Parameters / Blackboard
    void SetFloat(const TEString &name, float val)
    {
        auto *p = m_Parameters.Find(name);
        if (p)
        {
            p->FloatVal = val;
            p->Type = AnimParamType::Float;
        }
        else
        {
            AnimParameter param;
            param.Name = name;
            param.Type = AnimParamType::Float;
            param.FloatVal = val;
            m_Parameters[name] = param;
        }
    }

    void SetInt(const TEString &name, int val)
    {
        auto *p = m_Parameters.Find(name);
        if (p)
        {
            p->IntVal = val;
            p->Type = AnimParamType::Int;
        }
        else
        {
            AnimParameter param;
            param.Name = name;
            param.Type = AnimParamType::Int;
            param.IntVal = val;
            m_Parameters[name] = param;
        }
    }

    void SetBool(const TEString &name, bool val)
    {
        auto *p = m_Parameters.Find(name);
        if (p)
        {
            p->BoolVal = val;
            p->Type = AnimParamType::Bool;
        }
        else
        {
            AnimParameter param;
            param.Name = name;
            param.Type = AnimParamType::Bool;
            param.BoolVal = val;
            m_Parameters[name] = param;
        }
    }

    void SetString(const TEString &name, const TEString &val)
    {
        auto *p = m_Parameters.Find(name);
        if (p)
        {
            p->StringVal = val;
            p->Type = AnimParamType::String;
        }
        else
        {
            AnimParameter param;
            param.Name = name;
            param.Type = AnimParamType::String;
            param.StringVal = val;
            m_Parameters[name] = param;
        }
    }

    float GetFloat(const TEString &name, float fallback = 0.0f) const
    {
        const auto *p = m_Parameters.Find(name);
        return (p && p->Type == AnimParamType::Float) ? p->FloatVal : fallback;
    }

    int GetInt(const TEString &name, int fallback = 0) const
    {
        const auto *p = m_Parameters.Find(name);
        return (p && p->Type == AnimParamType::Int) ? p->IntVal : fallback;
    }

    bool GetBool(const TEString &name, bool fallback = false) const
    {
        const auto *p = m_Parameters.Find(name);
        return (p && p->Type == AnimParamType::Bool) ? p->BoolVal : fallback;
    }

    TEString GetString(const TEString &name, const TEString &fallback = "") const
    {
        const auto *p = m_Parameters.Find(name);
        return (p && p->Type == AnimParamType::String) ? p->StringVal : fallback;
    }

    void SetTrigger(const TEString &name)
    {
        auto *p = m_Parameters.Find(name);
        if (p)
        {
            p->TriggerVal = true;
            p->Type = AnimParamType::Trigger;
        }
        else
        {
            AnimParameter param;
            param.Name = name;
            param.Type = AnimParamType::Trigger;
            param.TriggerVal = true;
            m_Parameters[name] = param;
        }
    }

    void ResetTrigger(const TEString &name)
    {
        auto *p = m_Parameters.Find(name);
        if (p && p->Type == AnimParamType::Trigger)
            p->TriggerVal = false;
    }

    const TEMap<TEString, AnimParameter> &GetParameters() const { return m_Parameters; }

    // Core Solver Step
    TEString EvaluateNextState(const TEString &currentState, float normalizedTime);

    bool SaveToFile(const TEString &filePath);
    bool LoadFromFile(const TEString &filePath);

protected:
    inline static const TEString s_AssetType = "AnimationStateMachine";
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewAnimationStateMachine";
    TEString m_Description = "Animation State Machine Asset";
    TEString m_EntryState = "Idle";
    TEArray<TEString> m_StateOrder;
    TEMap<TEString, AnimStateNode> m_States;
    TEArray<AnimStateTransition> m_Transitions;
    TEMap<TEString, AnimParameter> m_Parameters;
};
