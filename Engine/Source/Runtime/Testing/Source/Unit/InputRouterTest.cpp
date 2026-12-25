#include "PreRequisites.h"
#include "IInputProcessor.hpp"
#include "InputRouter.hpp"
#include "Events/KeyEvent.h"
#include "KeyCodes.hpp"
#include "MouseCodes.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

namespace
{
class MockInputProcessor : public IInputProcessor
{
public:
    MockInputProcessor(const TEString &name, int32 priority, EInputConsumeResult result, TEArray<TEString> *log)
        : m_Name(name), m_Priority(priority), m_Result(result), m_Log(log)
    {
    }

    void SetPolicy(const InputPolicy &policy) { m_Policy = policy; }
    void SetEnabled(bool enabled) { m_Enabled = enabled; }

    virtual TEString GetName() const override { return m_Name; }
    virtual int32 GetPriority() const override { return m_Priority; }
    virtual bool IsEnabled() const override { return m_Enabled; }
    virtual TEOption<InputPolicy> GetInputPolicy() const override { return m_Policy; }

    virtual EInputConsumeResult OnEvent(Event &event, const InputSurface &surface) override
    {
        (void)event;
        (void)surface;
        if (m_Log)
            m_Log->Add(m_Name);
        return m_Result;
    }

private:
    TEString m_Name;
    int32 m_Priority = 0;
    EInputConsumeResult m_Result = EInputConsumeResult::Unhandled;
    TEOption<InputPolicy> m_Policy;
    bool m_Enabled = true;
    TEArray<TEString> *m_Log = nullptr;
};
} // namespace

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
    InputRouter &router = InputRouter::Get();
    router.Reset();

    TEArray<TEString> log;
    auto low = CreateRef<MockInputProcessor>("Low", static_cast<int32>(EInputPriority::EditorViewport),
                                             EInputConsumeResult::Unhandled, &log);
    auto mid = CreateRef<MockInputProcessor>("Mid", static_cast<int32>(EInputPriority::ClientUI),
                                             EInputConsumeResult::Consumed, &log);
    auto high = CreateRef<MockInputProcessor>("High", static_cast<int32>(EInputPriority::System),
                                              EInputConsumeResult::Unhandled, &log);

    router.RegisterProcessor(low);
    router.RegisterProcessor(mid);
    router.RegisterProcessor(high);

    KeyPressedEvent e(Key::Space, false);
    const bool consumed = router.DispatchEvent(e);

    TE_CHECK(consumed);
    TE_CHECK_EQ(static_cast<int>(log.Num()), 2);
    TE_CHECK(log[0] == "High");
    TE_CHECK(log[1] == "Mid");

    router.Reset();
}

TE_TEST_CASE(InputRouter, PolicyFoldingAndCaptureGating)
{
    InputRouter &router = InputRouter::Get();
    router.Reset();

    // Non-gameplay surface (Edit / Simulate)
    InputSurface editSurface;
    editSurface.Min = {0.0f, 0.0f};
    editSurface.Size = {1280.0f, 720.0f};
    editSurface.IsGameplayActive = false;
    router.SetActiveSurface(editSurface);

    TE_CHECK(!router.CanGameplayReceiveKeyboard());
    TE_CHECK(!router.CanGameplayReceiveMouse());
    TE_CHECK(router.CanEditorViewportReceiveInput());

    // Gameplay surface uncaptured
    InputSurface playSurface = editSurface;
    playSurface.IsGameplayActive = true;
    playSurface.IsCaptured = false;
    router.SetActiveSurface(playSurface);

    TE_CHECK(!router.CanGameplayReceiveKeyboard());
    TE_CHECK(!router.CanGameplayReceiveMouse());
    TE_CHECK(!router.CanEditorViewportReceiveInput());

    // Gameplay surface captured
    router.CaptureSurface();
    TE_CHECK(router.CanGameplayReceiveKeyboard());
    TE_CHECK(router.CanGameplayReceiveMouse());

    // Register UIOnly processor override
    auto uiProc = CreateRef<MockInputProcessor>("UIOnlyMock", static_cast<int32>(EInputPriority::ClientUI),
                                                EInputConsumeResult::Unhandled, nullptr);
    InputPolicy uiPolicy;
    uiPolicy.AllowGameplayKeyboard = false;
    uiPolicy.AllowGameplayMouse = false;
    uiPolicy.IgnoreMoveInput = true;
    uiPolicy.IgnoreLookInput = true;
    uiPolicy.ShowCursor = true;
    uiProc->SetPolicy(uiPolicy);
    router.RegisterProcessor(uiProc);

    TE_CHECK(!router.CanGameplayReceiveKeyboard());
    TE_CHECK(!router.CanGameplayReceiveMouse());
    TE_CHECK(router.GetEffectivePolicy().IgnoreMoveInput);
    TE_CHECK(router.GetEffectivePolicy().IgnoreLookInput);

    // Per-frame consumption reset
    router.ConsumeKey(Key::W);
    router.ConsumeMouseButton(Mouse::ButtonLeft);
    TE_CHECK(router.IsKeyConsumed(Key::W));
    TE_CHECK(router.IsMouseButtonConsumed(Mouse::ButtonLeft));
    router.BeginFrame();
    TE_CHECK(!router.IsKeyConsumed(Key::W));
    TE_CHECK(!router.IsMouseButtonConsumed(Mouse::ButtonLeft));

    router.Reset();
}
