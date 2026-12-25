#pragma once

#include "PreRequisites.h"
#include "Events/Event.h"
#include "KeyCodes.hpp"
#include "MouseCodes.hpp"
#include "EngineTypes/TEOption.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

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
    GENERATED_STRUCT_BODY(InputPolicy)

    TE_PROPERTY(bool, AllowGameplayKeyboard, "Allow Gameplay Keyboard", true)
    TE_PROPERTY(bool, AllowGameplayMouse, "Allow Gameplay Mouse", true)
    TE_PROPERTY(bool, AllowEditorViewport, "Allow Editor Viewport", false)
    TE_PROPERTY(bool, IgnoreMoveInput, "Ignore Move Input", false)
    TE_PROPERTY(bool, IgnoreLookInput, "Ignore Look Input", false)
    TE_PROPERTY(ECursorLockMode, CursorLockMode, "Cursor Lock Mode", ECursorLockMode::None)
    TE_PROPERTY(bool, ShowCursor, "Show Cursor", true)
};

TE_STRUCT()
struct TE_API InputSurface
{
    GENERATED_STRUCT_BODY(InputSurface)

    TE_PROPERTY(TEVector2, Min, "Min", TEVector2(0.0f, 0.0f))
    TE_PROPERTY(TEVector2, Size, "Size", TEVector2(0.0f, 0.0f))
    TE_PROPERTY(bool, IsHovered, "Is Hovered", false)
    TE_PROPERTY(bool, IsFocused, "Is Focused", false)
    TE_PROPERTY(bool, IsCaptured, "Is Captured", false)
    TE_PROPERTY(bool, IsGameplayActive, "Is Gameplay Active", false)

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

TE_CLASS()
class TE_API IInputProcessor
{
public:
    GENERATED_BODY(IInputProcessor)

    virtual ~IInputProcessor() = default;

    TE_FUNCTION()
    virtual TEString GetName() const = 0;

    TE_FUNCTION()
    virtual int32 GetPriority() const = 0;

    TE_FUNCTION()
    virtual bool IsEnabled() const { return true; }

    virtual TEOption<InputPolicy> GetInputPolicy() const { return TENone; }
    virtual EInputConsumeResult OnEvent(Event &event, const InputSurface &surface)
    {
        (void)event;
        (void)surface;
        return EInputConsumeResult::Unhandled;
    }

    TE_FUNCTION()
    virtual void OnTick(float dt, const InputSurface &surface)
    {
        (void)dt;
        (void)surface;
    }
};
