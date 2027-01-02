#pragma once
#include "ComponentRegistry.hpp"
#include "InputAction.hpp"

TE_CLASS(Component, DisplayName = "Input Component", Category = "Input & Controls",
         IconKey = "Assets/Gameplay/InputMappingIcon")
class TE_API InputComponent
{
public:
    GENERATED_BODY(InputComponent)

    InputComponent();
    ~InputComponent();

    void OnAttach();
    void OnDetach();

    using ActionBinding = TEFunction<void(const InputActionValue &)>;

    void BindAction(const TEString &actionName, ActionBinding callback) { m_ActionBindings[actionName] = callback; }

    void ExecuteAction(const TEString &actionName, const InputActionValue &value)
    {
        if (m_ActionBindings.find(actionName) != m_ActionBindings.end())
        {
            m_ActionBindings[actionName](value);
        }
    }

    void ExecuteAction(const InputAction &action, const InputActionValue &value) { ExecuteAction(action.Name, value); }

private:
    TEMap<TEString, ActionBinding> m_ActionBindings;
};
