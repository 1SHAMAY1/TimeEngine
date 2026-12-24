#pragma once

#include "AI/StateTreeGraph.hpp"
#include "PreRequisites.h"
#include "Scene.hpp"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Reflection/TEReflection.hpp"

class TE_API StateTreeEvaluator
{
public:
    StateTreeEvaluator() = default;
    ~StateTreeEvaluator();

    void Initialize(TERef<StateTreeGraph> graph, Entity agent);
    void Tick(float dt);
    void Reset();

    uint64_t GetActiveNodeID() const { return m_ActiveNodeID; }
    TEString GetActiveStateName() const;
    bool IsInState(const TEString &name) const;

    const TEArray<TEString> &GetHistory() const { return m_History; }

    Entity GetAgent() const { return m_Agent; }
    TERef<StateTreeGraph> GetGraph() const { return m_Graph; }
    float GetTimeInState() const { return m_StateTime; }

    void TransitionToByName(const TEString &stateName);

    void SetBlackboardBool(const TEString &key, bool val) { m_BlackboardBools[key] = val; }
    bool GetBlackboardBool(const TEString &key, bool fallback = false) const;
    void SetBlackboardFloat(const TEString &key, float val) { m_BlackboardFloats[key] = val; }
    float GetBlackboardFloat(const TEString &key, float fallback = 0.0f) const;
    void SetBlackboardString(const TEString &key, const TEString &val) { m_BlackboardStrings[key] = val; }
    TEString GetBlackboardString(const TEString &key, const TEString &fallback = "") const;

    static StateTreeEvaluator *GetActiveScriptEvaluator();
    static void SetActiveScriptEvaluator(StateTreeEvaluator *eval);

private:
    TERef<StateTreeGraph> m_Graph = nullptr;
    Entity m_Agent;
    uint64_t m_ActiveNodeID = 0;
    TERef<StateNode> m_ActiveNode = nullptr;

    float m_StateTime = 0.0f;
    TEArray<TEString> m_History;

    TEMap<TEString, bool> m_BlackboardBools;
    TEMap<TEString, float> m_BlackboardFloats;
    TEMap<TEString, TEString> m_BlackboardStrings;

    void TransitionTo(uint64_t targetNodeId);
    void EvaluateTransitions();
    void TickActiveTasks(float dt);
};
