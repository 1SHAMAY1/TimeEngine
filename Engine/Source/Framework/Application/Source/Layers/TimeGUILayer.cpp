#include "PreRequisites.h"
#include "Layers/TimeGUILayer.hpp"
#include "Application.hpp"
#include "Log.h"
#include "TimeGUI.hpp"
#include "Events/KeyEvent.h"
#include "Events/MouseEvent.h"
#include "Events/ApplicationEvent.h"

TimeGUILayer::TimeGUILayer(const TEString &name) : m_Name(name) {}

TimeGUILayer::~TimeGUILayer() {}

AppScreenComponent TimeGUILayer::BuildScreen(TERef<TimeGUILayer> self)
{
    if (!self)
        self = CreateRef<TimeGUILayer>();

    AppScreenComponent screen;
    screen.Id = "TimeGUILayer";
    screen.Priority = 1000;
    screen.IsOverlay = true;
    screen.OnAttachFn = [self]() { self->OnAttach(); };
    screen.OnDetachFn = [self]() { self->OnDetach(); };
    screen.OnTimeGUIRenderFn = [self]() { self->OnTimeGUIRender(); };
    screen.OnEventFn = [self](Event &e) { self->OnEvent(e); };
    return screen;
}

void TimeGUILayer::OnAttach()
{
    if (m_Initialized)
    {
        TE_CORE_WARN("TimeGUILayer already initialized. Skipping.");
        return;
    }
    m_Initialized = true;

    TE_CORE_INFO("Initializing TimeGUI Layer...");
    Application &app = Application::Get();
    void *window = app.GetWindow().GetNativeWindow();
    if (!window)
    {
        TE_CORE_CRITICAL("Native window handle is null!");
        return;
    }

    if (!TimeGUI::Init(window))
    {
        TE_CORE_CRITICAL("TimeGUI::Init failed!");
        return;
    }

    if (!TimeGUI::InitRenderBackend())
    {
        TE_CORE_CRITICAL("TimeGUI::InitRenderBackend failed!");
        return;
    }

    TE_CORE_INFO("TimeGUI Layer initialized (ForgeUI).");
}

void TimeGUILayer::OnDetach()
{
    TimeGUI::Shutdown();
    m_Initialized = false;
}

void TimeGUILayer::Begin()
{
    Application &app = Application::Get();
    TimeGUI::BeginFrame(app.GetWindow().GetWidth(), app.GetWindow().GetHeight());
}

void *TimeGUILayer::End()
{
    Application &app = Application::Get();
    return TimeGUI::EndFrame(app.GetWindow().GetWidth(), app.GetWindow().GetHeight());
}

void TimeGUILayer::OnEvent(Event &e)
{
    if (e.IsInCategory(EventCategoryInput) || e.GetEventType() == EventType::WindowResize)
        TimeGUI::RequestRedraw();

    EventDispatcher dispatcher(e);
    dispatcher.Dispatch<KeyPressedEvent>(
        [](KeyPressedEvent &ev)
        {
            TimeGUI::OnKeyEvent(static_cast<uint16_t>(ev.GetKeyCode()), true);
            return TimeGUI::WantCaptureKeyboard();
        });
    dispatcher.Dispatch<KeyReleasedEvent>(
        [](KeyReleasedEvent &ev)
        {
            TimeGUI::OnKeyEvent(static_cast<uint16_t>(ev.GetKeyCode()), false);
            return TimeGUI::WantCaptureKeyboard();
        });
    dispatcher.Dispatch<KeyTypedEvent>(
        [](KeyTypedEvent &ev)
        {
            TimeGUI::OnCharEvent(static_cast<uint32_t>(ev.GetKeyCode()));
            return TimeGUI::WantCaptureKeyboard();
        });
    dispatcher.Dispatch<MouseButtonPressedEvent>([](MouseButtonPressedEvent &) { return TimeGUI::WantCaptureMouse(); });
    dispatcher.Dispatch<MouseButtonReleasedEvent>([](MouseButtonReleasedEvent &)
                                                  { return TimeGUI::WantCaptureMouse(); });
    dispatcher.Dispatch<MouseScrolledEvent>([](MouseScrolledEvent &) { return TimeGUI::WantCaptureMouse(); });
}

void TimeGUILayer::OnTimeGUIRender() {}
