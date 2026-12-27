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
    TEString out;
    out += "AnimationStateMachine: " + (asset.Name.IsEmpty() ? filePath.GetStem() : asset.Name) + "\n";
    out += "EntryState: " + (asset.EntryState.IsEmpty() ? TEString("Idle") : asset.EntryState) + "\n";

    for (size_t i = 0; i < asset.StateOrder.Num(); ++i)
    {
        const AnimStateNode *node = asset.States.Find(asset.StateOrder[i]);
        if (!node)
            continue;
        out += "State: " + node->Name + "|" + node->AnimationAssetPath + "|" +
               TEString::FromFloat(node->PlaybackSpeed, 2) + "|" + (node->Loop ? "true" : "false") + "\n";
    }

    if (TEFileSystem::Exists(filePath))
    {
        TEString diskText = TEFileSystem::ReadAllText(filePath);
        int32 scriptPos = diskText.Find("---TSCRIPT---");
        if (scriptPos != -1)
        {
            out += diskText.Substr(TECast<size_t>(scriptPos));
        }
    }

    return TEFileSystem::WriteAllText(filePath, out);
}

bool AnimationStateMachine::LoadFromFile(AnimationStateMachine &outAsset, const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;

    TEString raw = TEFileSystem::ReadAllText(filePath);
    outAsset.Name = filePath.GetStem();
    outAsset.EntryState = "Idle";
    outAsset.StateOrder.Clear();
    outAsset.States.Clear();
    outAsset.Transitions.Clear();
    outAsset.Parameters.Clear();

    int32 scriptPos = raw.Find("---TSCRIPT---");
    TEString header = (scriptPos != -1) ? raw.Left(TECast<size_t>(scriptPos)) : raw;

    TEArray<TEString> lines = header.Split('\n');
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.IsEmpty() || line.StartsWith("//") || line.StartsWith("#"))
            continue;

        if (line.StartsWith("AnimationStateMachine:"))
        {
            TEString val = line.Mid(22).Trim();
            if (!val.IsEmpty())
                outAsset.Name = val;
        }
        else if (line.StartsWith("EntryState:"))
        {
            TEString val = line.Mid(11).Trim();
            if (!val.IsEmpty())
                outAsset.EntryState = val;
        }
        else if (line.StartsWith("DefaultState:"))
        {
            TEString val = line.Mid(13).Trim();
            if (!val.IsEmpty())
                outAsset.EntryState = val;
        }
        else if (line.StartsWith("State:"))
        {
            TEString body = line.Mid(6).Trim();
            TEArray<TEString> parts = body.Split('|');
            if (parts.Num() >= 1)
            {
                AnimStateNode node;
                node.Name = parts[0].Trim();
                if (parts.Num() >= 2)
                    node.AnimationAssetPath = parts[1].Trim();
                if (parts.Num() >= 3 && !parts[2].Trim().IsEmpty())
                    node.PlaybackSpeed = parts[2].Trim().ToFloat();
                if (parts.Num() >= 4)
                {
                    TEString loopStr = parts[3].Trim();
                    node.Loop = !(loopStr.Equals("false", ESearchCase::IgnoreCase) || loopStr == "0");
                }
                if (!node.Name.IsEmpty())
                    outAsset.AddState(node);
            }
        }
    }

    int32 varsPos = raw.Find("---VARIABLES---");
    if (varsPos != -1)
    {
        TEString varsSection = raw.Mid(TECast<size_t>(varsPos + 15));
        int32 layoutPos = varsSection.Find("---GRAPH_LAYOUT---");
        if (layoutPos != -1)
            varsSection = varsSection.Left(TECast<size_t>(layoutPos));

        TEArray<TEString> varLines = varsSection.Split('\n');
        for (size_t i = 0; i < varLines.Num(); ++i)
        {
            TEString line = varLines[i].Trim();
            if (!line.StartsWith("Var:"))
                continue;
            TEArray<TEString> parts = line.Mid(4).Trim().Split('|');
            if (parts.Num() < 3)
                continue;
            TEString vName = parts[0].Trim();
            TEString vType = parts[1].Trim();
            TEString vVal = parts[2].Trim();
            if (vName.IsEmpty())
                continue;

            if (vType.Equals("float", ESearchCase::IgnoreCase))
                outAsset.SetFloat(vName, vVal.ToFloat());
            else if (vType.Equals("int", ESearchCase::IgnoreCase))
                outAsset.SetInt(vName, vVal.ToInt());
            else if (vType.Equals("bool", ESearchCase::IgnoreCase))
                outAsset.SetBool(vName, vVal.Equals("true", ESearchCase::IgnoreCase) || vVal == "1");
            else if (vType.Equals("string", ESearchCase::IgnoreCase))
                outAsset.SetString(vName, vVal);
        }
    }

    if (!outAsset.StateOrder.IsEmpty() && !outAsset.GetState(outAsset.EntryState))
    {
        outAsset.EntryState = outAsset.StateOrder[0];
    }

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
