#pragma once
#include "ControllableGameObject.hpp"
#include "KeyCodes.hpp"
#include "TComponent.hpp"
#include "Input.hpp"
#include "InputMappingContext.hpp"
#include "MathUtils.hpp"

TE_CLASS()
class TE_API PlayerControllerBase : public TComponent
{
public:
    GENERATED_BODY(PlayerControllerBase)

    PlayerControllerBase() = default;
    virtual ~PlayerControllerBase() override
    {
        if (m_ControlledObject)
        {
            m_ControlledObject->OnUnpossessed();
            m_ControlledObject = nullptr;
        }
    }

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

    virtual void UpdateInput() = 0;

    void SetMappingContext(TERef<InputMappingContext> context) { MappingContext = context; }
    TERef<InputMappingContext> GetMappingContext() const { return MappingContext; }

    void Possess(ControllableGameObject *target, uint64_t entityID = 0)
    {
        if (m_ControlledObject == target)
            return;
        if (m_ControlledObject)
            m_ControlledObject->OnUnpossessed();
        m_ControlledObject = target;
        m_ControlledEntityID = target ? entityID : 0;
        if (m_ControlledObject)
            m_ControlledObject->OnPossessedBy(this);
    }

    void Unpossess()
    {
        if (m_ControlledObject)
        {
            m_ControlledObject->OnUnpossessed();
            m_ControlledObject = nullptr;
        }
        m_ControlledEntityID = 0;
    }

    ControllableGameObject *GetControlledObject() const { return m_ControlledObject; }
    uint64_t GetControlledEntityID() const { return m_ControlledEntityID; }

    void SetInputEnabled(bool enabled) { bInputEnabled = enabled; }
    bool IsInputEnabled() const { return bInputEnabled; }

    bool IsActionPressed(const TEString &actionName) const
    {
        if (!bInputEnabled || (m_ControlledObject && !m_ControlledObject->IsInputEnabled()))
            return false;
        return GetActionValue(actionName).GetDigital();
    }

    TEVector2 GetAxis2D(const TEString &xAction, const TEString &yAction) const
    {
        if (!bInputEnabled || (m_ControlledObject && !m_ControlledObject->IsInputEnabled()))
            return TEVector2(0.0f, 0.0f);
        return TEVector2(GetActionValue(xAction).GetAxis1D(), GetActionValue(yAction).GetAxis1D());
    }

    // Evaluates input mapped to an action in active MappingContext
    InputActionValue GetActionValue(const TEString &actionName) const
    {
        InputActionValue result;
        if (!MappingContext || !bInputEnabled)
            return result;
        if (m_ControlledObject && !m_ControlledObject->IsInputEnabled())
            return result;

        for (const auto &m : MappingContext->Mappings)
        {
            if (m.Action.Name != actionName)
                continue;

            float rawValue = 0.0f;
            if (m.BindingType == EInputBindingType::Keyboard)
            {
                rawValue = Input::IsKeyPressed((KeyCode)m.Code) ? 1.0f : 0.0f;
            }
            else if (m.BindingType == EInputBindingType::MouseButton)
            {
                rawValue = Input::GetMouseButtonDown(m.Code) ? 1.0f : 0.0f;
            }
            else if (m.BindingType == EInputBindingType::MouseAxis)
            {
                if (m.Code == 0)
                    rawValue = Input::GetMouseX();
                else if (m.Code == 1)
                    rawValue = Input::GetMouseY();
                else if (m.Code == 2)
                    rawValue = Input::GetMouseScrollDelta().y;
            }

            // Apply deadzone & scale negate modifiers
            float effectiveDeadzone = Max(Deadzone, m.Modifier.Deadzone);
            if (Abs(rawValue) < effectiveDeadzone)
                rawValue = 0.0f;
            if (m.Modifier.ScaleNegate)
                rawValue = -rawValue;

            rawValue *= m.Modifier.Multiplier;

            if (m.Action.ValueType == EInputActionValueType::Digital)
            {
                result = InputActionValue(rawValue > 0.5f);
            }
            else if (m.Action.ValueType == EInputActionValueType::Axis1D)
            {
                result = InputActionValue(rawValue);
            }
            return result;
        }

        return result;
    }

    virtual void Tick(float deltaTime) override { UpdateInput(); }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    ControllableGameObject *m_ControlledObject = nullptr;
    uint64_t m_ControlledEntityID = 0;
};
