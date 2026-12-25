#include "PreRequisites.h"
#include "InputSystem.hpp"
#include "Input.hpp"
#include "InputRouter.hpp"

InputSystem &InputSystem::Get()
{
    static InputSystem instance;
    return instance;
}

float InputSystem::EvaluateMapping(const ActionKeyMapping &mapping, float extraDeadzone)
{
    const InputRouter &router = InputRouter::Get();
    const InputPolicy &policy = router.GetEffectivePolicy();
    float rawValue = 0.0f;

    if (mapping.BindingType == EInputBindingType::Keyboard)
    {
        rawValue = Input::IsGameplayKeyPressed(static_cast<KeyCode>(mapping.Code)) ? 1.0f : 0.0f;
    }
    else if (mapping.BindingType == EInputBindingType::MouseButton)
    {
        if (Input::IsGameplayMouseButtonPressed(static_cast<MouseCode>(mapping.Code)) ||
            Input::GetGameplayMouseButtonDown(static_cast<int>(mapping.Code)))
        {
            rawValue = 1.0f;
        }
    }
    else if (mapping.BindingType == EInputBindingType::MouseAxis)
    {
        if (!router.CanGameplayReceiveMouse() || policy.IgnoreLookInput)
            return 0.0f;

        if (mapping.Code == 0)
            rawValue = Input::GetViewportMousePosition().x;
        else if (mapping.Code == 1)
            rawValue = Input::GetViewportMousePosition().y;
        else if (mapping.Code == 2)
            rawValue = Input::GetMouseScrollDelta().y;
    }

    const float effectiveDeadzone = Max(extraDeadzone, mapping.Modifier.Deadzone);
    if (Abs(rawValue) < effectiveDeadzone)
        rawValue = 0.0f;
    if (mapping.Modifier.ScaleNegate)
        rawValue = -rawValue;

    return rawValue * mapping.Modifier.Multiplier;
}

void InputSystem::AddMappingContext(TERef<InputMappingContext> context, int priority)
{
    if (!context)
        return;

    // Check if already added
    for (auto &cp : m_Contexts)
    {
        if (cp.Context == context)
        {
            cp.Priority = priority;
            m_Contexts.SortBy([](const ContextPriority &a, const ContextPriority &b)
                              { return a.Priority > b.Priority; });
            return;
        }
    }

    m_Contexts.Add({context, priority});
    m_Contexts.SortBy([](const ContextPriority &a, const ContextPriority &b) { return a.Priority > b.Priority; });
}

void InputSystem::RemoveMappingContext(TERef<InputMappingContext> context)
{
    m_Contexts.RemoveBy([&](const ContextPriority &cp) { return cp.Context == context; });
}

void InputSystem::RegisterComponent(InputComponent *component)
{
    if (!component)
        return;

    if (!m_Components.Contains(component))
    {
        m_Components.Add(component);
    }
}

void InputSystem::UnregisterComponent(InputComponent *component) { m_Components.Remove(component); }

void InputSystem::Update(float deltaTime)
{
    (void)deltaTime;
    InputRouter &router = InputRouter::Get();
    if (!router.CanGameplayReceiveKeyboard() && !router.CanGameplayReceiveMouse())
        return;

    for (const auto &cp : m_Contexts)
    {
        if (!cp.Context)
            continue;

        for (const auto &mapping : cp.Context->Mappings)
        {
            if (mapping.Action.Name.empty())
                continue;

            ActionKeyMapping effectiveMapping = mapping;
            if (mapping.BindingType == EInputBindingType::Keyboard && m_Remapper)
            {
                effectiveMapping.Code = m_Remapper->GetKey(cp.Context->ContextName, mapping.Action.Name,
                                                           static_cast<KeyCode>(mapping.Code));
            }

            const float evalVal = EvaluateMapping(effectiveMapping);
            const bool isActive = Abs(evalVal) > 0.0f;
            if (!isActive)
                continue;

            InputActionValue val;
            switch (mapping.Action.ValueType)
            {
            case EInputActionValueType::Digital:
                val = InputActionValue(evalVal > 0.5f || evalVal < -0.5f);
                break;
            case EInputActionValueType::Axis1D:
                val = InputActionValue(evalVal);
                break;
            case EInputActionValueType::Axis2D:
                val = InputActionValue(TEVector2(evalVal, 0.0f));
                break;
            }

            for (auto *comp : m_Components)
            {
                if (comp)
                {
                    comp->ExecuteAction(mapping.Action, val);
                }
            }

            // Higher-priority contexts consume matched keyboard/mouse bindings
            if (effectiveMapping.BindingType == EInputBindingType::Keyboard)
                router.ConsumeKey(static_cast<KeyCode>(effectiveMapping.Code));
            else if (effectiveMapping.BindingType == EInputBindingType::MouseButton)
                router.ConsumeMouseButton(static_cast<MouseCode>(effectiveMapping.Code));
        }
    }
}
