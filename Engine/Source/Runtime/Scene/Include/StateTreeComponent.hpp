#pragma once

#include "AI/StateTreeEvaluator.hpp"
#include "StateTreeAsset.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

TE_CLASS()
class TE_API StateTreeComponent : public TComponent
{
public:
    TE_PROPERTY()
    AssetHandle StateTreeAssetHandle = 0;

    TE_PROPERTY()
    TEVector2 TargetPosition = {0.0f, 0.0f};

    TE_PROPERTY()
    uint64_t TargetEntityID = 0;

    StateTreeComponent() = default;
    virtual ~StateTreeComponent() override = default;

    virtual void OnAttach() override;
    virtual void Tick(float deltaTime) override;

    void SetStateTree(TERef<StateTreeGraph> graph);
    void SetTargetPosition(const TEVector2 &pos) { TargetPosition = pos; }
    void SetTargetEntity(uint64_t id) { TargetEntityID = id; }

    const TEString &GetActiveStateName() const;
    uint64_t GetActiveNodeID() const { return m_Evaluator.GetActiveNodeID(); }
    const TEArray<TEString> &GetStateHistory() const { return m_Evaluator.GetHistory(); }

    StateTreeEvaluator &GetEvaluator() { return m_Evaluator; }
    const StateTreeEvaluator &GetEvaluator() const { return m_Evaluator; }

    inline static const TEString StaticClassName = "StateTreeComponent";
    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    StateTreeEvaluator m_Evaluator;
    TERef<StateTreeAsset> m_Asset = nullptr;
    mutable TEString m_CachedActiveStateName;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(StateTreeComponent, "State Tree Component")
TE_REGISTER_PROPERTY(StateTreeComponent, AssetHandle, StateTreeAssetHandle, "State Tree Asset")
TE_REGISTER_PRESET(StateTreePreset, "State Tree Component", "AI",
                  [](EntityID id, EntityManager *em) { em->AddComponent<StateTreeComponent>(id); })
#endif
