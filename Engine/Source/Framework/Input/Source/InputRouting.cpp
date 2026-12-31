#include "PreRequisites.h"
#include "InputRouting.hpp"
#include "Input.hpp"
#include "InputComponent.hpp"
#include "EntityManager.hpp"
#include "ECS/Query.hpp"

static InputStateComponent s_DefaultInputState;
static InputStateComponent *s_ActiveInputState = &s_DefaultInputState;

InputStateComponent &InputRouting::GetState()
{
    return s_ActiveInputState ? *s_ActiveInputState : s_DefaultInputState;
}

void InputRouting::SetActiveState(InputStateComponent *state)
{
    s_ActiveInputState = state ? state : &s_DefaultInputState;
}

void InputRouting::RegisterProcessor(InputStateComponent &state, InputProcessorDesc desc)
{
    if (desc.Name.IsEmpty())
        return;

    state.Processors.RemoveBy([&](const InputProcessorDesc &p) { return p.Name == desc.Name; });
    state.Processors.Add(TEMove(desc));
    state.Processors.StableSortBy([](const InputProcessorDesc &a, const InputProcessorDesc &b)
                                  { return a.Priority > b.Priority; });
    ResolveEffectivePolicy(state);
}

void InputRouting::UnregisterProcessor(InputStateComponent &state, const TEString &name)
{
    state.Processors.RemoveBy([&](const InputProcessorDesc &p) { return p.Name == name; });
    ResolveEffectivePolicy(state);
}

bool InputRouting::HasProcessor(const InputStateComponent &state, const TEString &name)
{
    for (const auto &p : state.Processors)
    {
        if (p.Name == name)
            return true;
    }
    return false;
}

void InputRouting::ClearProcessors(InputStateComponent &state)
{
    state.Processors.Clear();
    ResolveEffectivePolicy(state);
}

void InputRouting::SetActiveSurface(InputStateComponent &state, const InputSurface &surface)
{
    const bool wasCaptured = state.ActiveSurface.IsCaptured;
    state.ActiveSurface = surface;
    if (surface.IsGameplayActive)
        state.ActiveSurface.IsCaptured = surface.IsCaptured || wasCaptured;
    else
        state.ActiveSurface.IsCaptured = false;
    ResolveEffectivePolicy(state);
}

void InputRouting::CaptureSurface(InputStateComponent &state)
{
    if (!state.ActiveSurface.IsGameplayActive)
        return;
    state.ActiveSurface.IsCaptured = true;
    ResolveEffectivePolicy(state);
}

void InputRouting::ReleaseSurfaceCapture(InputStateComponent &state)
{
    if (!state.ActiveSurface.IsCaptured)
        return;
    state.ActiveSurface.IsCaptured = false;
    ResolveEffectivePolicy(state);
    Input::SetCursorLockMode(ECursorLockMode::None);
    Input::SetCursorVisible(true);
}

void InputRouting::BeginFrame(InputStateComponent &state)
{
    state.ConsumedKeys.Clear();
    state.ConsumedMouseButtons.Clear();
    ResolveEffectivePolicy(state);
}

void InputRouting::ResolveEffectivePolicy(InputStateComponent &state)
{
    InputPolicy resolved;

    if (!state.ActiveSurface.IsGameplayActive)
    {
        resolved.AllowGameplayKeyboard = false;
        resolved.AllowGameplayMouse = false;
        resolved.AllowEditorViewport = true;
        resolved.IgnoreMoveInput = false;
        resolved.IgnoreLookInput = false;
        resolved.CursorLockMode = ECursorLockMode::None;
        resolved.ShowCursor = true;
        state.EffectivePolicy = resolved;
        return;
    }

    resolved.AllowGameplayKeyboard = state.ActiveSurface.IsCaptured;
    resolved.AllowGameplayMouse = state.ActiveSurface.IsCaptured;
    resolved.AllowEditorViewport = false;
    resolved.IgnoreMoveInput = false;
    resolved.IgnoreLookInput = false;
    resolved.CursorLockMode = ECursorLockMode::None;
    resolved.ShowCursor = true;

    bool cursorOverrideApplied = false;

    for (const auto &p : state.Processors)
    {
        if (p.EnabledFn && !p.EnabledFn())
            continue;
        if (!p.PolicyFn)
            continue;

        TEOption<InputPolicy> opt = p.PolicyFn();
        if (!opt.HasValue())
            continue;

        const InputPolicy &pol = opt.Value();
        resolved.AllowGameplayKeyboard = resolved.AllowGameplayKeyboard && pol.AllowGameplayKeyboard;
        resolved.AllowGameplayMouse = resolved.AllowGameplayMouse && pol.AllowGameplayMouse;
        resolved.AllowEditorViewport = resolved.AllowEditorViewport || pol.AllowEditorViewport;
        resolved.IgnoreMoveInput = resolved.IgnoreMoveInput || pol.IgnoreMoveInput;
        resolved.IgnoreLookInput = resolved.IgnoreLookInput || pol.IgnoreLookInput;

        if (!cursorOverrideApplied)
        {
            resolved.CursorLockMode = pol.CursorLockMode;
            resolved.ShowCursor = pol.ShowCursor;
            cursorOverrideApplied = true;
        }
    }

    state.EffectivePolicy = resolved;

    if (state.ActiveSurface.IsCaptured)
    {
        if (Input::GetCursorLockMode() != state.EffectivePolicy.CursorLockMode)
            Input::SetCursorLockMode(state.EffectivePolicy.CursorLockMode);
        if (Input::IsCursorVisible() != state.EffectivePolicy.ShowCursor)
            Input::SetCursorVisible(state.EffectivePolicy.ShowCursor);
    }
}

bool InputRouting::DispatchEvent(InputStateComponent &state, Event &event)
{
    if (event.Handled())
        return true;

    // Copy snapshot so processors can safely register/unregister during dispatch
    TEArray<InputProcessorDesc> snapshot = state.Processors;
    for (const auto &p : snapshot)
    {
        if (p.EnabledFn && !p.EnabledFn())
            continue;
        if (!p.HandleEventFn)
            continue;

        const EInputConsumeResult res = p.HandleEventFn(event, state.ActiveSurface);
        if (res != EInputConsumeResult::Unhandled)
            return true;
    }
    return event.Handled();
}

void InputRouting::Tick(InputStateComponent &state, float dt)
{
    TEArray<InputProcessorDesc> snapshot = state.Processors;
    for (const auto &p : snapshot)
    {
        if (p.EnabledFn && !p.EnabledFn())
            continue;
        if (p.TickFn)
            p.TickFn(dt, state.ActiveSurface);
    }
}

void InputRouting::ConsumeKey(InputStateComponent &state, KeyCode key) { state.ConsumedKeys.Add(key); }

bool InputRouting::IsKeyConsumed(const InputStateComponent &state, KeyCode key)
{
    return state.ConsumedKeys.Contains(key);
}

void InputRouting::ConsumeMouseButton(InputStateComponent &state, MouseCode button)
{
    state.ConsumedMouseButtons.Add(button);
}

bool InputRouting::IsMouseButtonConsumed(const InputStateComponent &state, MouseCode button)
{
    return state.ConsumedMouseButtons.Contains(button);
}

bool InputRouting::CanGameplayReceiveKeyboard(const InputStateComponent &state)
{
    return state.ActiveSurface.IsGameplayActive && state.ActiveSurface.IsCaptured &&
           state.EffectivePolicy.AllowGameplayKeyboard;
}

bool InputRouting::CanGameplayReceiveMouse(const InputStateComponent &state)
{
    return state.ActiveSurface.IsGameplayActive && state.ActiveSurface.IsCaptured &&
           state.EffectivePolicy.AllowGameplayMouse;
}

bool InputRouting::CanEditorViewportReceiveInput(const InputStateComponent &state)
{
    return state.EffectivePolicy.AllowEditorViewport;
}

void InputRouting::Reset(InputStateComponent &state)
{
    state.Processors.Clear();
    state.ActiveSurface = InputSurface();
    state.EffectivePolicy = InputPolicy();
    state.ConsumedKeys.Clear();
    state.ConsumedMouseButtons.Clear();
    state.MappingContexts.Clear();
    state.Remapper.reset();
}

void InputRouting::AddMappingContext(InputStateComponent &state, TERef<InputMappingContext> context, int32 priority)
{
    if (!context)
        return;

    for (auto &cp : state.MappingContexts)
    {
        if (cp.Context == context)
        {
            cp.Priority = priority;
            state.MappingContexts.StableSortBy([](const InputMappingBinding &a, const InputMappingBinding &b)
                                               { return a.Priority > b.Priority; });
            return;
        }
    }

    state.MappingContexts.Add({TEMove(context), priority});
    state.MappingContexts.StableSortBy([](const InputMappingBinding &a, const InputMappingBinding &b)
                                       { return a.Priority > b.Priority; });
}

void InputRouting::RemoveMappingContext(InputStateComponent &state, TERef<InputMappingContext> context)
{
    state.MappingContexts.RemoveBy([&](const InputMappingBinding &cp) { return cp.Context == context; });
}

void InputRouting::SetRemapper(InputStateComponent &state, TERef<InputRemapper> remapper)
{
    state.Remapper = TEMove(remapper);
}

float InputRouting::EvaluateMapping(const InputStateComponent &state, const ActionKeyMapping &mapping,
                                    float extraDeadzone)
{
    const InputPolicy &policy = state.EffectivePolicy;
    float rawValue = 0.0f;

    if (mapping.BindingType == EInputBindingType::Keyboard)
    {
        const KeyCode key = static_cast<KeyCode>(mapping.Code);
        rawValue = (CanGameplayReceiveKeyboard(state) && !IsKeyConsumed(state, key) && Input::IsKeyPressed(key)) ? 1.0f
                                                                                                                 : 0.0f;
    }
    else if (mapping.BindingType == EInputBindingType::MouseButton)
    {
        const MouseCode btn = static_cast<MouseCode>(mapping.Code);
        if (CanGameplayReceiveMouse(state) && !IsMouseButtonConsumed(state, btn) &&
            (Input::IsMouseButtonPressed(btn) || Input::GetMouseButtonDown(static_cast<int>(mapping.Code))))
        {
            rawValue = 1.0f;
        }
    }
    else if (mapping.BindingType == EInputBindingType::MouseAxis)
    {
        if (!CanGameplayReceiveMouse(state) || policy.IgnoreLookInput)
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

void InputRouting::UpdateMappings(InputStateComponent &state, float deltaTime, EntityManager *entityManager)
{
    (void)deltaTime;
    if (!CanGameplayReceiveKeyboard(state) && !CanGameplayReceiveMouse(state))
        return;

    for (const auto &cp : state.MappingContexts)
    {
        if (!cp.Context)
            continue;

        for (const auto &mapping : cp.Context->Mappings)
        {
            if (mapping.Action.Name.empty())
                continue;

            ActionKeyMapping effectiveMapping = mapping;
            if (mapping.BindingType == EInputBindingType::Keyboard && state.Remapper)
            {
                effectiveMapping.Code = state.Remapper->GetKey(cp.Context->ContextName, mapping.Action.Name,
                                                               static_cast<KeyCode>(mapping.Code));
            }

            const float evalVal = EvaluateMapping(state, effectiveMapping);
            if (Abs(evalVal) <= 0.0f)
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

            if (entityManager)
            {
                ComponentQuery<InputComponent> query(*entityManager);
                query.ForEach([&](EntityID, InputComponent &comp) { comp.ExecuteAction(mapping.Action, val); });
            }

            if (effectiveMapping.BindingType == EInputBindingType::Keyboard)
                ConsumeKey(state, static_cast<KeyCode>(effectiveMapping.Code));
            else if (effectiveMapping.BindingType == EInputBindingType::MouseButton)
                ConsumeMouseButton(state, static_cast<MouseCode>(effectiveMapping.Code));
        }
    }
}
