#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

TEString AnimationStateMachine::EvaluateNextState(const TEString &currentState, float32 normalizedTime)
{
    for (size_t i = 0; i < Transitions.Size(); ++i)
    {
        const auto &trans = Transitions[i];
        if (trans.SourceState == currentState || trans.SourceState == "AnyState" || trans.SourceState == "*")
        {
            if (trans.HasExitTime && normalizedTime < trans.ExitTime)
                continue;

            if (trans.EvaluateConditions(Parameters))
            {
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

bool AnimationStateMachine::SaveToFile(const AnimationStateMachine &asset, const TEString &filePath)
{
    TEString json = "{\n";
    json += "  \"AnimationStateMachine\": {\n";
    json += "    \"Name\": \"" + asset.Name + "\",\n";
    json += "    \"EntryState\": \"" + asset.EntryState + "\"\n";
    json += "  }\n";
    json += "}\n";
    return TEFileSystem::WriteAllText(filePath, json);
}

bool AnimationStateMachine::LoadFromFile(AnimationStateMachine &outAsset, const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;
    outAsset.Name = filePath.GetStem();
    return true;
}

static AssetTypeDescriptor MakeAnimationStateMachineAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "AnimationStateMachine";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AnimationStateMachine>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/AnimationStateMachineIcon.png";
    desc.DefaultHoverDescription = "Animation State Machine Asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<AnimationStateMachine>(h);
        if (!data)
            data = w.AddData<AnimationStateMachine>(h);
        return data && AnimationStateMachine::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<AnimationStateMachine>(h);
        return data && AnimationStateMachine::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<AnimationStateMachine>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<AnimationStateMachine>(dst);
        if (!dstData)
            dstData = w.AddData<AnimationStateMachine>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<AnimationStateMachine>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewAnimationStateMachine" : name;
        return true;
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(AnimationStateMachine, MakeAnimationStateMachineAssetDescriptor())
