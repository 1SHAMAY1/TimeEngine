#pragma once
#include "ComponentRegistry.hpp"
#include "PlayerControllerBase.hpp"

TE_CLASS(Component, DisplayName = "2D Player Controller")
class TE_API PlayerController2D : public PlayerControllerBase
{
public:
    GENERATED_BODY(PlayerController2D)

    virtual void UpdateInput() override
    {
        if (!bInputEnabled || !MappingContext)
            return;
        if (GetControlledObject() && !GetControlledObject()->IsInputEnabled())
            return;

        TEArray<InputActionBinding> activeBindings;
        for (const auto &m : MappingContext->Mappings)
        {
            InputActionValue val = GetActionValue(m.Action.Name);
            bool triggered = (m.Action.ValueType == EInputActionValueType::Digital) ? val.GetDigital()
                                                                                    : (Abs(val.GetAxis1D()) > 0.0f);
            if (!triggered)
                continue;

            InputActionBinding binding;
            binding.actionName = m.Action.Name;
            binding.isTriggered = true;
            binding.axisValue = val.GetAxis1D();
            activeBindings.Add(binding);
        }

        if (!activeBindings.IsEmpty())
        {
            for (auto &script : m_Scripts)
            {
                script.DispatchInput(activeBindings);
                for (const auto &b : activeBindings)
                    script.DispatchAction(b.actionName, b.axisValue);
            }
        }
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_PRESET(PlayerController2D, "2D Player Controller", "Gameplay & Managers",
                   [](EntityID id, EntityManager *em) { em->AddComponent<PlayerController2D>(id); })
#endif
