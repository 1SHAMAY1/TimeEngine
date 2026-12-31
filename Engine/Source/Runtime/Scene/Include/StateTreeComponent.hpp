#pragma once

#include "AI/StateTreeEvaluator.hpp"
#include "StateTreeAsset.hpp"
#include "ComponentRegistry.hpp"

TE_CLASS(Component, DisplayName = "State Tree Component", Category = "AI", IconKey = "Assets/Gameplay/StateTreeIcon")
class TE_API StateTreeComponent
{
public:
    GENERATED_BODY(StateTreeComponent)

    TE_PROPERTY()
    AssetHandle StateTreeAssetHandle = 0;

    TE_PROPERTY()
    TEVector2 TargetPosition = {0.0f, 0.0f};

    TE_PROPERTY()
    uint64_t TargetEntityID = 0;

    StateTreeComponent() = default;
    ~StateTreeComponent() = default;

    void OnAttach(EntityManager *em, EntityID ownerID);
    void Tick(float deltaTime, EntityManager *em = nullptr, EntityID ownerID = NullEntity);

    void SetStateTree(TERef<StateTreeGraph> graph);
    void SetTargetPosition(const TEVector2 &pos) { TargetPosition = pos; }
    void SetTargetEntity(uint64_t id) { TargetEntityID = id; }

    const TEString &GetActiveStateName() const;
    uint64_t GetActiveNodeID() const { return m_Evaluator.GetActiveNodeID(); }
    const TEArray<TEString> &GetStateHistory() const { return m_Evaluator.GetHistory(); }

    StateTreeEvaluator &GetEvaluator() { return m_Evaluator; }
    const StateTreeEvaluator &GetEvaluator() const { return m_Evaluator; }

private:
    StateTreeEvaluator m_Evaluator;
    mutable TEString m_CachedActiveStateName;
};

