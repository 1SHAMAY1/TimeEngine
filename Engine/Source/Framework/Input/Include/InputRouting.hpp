#pragma once

#include "PreRequisites.h"
#include "Events/Event.h"
#include "KeyCodes.hpp"
#include "MouseCodes.hpp"
#include "InputMappingContext.hpp"
#include "InputRemapper.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEOption.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

class EntityManager;

TE_ENUM()
enum class EInputConsumeResult : uint8
{
    Unhandled = 0,
    Consumed = 1,
    Captured = 2
};

TE_ENUM()
enum class EInputPriority : int32
{
    System = 1000,
    EditorUI = 800,
    ClientUI = 600,
    Gameplay = 400,
    EditorViewport = 200
};

TE_ENUM()
enum class ECursorLockMode : uint8_t
{
    None = 0,    // Normal free cursor
    Locked = 1,  // Hidden and locked to center (FPS / Look)
    Confined = 2 // Normal or hidden, constrained to viewport
};

TE_STRUCT()
struct TE_API InputPolicy
{
    GENERATED_BODY(InputPolicy)

    TE_PROPERTY(DisplayName = "Allow Gameplay Keyboard")
    bool AllowGameplayKeyboard = true;
    TE_PROPERTY(DisplayName = "Allow Gameplay Mouse")
    bool AllowGameplayMouse = true;
    TE_PROPERTY(DisplayName = "Allow Editor Viewport")
    bool AllowEditorViewport = false;
    TE_PROPERTY(DisplayName = "Ignore Move Input")
    bool IgnoreMoveInput = false;
    TE_PROPERTY(DisplayName = "Ignore Look Input")
    bool IgnoreLookInput = false;
    TE_PROPERTY(DisplayName = "Cursor Lock Mode")
    ECursorLockMode CursorLockMode = ECursorLockMode::None;
    TE_PROPERTY(DisplayName = "Show Cursor")
    bool ShowCursor = true;
};

TE_STRUCT()
struct TE_API InputSurface
{
    GENERATED_BODY(InputSurface)

    TE_PROPERTY(DisplayName = "Min")
    TEVector2 Min = TEVector2(0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Size")
    TEVector2 Size = TEVector2(0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Is Hovered")
    bool IsHovered = false;
    TE_PROPERTY(DisplayName = "Is Focused")
    bool IsFocused = false;
    TE_PROPERTY(DisplayName = "Is Captured")
    bool IsCaptured = false;
    TE_PROPERTY(DisplayName = "Is Gameplay Active")
    bool IsGameplayActive = false;

    TE_FUNCTION()
    bool IsValid() const { return Size.x > 0.0f && Size.y > 0.0f; }

    TE_FUNCTION()
    bool ContainsPoint(const TEVector2 &screenPos) const
    {
        if (!IsValid())
            return false;
        return screenPos.x >= Min.x && screenPos.x <= (Min.x + Size.x) && screenPos.y >= Min.y &&
               screenPos.y <= (Min.y + Size.y);
    }

    TE_FUNCTION()
    TEVector2 ScreenToLocal(const TEVector2 &screenPos) const
    {
        if (!IsValid())
            return {0.0f, 0.0f};
        float lx = screenPos.x - Min.x;
        float ly = screenPos.y - Min.y;
        if (lx < 0.0f)
            lx = 0.0f;
        else if (lx > Size.x)
            lx = Size.x;
        if (ly < 0.0f)
            ly = 0.0f;
        else if (ly > Size.y)
            ly = Size.y;
        return {lx, ly};
    }
};

/// Priority-sorted POD input processor descriptor (replaces IInputProcessor hierarchy)
struct TE_API InputProcessorDesc
{
    TEString Name;
    int32 Priority = 0;
    TEFunction<bool()> EnabledFn;
    TEFunction<TEOption<InputPolicy>()> PolicyFn;
    TEFunction<EInputConsumeResult(Event &event, const InputSurface &surface)> HandleEventFn;
    TEFunction<void(float dt, const InputSurface &surface)> TickFn;
};

struct TE_API InputMappingBinding
{
    TERef<InputMappingContext> Context;
    int32 Priority = 0;
};

/// Pure-ECS / AppWorld POD input state component (replaces InputRouter & InputSystem singletons)
struct TE_API InputStateComponent
{
    TEArray<InputProcessorDesc> Processors;
    InputSurface ActiveSurface;
    InputPolicy EffectivePolicy;
    TESet<KeyCode> ConsumedKeys;
    TESet<MouseCode> ConsumedMouseButtons;
    TEArray<InputMappingBinding> MappingContexts;
    TERef<InputRemapper> Remapper;
};

/// Stateless pure-ECS input routing & mapping evaluation system operating on InputStateComponent
struct TE_API InputRouting
{
    /// Active input state (world-owned when bound via SetActiveState, otherwise default process state)
    static InputStateComponent &GetState();
    static void SetActiveState(InputStateComponent *state);

    // Explicit state overloads (pure-ECS / multi-world / deterministic test usage)
    static void RegisterProcessor(InputStateComponent &state, InputProcessorDesc desc);
    static void UnregisterProcessor(InputStateComponent &state, const TEString &name);
    static bool HasProcessor(const InputStateComponent &state, const TEString &name);
    static void ClearProcessors(InputStateComponent &state);

    static void SetActiveSurface(InputStateComponent &state, const InputSurface &surface);
    static void CaptureSurface(InputStateComponent &state);
    static void ReleaseSurfaceCapture(InputStateComponent &state);
    static void BeginFrame(InputStateComponent &state);
    static void ResolveEffectivePolicy(InputStateComponent &state);
    static bool DispatchEvent(InputStateComponent &state, Event &event);
    static void Tick(InputStateComponent &state, float dt);

    static void ConsumeKey(InputStateComponent &state, KeyCode key);
    static bool IsKeyConsumed(const InputStateComponent &state, KeyCode key);
    static void ConsumeMouseButton(InputStateComponent &state, MouseCode button);
    static bool IsMouseButtonConsumed(const InputStateComponent &state, MouseCode button);

    static bool CanGameplayReceiveKeyboard(const InputStateComponent &state);
    static bool CanGameplayReceiveMouse(const InputStateComponent &state);
    static bool CanEditorViewportReceiveInput(const InputStateComponent &state);
    static void Reset(InputStateComponent &state);

    static void AddMappingContext(InputStateComponent &state, TERef<InputMappingContext> context, int32 priority = 0);
    static void RemoveMappingContext(InputStateComponent &state, TERef<InputMappingContext> context);
    static void SetRemapper(InputStateComponent &state, TERef<InputRemapper> remapper);
    static float EvaluateMapping(const InputStateComponent &state, const ActionKeyMapping &mapping,
                                 float extraDeadzone = 0.0f);
    static void UpdateMappings(InputStateComponent &state, float deltaTime, EntityManager *entityManager = nullptr);

    // Convenience wrappers over active InputStateComponent
    static void RegisterProcessor(InputProcessorDesc desc) { RegisterProcessor(GetState(), TEMove(desc)); }
    static void UnregisterProcessor(const TEString &name) { UnregisterProcessor(GetState(), name); }
    static bool HasProcessor(const TEString &name) { return HasProcessor(GetState(), name); }
    static void ClearProcessors() { ClearProcessors(GetState()); }

    static void SetActiveSurface(const InputSurface &surface) { SetActiveSurface(GetState(), surface); }
    static const InputSurface &GetActiveSurface() { return GetState().ActiveSurface; }
    static void CaptureSurface() { CaptureSurface(GetState()); }
    static void ReleaseSurfaceCapture() { ReleaseSurfaceCapture(GetState()); }
    static bool IsSurfaceCaptured() { return GetState().ActiveSurface.IsCaptured; }

    static void BeginFrame() { BeginFrame(GetState()); }
    static void ResolveEffectivePolicy() { ResolveEffectivePolicy(GetState()); }
    static const InputPolicy &GetEffectivePolicy() { return GetState().EffectivePolicy; }
    static bool DispatchEvent(Event &event) { return DispatchEvent(GetState(), event); }
    static void Tick(float dt) { Tick(GetState(), dt); }

    static void ConsumeKey(KeyCode key) { ConsumeKey(GetState(), key); }
    static bool IsKeyConsumed(KeyCode key) { return IsKeyConsumed(GetState(), key); }
    static void ConsumeMouseButton(MouseCode button) { ConsumeMouseButton(GetState(), button); }
    static bool IsMouseButtonConsumed(MouseCode button) { return IsMouseButtonConsumed(GetState(), button); }

    static bool CanGameplayReceiveKeyboard() { return CanGameplayReceiveKeyboard(GetState()); }
    static bool CanGameplayReceiveMouse() { return CanGameplayReceiveMouse(GetState()); }
    static bool CanEditorViewportReceiveInput() { return CanEditorViewportReceiveInput(GetState()); }
    static void Reset() { Reset(GetState()); }

    static void AddMappingContext(TERef<InputMappingContext> context, int32 priority = 0)
    {
        AddMappingContext(GetState(), TEMove(context), priority);
    }
    static void RemoveMappingContext(TERef<InputMappingContext> context)
    {
        RemoveMappingContext(GetState(), TEMove(context));
    }
    static void SetRemapper(TERef<InputRemapper> remapper) { SetRemapper(GetState(), TEMove(remapper)); }
    static float EvaluateMapping(const ActionKeyMapping &mapping, float extraDeadzone = 0.0f)
    {
        return EvaluateMapping(GetState(), mapping, extraDeadzone);
    }
    static void UpdateMappings(float deltaTime, EntityManager *entityManager = nullptr)
    {
        UpdateMappings(GetState(), deltaTime, entityManager);
    }
};

#define TE_REGISTER_INPUT_PROCESSOR(Name, BuilderFn)                                                                   \
    inline static bool s_TEInputProcReg_##Name = []()                                                                  \
    {                                                                                                                  \
        InputRouting::RegisterProcessor(BuilderFn());                                                                  \
        return true;                                                                                                   \
    }();
