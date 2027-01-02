#include "PreRequisites.h"
#include "InputRouting.hpp"
#include "Events/KeyEvent.h"
#include "KeyCodes.hpp"
#include "MouseCodes.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

static InputProcessorDesc MakeTestInputProcessor(const TEString &name, int32 priority, EInputConsumeResult result,
                                                 TEArray<TEString> *log, TEOption<InputPolicy> policy = TENone,
                                                 bool *enabledFlag = nullptr)
{
    InputProcessorDesc desc;
    desc.Name = name;
    desc.Priority = priority;
    if (enabledFlag)
        desc.EnabledFn = [enabledFlag]() { return *enabledFlag; };
    if (policy.HasValue())
        desc.PolicyFn = [policy]() { return policy; };
    desc.HandleEventFn = [name, result, log](Event &, const InputSurface &) -> EInputConsumeResult
    {
        if (log)
            log->Add(name);
        return result;
    };
    return desc;
}

TE_TEST_CASE(InputRouter, SurfaceBoundsAndLocalClamping)
{
    InputSurface surface;
    surface.Min = {100.0f, 50.0f};
    surface.Size = {800.0f, 600.0f};

    TE_CHECK(surface.IsValid());
    TE_CHECK(surface.ContainsPoint({100.0f, 50.0f}));
    TE_CHECK(surface.ContainsPoint({500.0f, 350.0f}));
    TE_CHECK(!surface.ContainsPoint({99.0f, 50.0f}));
    TE_CHECK(!surface.ContainsPoint({901.0f, 650.0f}));

    TEVector2 inside = surface.ScreenToLocal({250.0f, 150.0f});
    TE_CHECK_EQ(inside.x, 150.0f);
    TE_CHECK_EQ(inside.y, 100.0f);

    TEVector2 clampedLow = surface.ScreenToLocal({-20.0f, 10.0f});
    TE_CHECK_EQ(clampedLow.x, 0.0f);
    TE_CHECK_EQ(clampedLow.y, 0.0f);

    TEVector2 clampedHigh = surface.ScreenToLocal({1500.0f, 1000.0f});
    TE_CHECK_EQ(clampedHigh.x, 800.0f);
    TE_CHECK_EQ(clampedHigh.y, 600.0f);
}

TE_TEST_CASE(InputRouter, PriorityOrderingAndConsumption)
{
    InputStateComponent state;

    TEArray<TEString> log;
    InputRouting::RegisterProcessor(state,
                                    MakeTestInputProcessor("Low", static_cast<int32>(EInputPriority::EditorViewport),
                                                           EInputConsumeResult::Unhandled, &log));
    InputRouting::RegisterProcessor(state, MakeTestInputProcessor("Mid", static_cast<int32>(EInputPriority::ClientUI),
                                                                  EInputConsumeResult::Consumed, &log));
    InputRouting::RegisterProcessor(state, MakeTestInputProcessor("High", static_cast<int32>(EInputPriority::System),
                                                                  EInputConsumeResult::Unhandled, &log));

    KeyPressedEvent e(Key::Space, false);
    const bool consumed = InputRouting::DispatchEvent(state, e);

    TE_CHECK(consumed);
    TE_CHECK_EQ(static_cast<int>(log.Num()), 2);
    TE_CHECK(log[0] == "High");
    TE_CHECK(log[1] == "Mid");

    // Disabled processor is skipped cleanly
    log.Clear();
    bool midEnabled = false;
    InputRouting::RegisterProcessor(state,
                                    MakeTestInputProcessor("Mid", static_cast<int32>(EInputPriority::ClientUI),
                                                           EInputConsumeResult::Consumed, &log, TENone, &midEnabled));
    KeyPressedEvent e2(Key::Space, false);
    TE_CHECK(!InputRouting::DispatchEvent(state, e2));
    TE_CHECK_EQ(static_cast<int>(log.Num()), 2);
    TE_CHECK(log[0] == "High");
    TE_CHECK(log[1] == "Low");

    // Dynamic unregister during dispatch is snapshot-safe
    log.Clear();
    InputProcessorDesc selfUnreg;
    selfUnreg.Name = "SelfUnreg";
    selfUnreg.Priority = static_cast<int32>(EInputPriority::System) + 10;
    selfUnreg.HandleEventFn = [&state, &log](Event &, const InputSurface &) -> EInputConsumeResult
    {
        log.Add("SelfUnreg");
        InputRouting::UnregisterProcessor(state, "SelfUnreg");
        return EInputConsumeResult::Unhandled;
    };
    InputRouting::RegisterProcessor(state, TEMove(selfUnreg));
    KeyPressedEvent e3(Key::Space, false);
    InputRouting::DispatchEvent(state, e3);
    TE_CHECK(!InputRouting::HasProcessor(state, "SelfUnreg"));
    TE_CHECK_EQ(static_cast<int>(log.Num()), 3);
    TE_CHECK(log[0] == "SelfUnreg");
}

TE_TEST_CASE(InputRouter, PolicyFoldingAndCaptureGating)
{
    InputStateComponent state;

    // Non-gameplay surface (Edit / Simulate)
    InputSurface editSurface;
    editSurface.Min = {0.0f, 0.0f};
    editSurface.Size = {1280.0f, 720.0f};
    editSurface.IsGameplayActive = false;
    InputRouting::SetActiveSurface(state, editSurface);

    TE_CHECK(!InputRouting::CanGameplayReceiveKeyboard(state));
    TE_CHECK(!InputRouting::CanGameplayReceiveMouse(state));
    TE_CHECK(InputRouting::CanEditorViewportReceiveInput(state));

    // Gameplay surface uncaptured
    InputSurface playSurface = editSurface;
    playSurface.IsGameplayActive = true;
    playSurface.IsCaptured = false;
    InputRouting::SetActiveSurface(state, playSurface);

    TE_CHECK(!InputRouting::CanGameplayReceiveKeyboard(state));
    TE_CHECK(!InputRouting::CanGameplayReceiveMouse(state));
    TE_CHECK(!InputRouting::CanEditorViewportReceiveInput(state));

    // Gameplay surface captured
    InputRouting::CaptureSurface(state);
    TE_CHECK(InputRouting::CanGameplayReceiveKeyboard(state));
    TE_CHECK(InputRouting::CanGameplayReceiveMouse(state));

    // Register UIOnly processor override
    InputPolicy uiPolicy;
    uiPolicy.AllowGameplayKeyboard = false;
    uiPolicy.AllowGameplayMouse = false;
    uiPolicy.IgnoreMoveInput = true;
    uiPolicy.IgnoreLookInput = true;
    uiPolicy.ShowCursor = true;
    InputRouting::RegisterProcessor(state,
                                    MakeTestInputProcessor("UIOnlyMock", static_cast<int32>(EInputPriority::ClientUI),
                                                           EInputConsumeResult::Unhandled, nullptr, uiPolicy));

    TE_CHECK(!InputRouting::CanGameplayReceiveKeyboard(state));
    TE_CHECK(!InputRouting::CanGameplayReceiveMouse(state));
    TE_CHECK(state.EffectivePolicy.IgnoreMoveInput);
    TE_CHECK(state.EffectivePolicy.IgnoreLookInput);

    // Per-frame consumption reset
    InputRouting::ConsumeKey(state, Key::W);
    InputRouting::ConsumeMouseButton(state, Mouse::ButtonLeft);
    TE_CHECK(InputRouting::IsKeyConsumed(state, Key::W));
    TE_CHECK(InputRouting::IsMouseButtonConsumed(state, Mouse::ButtonLeft));
    InputRouting::BeginFrame(state);
    TE_CHECK(!InputRouting::IsKeyConsumed(state, Key::W));
    TE_CHECK(!InputRouting::IsMouseButtonConsumed(state, Mouse::ButtonLeft));
}
