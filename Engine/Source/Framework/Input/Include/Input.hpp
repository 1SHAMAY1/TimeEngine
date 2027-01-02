#pragma once
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "TimeGUI.hpp"

#include "Events/Event.h"
#include "KeyCodes.hpp"
#include "MouseCodes.hpp"
#include "InputRouting.hpp"
#include "MathUtils.hpp"

struct TE_API InputState
{
    bool IsPressed = false;
    int RepeatCount = 0;
    float DurationHeld = 0.0f;
    Event *LastEvent = nullptr;

    TETimePoint PressedTime;
};

struct TE_API MouseDelta
{
    float x = 0.0f;
    float y = 0.0f;
    MouseDelta() = default;
    MouseDelta(float x, float y) : x(x), y(y) {}
};

class Input
{
public:
    TE_API static void Init(void *nativeWindow);

    TE_API static bool IsKeyPressed(KeyCode key);
    TE_API static bool IsMouseButtonPressed(MouseCode button);
    TE_API static float GetMouseX();
    TE_API static float GetMouseY();
    TE_API static TEPair<float, float> GetMousePosition();

    // --- Routed Gameplay Queries (gated by InputRouting policy & viewport-local coords) ---
    TE_FUNCTION()
    TE_API static bool IsGameplayKeyPressed(KeyCode key);

    TE_FUNCTION()
    TE_API static bool IsGameplayMouseButtonPressed(MouseCode button);

    TE_FUNCTION()
    TE_API static bool GetGameplayMouseButtonDown(int button);

    TE_FUNCTION()
    TE_API static TEVector2 GetViewportMousePosition();

    TE_FUNCTION()
    TE_API static MouseDelta GetViewportMouseDelta();

    TE_API static void OnKeyPressed(KeyCode key, Event *e, bool isRepeat);
    TE_API static void OnKeyReleased(KeyCode key, Event *e);
    TE_API static void OnMousePressed(MouseCode button, Event *e);
    TE_API static void OnMouseReleased(MouseCode button, Event *e);

    TE_API static const InputState &GetKeyState(KeyCode key);
    TE_API static const InputState &GetMouseState(MouseCode button);
    TE_API static void Update(float deltaTime);

    // --- Cursor Lock & Mouse Capture ---
    TE_API static void SetCursorLockMode(ECursorLockMode mode);
    TE_API static ECursorLockMode GetCursorLockMode();
    TE_API static void SetCursorVisible(bool visible);
    TE_API static bool IsCursorVisible();

    // --- Mouse Scroll ---
    TE_API static MouseDelta GetMouseScrollDelta();  // (x, y) — drains accumulated delta
    TE_API static MouseDelta PeekMouseScrollDelta(); // (x, y) — non-destructive peek
    TE_API static void SetMouseScrollDelta(float x, float y);

    // --- Mouse Buttons ---
    TE_API static bool GetMouseButtonDown(int button); // 0=left, 1=right, 2=middle
    TE_API static bool GetMouseButtonUp(int button);

private:
    static void *s_Window;
    static ECursorLockMode s_CursorLockMode;
    static bool s_CursorVisible;
    static TEMap<KeyCode, InputState> s_KeyStates;
    static TEMap<MouseCode, InputState> s_MouseStates;
    static float s_MouseScrollX;
    static float s_MouseScrollY;
    static float s_LastMouseX;
    static float s_LastMouseY;
    static float s_MouseDeltaX;
    static float s_MouseDeltaY;
    static bool s_HasLastMouse;
    static bool s_MouseButtonDown[3];
    static bool s_MouseButtonUp[3];
};
