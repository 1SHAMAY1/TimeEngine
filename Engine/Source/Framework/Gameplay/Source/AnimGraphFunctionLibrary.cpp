#include "PreRequisites.h"
#include "AnimGraphFunctionLibrary.hpp"
#include "AnimationStateMachine2DComponent.hpp"
#include "SceneManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

static TEMap<TEString, AnimNodeFactoryFunc> s_NodeRegistry;

void AnimGraphFunctionLibrary::RegisterCustomNode(const TEString &nodeTypeName, AnimNodeFactoryFunc factory)
{
    s_NodeRegistry[nodeTypeName] = factory;
}

bool AnimGraphFunctionLibrary::HasCustomNode(const TEString &nodeTypeName)
{
    return s_NodeRegistry.Find(nodeTypeName) != nullptr;
}

TERef<AnimStateNode> AnimGraphFunctionLibrary::CreateNode(const TEString &nodeTypeName, const TEString &name)
{
    auto *factory = s_NodeRegistry.Find(nodeTypeName);
    if (factory && *factory)
    {
        return (*factory)(name);
    }
    auto node = CreateRef<AnimStateNode>();
    node->Name = name;
    return node;
}

TERef<FlipBookAnimation> AnimGraphFunctionLibrary::CreateFlipBook(const TEString &name, float fps)
{
    auto fb = CreateRef<FlipBookAnimation>(name);
    fb->SetFramesPerSecond(fps);
    return fb;
}

void AnimGraphFunctionLibrary::AddFlipBookFrame(TERef<FlipBookAnimation> flipBook, const TEString &texPath, float duration)
{
    if (flipBook)
    {
        FlipBookFrame frame;
        frame.TexturePath = texPath;
        frame.Duration = duration;
        flipBook->AddFrame(frame);
    }
}

TERef<AnimationStateMachine2D> AnimGraphFunctionLibrary::CreateStateMachine2D(const TEString &name, const TEString &entryState)
{
    auto sm = CreateRef<AnimationStateMachine2D>(name);
    sm->SetEntryState(entryState);
    return sm;
}

void AnimGraphFunctionLibrary::AddState(TERef<AnimationStateMachine2D> sm, const TEString &stateName, TERef<FlipBookAnimation> anim)
{
    if (sm)
    {
        AnimStateNode node;
        node.Name = stateName;
        sm->AddState(node);
        sm->SetStateFlipBook(stateName, anim);
    }
}

void AnimGraphFunctionLibrary::AddTransition(TERef<AnimationStateMachine2D> sm, const TEString &source, const TEString &target,
                                             const TEString &paramName, int conditionOp, float threshold)
{
    if (sm)
    {
        AnimStateTransition trans;
        trans.SourceState = source;
        trans.TargetState = target;

        AnimTransitionCondition cond;
        cond.ParameterName = paramName;
        cond.Op = static_cast<AnimTransitionConditionOp>(conditionOp);
        cond.ThresholdFloat = threshold;
        trans.Conditions.Add(cond);

        sm->AddTransition(trans);
    }
}

static AnimationStateMachine2DComponent *FindAnimComponent(uint64_t entityId)
{
    auto scene = SceneManager::Get().GetActiveScene();
    if (!scene)
        return nullptr;
    Entity entity(static_cast<EntityID>(entityId));
    if (!scene->GetEntityManager().HasComponent<AnimationStateMachine2DComponent>(entity))
        return nullptr;
    return scene->GetEntityManager().GetComponent<AnimationStateMachine2DComponent>(entity);
}

void AnimGraphFunctionLibrary::SetState(uint64_t entityId, const TEString &stateName)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        comp->CurrentState = stateName;
        comp->SetCurrentTime(0.0f);
        comp->SetCurrentFrame(0);
    }
}

TEString AnimGraphFunctionLibrary::GetState(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
        return comp->CurrentState;
    return "";
}

TEString AnimGraphFunctionLibrary::NextState(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        auto sm = comp->GetStateMachine();
        if (sm)
        {
            comp->CurrentState = sm->GetNextStateName(comp->CurrentState);
            comp->SetCurrentTime(0.0f);
            comp->SetCurrentFrame(0);
        }
        return comp->CurrentState;
    }
    return "";
}

TEString AnimGraphFunctionLibrary::PrevState(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        auto sm = comp->GetStateMachine();
        if (sm)
        {
            comp->CurrentState = sm->GetPrevStateName(comp->CurrentState);
            comp->SetCurrentTime(0.0f);
            comp->SetCurrentFrame(0);
        }
        return comp->CurrentState;
    }
    return "";
}

int AnimGraphFunctionLibrary::GetStateCount(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        auto sm = comp->GetStateMachine();
        if (sm)
            return static_cast<int>(sm->GetAllStates().Num());
    }
    return 0;
}

void AnimGraphFunctionLibrary::SetInt(uint64_t entityId, const TEString &paramName, int val)
{
    if (auto *comp = FindAnimComponent(entityId))
        comp->SetInt(paramName, val);
}

int AnimGraphFunctionLibrary::GetInt(uint64_t entityId, const TEString &paramName)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        if (auto sm = comp->GetStateMachine())
            return sm->GetInt(paramName);
    }
    return 0;
}

void AnimGraphFunctionLibrary::SetFloat(uint64_t entityId, const TEString &paramName, float val)
{
    if (auto *comp = FindAnimComponent(entityId))
        comp->SetFloat(paramName, val);
}

float AnimGraphFunctionLibrary::GetFloat(uint64_t entityId, const TEString &paramName)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        if (auto sm = comp->GetStateMachine())
            return sm->GetFloat(paramName);
    }
    return 0.0f;
}

void AnimGraphFunctionLibrary::SetBool(uint64_t entityId, const TEString &paramName, bool val)
{
    if (auto *comp = FindAnimComponent(entityId))
        comp->SetBool(paramName, val);
}

bool AnimGraphFunctionLibrary::GetBool(uint64_t entityId, const TEString &paramName)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        if (auto sm = comp->GetStateMachine())
            return sm->GetBool(paramName);
    }
    return false;
}

void AnimGraphFunctionLibrary::SetString(uint64_t entityId, const TEString &paramName, const TEString &val)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        if (auto sm = comp->GetStateMachine())
            sm->SetString(paramName, val);
    }
}

TEString AnimGraphFunctionLibrary::GetString(uint64_t entityId, const TEString &paramName)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        if (auto sm = comp->GetStateMachine())
            return sm->GetString(paramName);
    }
    return "";
}

void AnimGraphFunctionLibrary::SetTrigger(uint64_t entityId, const TEString &paramName)
{
    if (auto *comp = FindAnimComponent(entityId))
        comp->SetTrigger(paramName);
}

void AnimGraphFunctionLibrary::Play(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
        comp->AutoPlay = true;
}

void AnimGraphFunctionLibrary::Pause(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
        comp->AutoPlay = false;
}

void AnimGraphFunctionLibrary::SetSpeed(uint64_t entityId, float speed)
{
    if (auto *comp = FindAnimComponent(entityId))
        comp->PlaybackSpeed = speed;
}

int AnimGraphFunctionLibrary::GetCurrentFrame(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        if (auto sm = comp->GetStateMachine())
        {
            if (auto fb = sm->GetStateFlipBook(comp->CurrentState))
            {
                int idx = fb->GetFrameIndexAtTime(comp->GetCurrentTime());
                if (idx >= 0)
                    return idx;
            }
        }
        return static_cast<int>(comp->GetCurrentFrame());
    }
    return 0;
}

TEString AnimGraphFunctionLibrary::GetCurrentSprite(uint64_t entityId)
{
    if (auto *comp = FindAnimComponent(entityId))
    {
        if (auto sm = comp->GetStateMachine())
        {
            return sm->GetCurrentSprite(comp->CurrentState, comp->GetCurrentTime());
        }
    }
    return "";
}

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
TE_FUNCTION("AnimGraph.HasCustomNode", &AnimGraphFunctionLibrary::HasCustomNode)
TE_FUNCTION("Anim.SetState", &AnimGraphFunctionLibrary::SetState)
TE_FUNCTION("Anim.GetState", &AnimGraphFunctionLibrary::GetState)
TE_FUNCTION("Anim.NextState", &AnimGraphFunctionLibrary::NextState)
TE_FUNCTION("Anim.PrevState", &AnimGraphFunctionLibrary::PrevState)
TE_FUNCTION("Anim.GetStateCount", &AnimGraphFunctionLibrary::GetStateCount)
TE_FUNCTION("Anim.SetInt", &AnimGraphFunctionLibrary::SetInt)
TE_FUNCTION("Anim.GetInt", &AnimGraphFunctionLibrary::GetInt)
TE_FUNCTION("Anim.SetFloat", &AnimGraphFunctionLibrary::SetFloat)
TE_FUNCTION("Anim.GetFloat", &AnimGraphFunctionLibrary::GetFloat)
TE_FUNCTION("Anim.SetBool", &AnimGraphFunctionLibrary::SetBool)
TE_FUNCTION("Anim.GetBool", &AnimGraphFunctionLibrary::GetBool)
TE_FUNCTION("Anim.SetString", &AnimGraphFunctionLibrary::SetString)
TE_FUNCTION("Anim.GetString", &AnimGraphFunctionLibrary::GetString)
TE_FUNCTION("Anim.SetTrigger", &AnimGraphFunctionLibrary::SetTrigger)
TE_FUNCTION("Anim.Play", &AnimGraphFunctionLibrary::Play)
TE_FUNCTION("Anim.Pause", &AnimGraphFunctionLibrary::Pause)
TE_FUNCTION("Anim.SetSpeed", &AnimGraphFunctionLibrary::SetSpeed)
TE_FUNCTION("Anim.GetCurrentFrame", &AnimGraphFunctionLibrary::GetCurrentFrame)
TE_FUNCTION("Anim.GetCurrentSprite", &AnimGraphFunctionLibrary::GetCurrentSprite)
