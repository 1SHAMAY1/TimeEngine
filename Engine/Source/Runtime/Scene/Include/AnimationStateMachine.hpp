#pragma once

#include "PreRequisites.h"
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
    float32 FloatVal = 0.0f;
    int32 IntVal = 0;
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
    float32 ThresholdFloat = 0.0f;
    int32 ThresholdInt = 0;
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
    float32 TransitionDuration = 0.0f; // Crossfade/blend time
    bool HasExitTime = false;
    float32 ExitTime = 1.0f; // Normalized time (0.0 - 1.0)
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
    AssetHandle AnimationHandle = NullAssetHandle;
    float32 PlaybackSpeed = 1.0f;
    bool Loop = true;
    TEVector2 GraphPosition = {0.0f, 0.0f}; // Position in visual graph editor
};

// Pure-data AnimationStateMachine asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API AnimationStateMachine
{
    GENERATED_BODY(AnimationStateMachine)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewAnimationStateMachine";
    TE_PROPERTY(DisplayName = "Entry State")
    TEString EntryState = "Idle";

    TEArray<TEString> StateOrder;
    TEMap<TEString, AnimStateNode> States;
    TEArray<AnimStateTransition> Transitions;
    TEMap<TEString, AnimParameter> Parameters;

    AnimationStateMachine() = default;
    explicit AnimationStateMachine(const TEString &name) : Name(name) {}

    const TEString &GetName() const { return Name; }
    void SetName(const TEString &name) { Name = name; }

    const TEString &GetEntryState() const { return EntryState; }
    void SetEntryState(const TEString &entry) { EntryState = entry; }

    void AddState(const AnimStateNode &state)
    {
        if (!States.Find(state.Name))
            StateOrder.Add(state.Name);
        States[state.Name] = state;
    }
    void RemoveState(const TEString &name)
    {
        States.Remove(name);
        for (size_t i = 0; i < StateOrder.Num(); ++i)
        {
            if (StateOrder[i] == name)
            {
                StateOrder.RemoveAt(i);
                break;
            }
        }
    }
    const AnimStateNode *GetState(const TEString &name) const { return States.Find(name); }
    const TEMap<TEString, AnimStateNode> &GetAllStates() const { return States; }
    const TEArray<TEString> &GetStateOrder() const { return StateOrder; }

    TEString GetNextStateName(const TEString &currentState) const
    {
        if (StateOrder.IsEmpty())
            return currentState;
        for (size_t i = 0; i < StateOrder.Num(); ++i)
        {
            if (StateOrder[i] == currentState)
                return StateOrder[(i + 1) % StateOrder.Num()];
        }
        return StateOrder[0];
    }

    TEString GetPrevStateName(const TEString &currentState) const
    {
        if (StateOrder.IsEmpty())
            return currentState;
        for (size_t i = 0; i < StateOrder.Num(); ++i)
        {
            if (StateOrder[i] == currentState)
                return StateOrder[(i + StateOrder.Num() - 1) % StateOrder.Num()];
        }
        return StateOrder[0];
    }

    void AddTransition(const AnimStateTransition &trans) { Transitions.Add(trans); }
    const TEArray<AnimStateTransition> &GetTransitions() const { return Transitions; }

    void SetFloat(const TEString &name, float32 val)
    {
        auto *p = Parameters.Find(name);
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
            Parameters[name] = param;
        }
    }

    void SetInt(const TEString &name, int32 val)
    {
        auto *p = Parameters.Find(name);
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
            Parameters[name] = param;
        }
    }

    void SetBool(const TEString &name, bool val)
    {
        auto *p = Parameters.Find(name);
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
            Parameters[name] = param;
        }
    }

    void SetString(const TEString &name, const TEString &val)
    {
        auto *p = Parameters.Find(name);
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
            Parameters[name] = param;
        }
    }

    float32 GetFloat(const TEString &name, float32 fallback = 0.0f) const
    {
        const auto *p = Parameters.Find(name);
        return (p && p->Type == AnimParamType::Float) ? p->FloatVal : fallback;
    }

    int32 GetInt(const TEString &name, int32 fallback = 0) const
    {
        const auto *p = Parameters.Find(name);
        return (p && p->Type == AnimParamType::Int) ? p->IntVal : fallback;
    }

    bool GetBool(const TEString &name, bool fallback = false) const
    {
        const auto *p = Parameters.Find(name);
        return (p && p->Type == AnimParamType::Bool) ? p->BoolVal : fallback;
    }

    TEString GetString(const TEString &name, const TEString &fallback = "") const
    {
        const auto *p = Parameters.Find(name);
        return (p && p->Type == AnimParamType::String) ? p->StringVal : fallback;
    }

    void SetTrigger(const TEString &name)
    {
        auto *p = Parameters.Find(name);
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
            Parameters[name] = param;
        }
    }

    void ResetTrigger(const TEString &name)
    {
        auto *p = Parameters.Find(name);
        if (p && p->Type == AnimParamType::Trigger)
            p->TriggerVal = false;
    }

    const TEMap<TEString, AnimParameter> &GetParameters() const { return Parameters; }

    TEString EvaluateNextState(const TEString &currentState, float32 normalizedTime);

    bool SaveToFile(const TEString &filePath) const { return SaveToFile(*this, filePath); }
    bool LoadFromFile(const TEString &filePath) { return LoadFromFile(*this, filePath); }

    static bool SaveToFile(const AnimationStateMachine &asset, const TEString &filePath);
    static bool LoadFromFile(AnimationStateMachine &outAsset, const TEString &filePath);
};
