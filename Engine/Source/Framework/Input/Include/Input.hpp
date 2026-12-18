#pragma once
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "TimeGUI.hpp"

#include "Events/Event.h"
#include "KeyCodes.hpp"
#include "MouseCodes.hpp"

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

enum class ECursorLockMode : uint8_t
{
    None = 0,    // Normal free cursor
    Locked = 1,  // Hidden and locked to center (FPS / Look)
    Confined = 2 // Normal or hidden, constrained to viewport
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
    TE_API static MouseDelta GetMouseScrollDelta(); // (x, y)
    TE_API static void SetMouseScrollDelta(float x, float y);

    // --- Mouse Buttons ---
    TE_API static bool GetMouseButtonDown(int button); // 0=left, 1=right, 2=middle
    TE_API static bool GetMouseButtonUp(int button);

    // --- TimeGUI Key Mapping ---
    TE_API static TimeGUIKey ToTimeGUIKey(KeyCode key);

private:
    static void *s_Window;
    static ECursorLockMode s_CursorLockMode;
    static bool s_CursorVisible;
    static TEMap<KeyCode, InputState> s_KeyStates;
    static TEMap<MouseCode, InputState> s_MouseStates;
    static float s_MouseScrollX;
    static float s_MouseScrollY;
    static bool s_MouseButtonDown[3];
    static bool s_MouseButtonUp[3];
};
