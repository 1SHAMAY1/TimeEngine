#pragma once
#include "PreRequisites.h"
#include "TFunctionLibrary.hpp"
#include "AnimationStateMachine.hpp"
#include "AnimationStateMachine2D.hpp"
#include "FlipBookAnimation.hpp"
#include "EngineTypes/TEString.hpp"

using AnimNodeFactoryFunc = TEFunction<TERef<AnimStateNode>(const TEString &)>;

class TE_API AnimGraphFunctionLibrary : public TFunctionLibrary
{
public:
    inline static const TEString StaticClassName = "AnimGraphFunctionLibrary";

    // ── Node Registration & Reflection ────────────────────────────────────
    static void RegisterCustomNode(const TEString &nodeTypeName, AnimNodeFactoryFunc factory);
    static bool HasCustomNode(const TEString &nodeTypeName);
    static TERef<AnimStateNode> CreateNode(const TEString &nodeTypeName, const TEString &name);

    // ── Static Helper APIs for Script & Graph Execution ───────────────────
    static TERef<FlipBookAnimation> CreateFlipBook(const TEString &name, float fps = 12.0f);
    static void AddFlipBookFrame(TERef<FlipBookAnimation> flipBook, const TEString &texPath, float duration = 0.1f);

    static TERef<AnimationStateMachine2D> CreateStateMachine2D(const TEString &name, const TEString &entryState = "Idle");
    static void AddState(TERef<AnimationStateMachine2D> sm, const TEString &stateName, TERef<FlipBookAnimation> anim);
    static void AddTransition(TERef<AnimationStateMachine2D> sm, const TEString &source, const TEString &target,
                              const TEString &paramName, int conditionOp, float threshold);

    // ── Reflected Script Runtime APIs (Entity-Bound AnimationStateMachine2D) ──
    static void SetState(uint64_t entityId, const TEString &stateName);
    static TEString GetState(uint64_t entityId);
    static TEString NextState(uint64_t entityId);
    static TEString PrevState(uint64_t entityId);
    static int GetStateCount(uint64_t entityId);

    static void SetInt(uint64_t entityId, const TEString &paramName, int val);
    static int GetInt(uint64_t entityId, const TEString &paramName);
    static void SetFloat(uint64_t entityId, const TEString &paramName, float val);
    static float GetFloat(uint64_t entityId, const TEString &paramName);
    static void SetBool(uint64_t entityId, const TEString &paramName, bool val);
    static bool GetBool(uint64_t entityId, const TEString &paramName);
    static void SetString(uint64_t entityId, const TEString &paramName, const TEString &val);
    static TEString GetString(uint64_t entityId, const TEString &paramName);
    static void SetTrigger(uint64_t entityId, const TEString &paramName);

    static void Play(uint64_t entityId);
    static void Pause(uint64_t entityId);
    static void SetSpeed(uint64_t entityId, float speed);
    static int GetCurrentFrame(uint64_t entityId);
    static TEString GetCurrentSprite(uint64_t entityId);
};
