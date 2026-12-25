#include "PreRequisites.h"
#include "Editor/Viewport/GameViewportClient.hpp"
#include "InputRouter.hpp"
#include "Input.hpp"
#include "ShortcutManager.hpp"
#include "UIWidget.hpp"
#include "Events/KeyEvent.h"
#include "KeyCodes.hpp"

namespace
{
class CaptureReleaseProcessor : public IInputProcessor
{
public:
    virtual TEString GetName() const override { return "CaptureReleaseProcessor"; }
    virtual int32 GetPriority() const override { return static_cast<int32>(EInputPriority::System); }
    virtual bool IsEnabled() const override
    {
        const InputSurface &surface = InputRouter::Get().GetActiveSurface();
        return surface.IsGameplayActive && surface.IsCaptured;
    }

    virtual EInputConsumeResult OnEvent(Event &event, const InputSurface &surface) override
    {
        if (!surface.IsGameplayActive || !surface.IsCaptured)
            return EInputConsumeResult::Unhandled;

        bool handled = false;
        EventDispatcher dispatcher(event);
        dispatcher.Dispatch<KeyPressedEvent>(
            [&](KeyPressedEvent &e)
            {
                if (e.IsRepeat())
                    return false;

                KeyModifier mods = ShortcutManager::QueryCurrentModifiers();
                if (ShortcutManager::ProcessKeyPressed(e.GetKeyCode(), mods, "Global"))
                {
                    handled = true;
                    return true;
                }
                return false;
            });

        return handled ? EInputConsumeResult::Consumed : EInputConsumeResult::Unhandled;
    }
};
} // namespace

GameViewportClient::GameViewportClient(bool autoCapture) : m_AutoCapture(autoCapture) {}

GameViewportClient::~GameViewportClient()
{
    if (m_ShortcutRegistered)
    {
        ShortcutManager::RemoveListener("GameViewportClient");
        m_ShortcutRegistered = false;
    }
}

void GameViewportClient::RegisterReleaseShortcut()
{
    if (!ShortcutManager::HasShortcut(kReleaseCaptureShortcutID))
    {
        Shortcut sc;
        sc.ID = kReleaseCaptureShortcutID;
        sc.DisplayName = "Release Viewport Capture";
        sc.Category = "Viewport";
        sc.Context = "Global";
        sc.Key = Key::F1;
        sc.Modifiers = KeyModifier::Shift;
        ShortcutManager::RegisterShortcut(sc);
    }

    if (!m_ShortcutRegistered)
    {
        ShortcutManager::AddListener("GameViewportClient",
                                     [](const TEString &shortcutId)
                                     {
                                         if (shortcutId == kReleaseCaptureShortcutID &&
                                             InputRouter::Get().IsSurfaceCaptured())
                                         {
                                             InputRouter::Get().ReleaseSurfaceCapture();
                                             return true;
                                         }
                                         return false;
                                     });
        m_ShortcutRegistered = true;
    }
}

void GameViewportClient::OnActivate()
{
    RegisterReleaseShortcut();

    InputRouter &router = InputRouter::Get();
    router.RegisterProcessor(CreateRef<CaptureReleaseProcessor>());

    InputSurface surface = router.GetActiveSurface();
    surface.IsGameplayActive = true;
    surface.IsCaptured = m_AutoCapture;
    router.SetActiveSurface(surface);

    if (m_AutoCapture)
    {
        router.CaptureSurface();
    }
}

void GameViewportClient::OnDeactivate()
{
    InputRouter &router = InputRouter::Get();
    router.UnregisterProcessor("CaptureReleaseProcessor");
    router.ReleaseSurfaceCapture();

    InputSurface surface = router.GetActiveSurface();
    surface.IsGameplayActive = false;
    surface.IsCaptured = false;
    router.SetActiveSurface(surface);

    if (m_ShortcutRegistered)
    {
        ShortcutManager::RemoveListener("GameViewportClient");
        m_ShortcutRegistered = false;
    }
}

bool GameViewportClient::OnViewportClicked(const InputSurface &surface)
{
    if (!surface.IsGameplayActive)
        return false;

    if (!InputRouter::Get().IsSurfaceCaptured())
    {
        InputRouter::Get().CaptureSurface();
        InputRouter::Get().ConsumeMouseButton(Mouse::ButtonLeft);
        return true; // Consume initial capture click so it doesn't leak into gameplay
    }
    return false;
}

void GameViewportClient::OnRenderViewportOverlays(TimeGUIDrawList &dl, const InputSurface &surface)
{
    if (!surface.IsValid())
        return;

    const TEVector2 vpMin = surface.Min;
    const TEVector2 vpMax = surface.Min + surface.Size;

    // Subtle visual boundary indicator: green when captured, amber when uncaptured in PIE
    const uint32_t borderColor = surface.IsCaptured ? 0xCC38C172 : 0xCCF59E0B;
    dl.AddRect(vpMin, vpMax, borderColor, 0.0f, 0, 2.0f);

    const char *hintText =
        surface.IsCaptured ? "PLAYING (Shift+F1 or Esc to release cursor)" : "Click inside viewport to capture input";
    const TEVector2 badgePos(vpMin.x + 12.0f, vpMin.y + 10.0f);
    const TEVector2 textSize = TimeGUI::CalcTextSize(hintText);
    const TEVector2 badgeMax(badgePos.x + textSize.x + 16.0f, badgePos.y + textSize.y + 8.0f);

    dl.AddRectFilled(badgePos, badgeMax, 0xBB10141C, 4.0f);
    dl.AddText(TEVector2(badgePos.x + 8.0f, badgePos.y + 4.0f), borderColor, hintText);

    // Clip Client UI widgets to the viewport surface bounds
    dl.PushClipRect(vpMin, vpMax, true);
    TimeGUI::SetCursorScreenPos(vpMin);
    UIWidget::DrawViewportWidgets();
    dl.PopClipRect();
}
