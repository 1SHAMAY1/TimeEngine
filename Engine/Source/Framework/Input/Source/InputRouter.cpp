#include "PreRequisites.h"
#include "InputRouter.hpp"
#include "Input.hpp"

InputRouter &InputRouter::Get()
{
    static InputRouter instance;
    return instance;
}

void InputRouter::RegisterProcessor(TERef<IInputProcessor> processor)
{
    if (!processor)
        return;

    const TEString name = processor->GetName();
    UnregisterProcessor(name);

    m_Processors.Add(processor);
    m_Processors.SortBy([](const TERef<IInputProcessor> &a, const TERef<IInputProcessor> &b)
                        { return a->GetPriority() > b->GetPriority(); });

    ResolveEffectivePolicy();
}

void InputRouter::UnregisterProcessor(const TEString &name)
{
    m_Processors.RemoveBy([&](const TERef<IInputProcessor> &p) { return !p || p->GetName() == name; });
    ResolveEffectivePolicy();
}

bool InputRouter::HasProcessor(const TEString &name) const
{
    for (const auto &p : m_Processors)
    {
        if (p && p->GetName() == name)
            return true;
    }
    return false;
}

void InputRouter::ClearProcessors()
{
    m_Processors.Clear();
    ResolveEffectivePolicy();
}

void InputRouter::SetActiveSurface(const InputSurface &surface)
{
    const bool wasCaptured = m_ActiveSurface.IsCaptured;
    m_ActiveSurface = surface;
    // Preserve capture state unless the caller explicitly released or invalidated gameplay
    if (surface.IsGameplayActive)
    {
        m_ActiveSurface.IsCaptured = surface.IsCaptured || wasCaptured;
    }
    else
    {
        m_ActiveSurface.IsCaptured = false;
    }
    ResolveEffectivePolicy();
}

void InputRouter::CaptureSurface()
{
    if (!m_ActiveSurface.IsGameplayActive)
        return;
    m_ActiveSurface.IsCaptured = true;
    ResolveEffectivePolicy();
}

void InputRouter::ReleaseSurfaceCapture()
{
    if (!m_ActiveSurface.IsCaptured)
        return;
    m_ActiveSurface.IsCaptured = false;
    ResolveEffectivePolicy();
    Input::SetCursorLockMode(ECursorLockMode::None);
    Input::SetCursorVisible(true);
}

void InputRouter::BeginFrame()
{
    m_ConsumedKeys.Clear();
    m_ConsumedMouseButtons.Clear();
    ResolveEffectivePolicy();
}

void InputRouter::ResolveEffectivePolicy()
{
    InputPolicy resolved;

    if (!m_ActiveSurface.IsGameplayActive)
    {
        resolved.AllowGameplayKeyboard = false;
        resolved.AllowGameplayMouse = false;
        resolved.AllowEditorViewport = true;
        resolved.IgnoreMoveInput = false;
        resolved.IgnoreLookInput = false;
        resolved.CursorLockMode = ECursorLockMode::None;
        resolved.ShowCursor = true;
        m_EffectivePolicy = resolved;
        return;
    }

    // Gameplay surface is active: start from permissive gameplay defaults if captured
    resolved.AllowGameplayKeyboard = m_ActiveSurface.IsCaptured;
    resolved.AllowGameplayMouse = m_ActiveSurface.IsCaptured;
    resolved.AllowEditorViewport = false;
    resolved.IgnoreMoveInput = false;
    resolved.IgnoreLookInput = false;
    resolved.CursorLockMode = ECursorLockMode::None;
    resolved.ShowCursor = true;

    bool cursorOverrideApplied = false;

    for (const auto &p : m_Processors)
    {
        if (!p || !p->IsEnabled())
            continue;

        TEOption<InputPolicy> opt = p->GetInputPolicy();
        if (!opt.HasValue())
            continue;

        const InputPolicy &pol = opt.Value();
        resolved.AllowGameplayKeyboard = resolved.AllowGameplayKeyboard && pol.AllowGameplayKeyboard;
        resolved.AllowGameplayMouse = resolved.AllowGameplayMouse && pol.AllowGameplayMouse;
        resolved.AllowEditorViewport = resolved.AllowEditorViewport || pol.AllowEditorViewport;
        resolved.IgnoreMoveInput = resolved.IgnoreMoveInput || pol.IgnoreMoveInput;
        resolved.IgnoreLookInput = resolved.IgnoreLookInput || pol.IgnoreLookInput;

        // Highest-priority processor that declares a policy wins cursor lock/visibility
        if (!cursorOverrideApplied)
        {
            resolved.CursorLockMode = pol.CursorLockMode;
            resolved.ShowCursor = pol.ShowCursor;
            cursorOverrideApplied = true;
        }
    }

    m_EffectivePolicy = resolved;

    // Apply cursor lock/visibility state only while gameplay surface is captured
    if (m_ActiveSurface.IsCaptured)
    {
        if (Input::GetCursorLockMode() != m_EffectivePolicy.CursorLockMode)
            Input::SetCursorLockMode(m_EffectivePolicy.CursorLockMode);
        if (Input::IsCursorVisible() != m_EffectivePolicy.ShowCursor)
            Input::SetCursorVisible(m_EffectivePolicy.ShowCursor);
    }
}

bool InputRouter::DispatchEvent(Event &event)
{
    if (event.Handled())
        return true;

    // Copy snapshot so processors can safely register/unregister during dispatch
    TEArray<TERef<IInputProcessor>> snapshot = m_Processors;
    for (const auto &p : snapshot)
    {
        if (!p || !p->IsEnabled())
            continue;

        const EInputConsumeResult res = p->OnEvent(event, m_ActiveSurface);
        if (res != EInputConsumeResult::Unhandled)
        {
            return true;
        }
    }
    return event.Handled();
}

void InputRouter::Tick(float dt)
{
    TEArray<TERef<IInputProcessor>> snapshot = m_Processors;
    for (const auto &p : snapshot)
    {
        if (!p || !p->IsEnabled())
            continue;
        p->OnTick(dt, m_ActiveSurface);
    }
}

void InputRouter::ConsumeKey(KeyCode key) { m_ConsumedKeys.Add(key); }

bool InputRouter::IsKeyConsumed(KeyCode key) const { return m_ConsumedKeys.Contains(key); }

void InputRouter::ConsumeMouseButton(MouseCode button) { m_ConsumedMouseButtons.Add(button); }

bool InputRouter::IsMouseButtonConsumed(MouseCode button) const { return m_ConsumedMouseButtons.Contains(button); }

bool InputRouter::CanGameplayReceiveKeyboard() const
{
    return m_ActiveSurface.IsGameplayActive && m_ActiveSurface.IsCaptured && m_EffectivePolicy.AllowGameplayKeyboard;
}

bool InputRouter::CanGameplayReceiveMouse() const
{
    return m_ActiveSurface.IsGameplayActive && m_ActiveSurface.IsCaptured && m_EffectivePolicy.AllowGameplayMouse;
}

bool InputRouter::CanEditorViewportReceiveInput() const { return m_EffectivePolicy.AllowEditorViewport; }

void InputRouter::Reset()
{
    m_Processors.Clear();
    m_ActiveSurface = InputSurface();
    m_EffectivePolicy = InputPolicy();
    m_ConsumedKeys.Clear();
    m_ConsumedMouseButtons.Clear();
}
