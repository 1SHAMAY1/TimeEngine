#pragma once
#include "ComponentRegistry.hpp"
#include "2DPlayer.hpp"
#include "KeyCodes.hpp"
#include "Input.hpp"
#include "InputRouting.hpp"
#include "InputMappingContext.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "2D Player Controller", Category = "Gameplay",
         IconKey = "Assets/Gameplay/PlayerControllerIcon")
class TE_API PlayerController2D
{
public:
    GENERATED_BODY(PlayerController2D)

    TERef<InputMappingContext> MappingContext;

    TE_PROPERTY()
    TEString MappingContextAssetPath;

    TE_PROPERTY()
    TEString ControllerAssetPath;

    TE_PROPERTY()
    bool bEnableLookAtCursor = false;

    TE_PROPERTY()
    float Deadzone = 0.15f;

    TE_PROPERTY()
    bool bInputEnabled = true;

    EntityID ControlledEntityID = NullEntity;

    void SetMappingContext(TERef<InputMappingContext> context) { MappingContext = context; }
    TERef<InputMappingContext> GetMappingContext() const { return MappingContext; }

    void Possess(EntityID targetEntityID) { ControlledEntityID = targetEntityID; }
    void Unpossess() { ControlledEntityID = NullEntity; }
    EntityID GetControlledEntityID() const { return ControlledEntityID; }

    void SetInputEnabled(bool enabled) { bInputEnabled = enabled; }
    bool IsInputEnabled() const { return bInputEnabled; }

    InputActionValue GetActionValue(const TEString &actionName) const
    {
        InputActionValue result;
        if (!MappingContext || !bInputEnabled)
            return result;

        for (const auto &m : MappingContext->Mappings)
        {
            if (m.Action.Name != actionName)
                continue;

            bool pressed = false;
            if (m.BindingType == EInputBindingType::Keyboard)
                pressed = Input::IsKeyPressed(static_cast<KeyCode>(m.Code));
            else if (m.BindingType == EInputBindingType::MouseButton)
                pressed = Input::IsMouseButtonPressed(static_cast<MouseCode>(m.Code));

            if (pressed)
            {
                if (m.Action.ValueType == EInputActionValueType::Digital)
                    result = InputActionValue(true);
                else
                {
                    float v = m.Modifier.ScaleNegate ? -m.Modifier.Multiplier : m.Modifier.Multiplier;
                    result = InputActionValue(v);
                }
            }
        }
        return result;
    }

    bool IsActionPressed(const TEString &actionName) const
    {
        if (!bInputEnabled)
            return false;
        return GetActionValue(actionName).GetDigital();
    }

    TEVector2 GetAxis2D(const TEString &xAction, const TEString &yAction) const
    {
        if (!bInputEnabled)
            return TEVector2(0.0f, 0.0f);
        return TEVector2(GetActionValue(xAction).GetAxis1D(), GetActionValue(yAction).GetAxis1D());
    }

    void UpdateInput(EntityManager &em, EntityID ownerID)
    {
        if (!bInputEnabled || !MappingContext)
            return;
        if (ControlledEntityID != NullEntity)
        {
            if (auto *p = em.GetComponent<Player2D>(ControlledEntityID))
            {
                if (!p->IsInputEnabled())
                    return;
            }
        }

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
            if (auto *sc = em.GetComponent<ScriptComponent>(ownerID))
            {
                for (auto &script : sc->Scripts)
                {
                    script.DispatchInput(activeBindings);
                    for (const auto &b : activeBindings)
                        script.DispatchAction(b.actionName, b.axisValue);
                }
            }
        }
    }
};
