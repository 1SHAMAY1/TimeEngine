#pragma once

#include "PreRequisites.h"
#include "IInputProcessor.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS()
class TE_API InputRouter
{
public:
    GENERATED_BODY(InputRouter)

    static InputRouter &Get();

    void RegisterProcessor(TERef<IInputProcessor> processor);
    void UnregisterProcessor(const TEString &name);
    bool HasProcessor(const TEString &name) const;
    void ClearProcessors();

    void SetActiveSurface(const InputSurface &surface);
    const InputSurface &GetActiveSurface() const { return m_ActiveSurface; }

    TE_FUNCTION()
    void CaptureSurface();

    TE_FUNCTION()
    void ReleaseSurfaceCapture();

    TE_FUNCTION()
    bool IsSurfaceCaptured() const { return m_ActiveSurface.IsCaptured; }

    void BeginFrame();
    bool DispatchEvent(Event &event);
    void Tick(float dt);

    TE_FUNCTION()
    void ConsumeKey(KeyCode key);

    TE_FUNCTION()
    bool IsKeyConsumed(KeyCode key) const;

    TE_FUNCTION()
    void ConsumeMouseButton(MouseCode button);

    TE_FUNCTION()
    bool IsMouseButtonConsumed(MouseCode button) const;

    const InputPolicy &GetEffectivePolicy() const { return m_EffectivePolicy; }
    void ResolveEffectivePolicy();

    // Convenience queries backed by the resolved policy + active surface
    TE_FUNCTION()
    bool CanGameplayReceiveKeyboard() const;

    TE_FUNCTION()
    bool CanGameplayReceiveMouse() const;

    TE_FUNCTION()
    bool CanEditorViewportReceiveInput() const;

    void Reset();

private:
    InputRouter() = default;

    TEArray<TERef<IInputProcessor>> m_Processors;
    InputSurface m_ActiveSurface;
    InputPolicy m_EffectivePolicy;
    TESet<KeyCode> m_ConsumedKeys;
    TESet<MouseCode> m_ConsumedMouseButtons;
};
