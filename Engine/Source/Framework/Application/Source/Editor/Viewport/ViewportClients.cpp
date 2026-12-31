#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "InputRouting.hpp"
#include "Input.hpp"
#include "ShortcutManager.hpp"
#include "SceneManager.hpp"
#include "UI/UISystems.hpp"
#include "Events/KeyEvent.h"
#include "KeyCodes.hpp"

static const char *kReleaseCaptureShortcutID = "Viewport_ReleaseCapture";
static bool s_GameViewportShortcutRegistered = false;

static InputProcessorDesc BuildCaptureReleaseProcessorDesc()
{
    InputProcessorDesc desc;
    desc.Name = "CaptureReleaseProcessor";
    desc.Priority = static_cast<int32>(EInputPriority::System);
    desc.EnabledFn = []()
    {
        const InputSurface &surface = InputRouting::GetActiveSurface();
        return surface.IsGameplayActive && surface.IsCaptured;
    };
    desc.HandleEventFn = [](Event &event, const InputSurface &surface) -> EInputConsumeResult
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
    };
    return desc;
}

static void RegisterGameViewportReleaseShortcut()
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

    if (!s_GameViewportShortcutRegistered)
    {
        ShortcutManager::AddListener("GameViewport",
                                     [](const TEString &shortcutId)
                                     {
                                         if (shortcutId == kReleaseCaptureShortcutID &&
                                             InputRouting::IsSurfaceCaptured())
                                         {
                                             InputRouting::ReleaseSurfaceCapture();
                                             return true;
                                         }
                                         return false;
                                     });
        s_GameViewportShortcutRegistered = true;
    }
}

static ViewportClientDesc BuildEditorViewportClientDesc()
{
    ViewportClientDesc desc;
    desc.Id = "EditorViewport";
    desc.AutoCapture = false;
    desc.IsGameplayViewport = false;
    desc.WantsEditorGrid = true;
    desc.WantsEditorGizmos = true;
    desc.WantsEditorOverlays = true;
    desc.OnActivateFn = []() { InputRouting::ReleaseSurfaceCapture(); };
    return desc;
}

static ViewportClientDesc BuildGameViewportClientDesc()
{
    ViewportClientDesc desc;
    desc.Id = "GameViewport";
    desc.AutoCapture = false;
    desc.IsGameplayViewport = true;
    desc.WantsEditorGrid = false;
    desc.WantsEditorGizmos = false;
    desc.WantsEditorOverlays = false;
    desc.OnActivateFn = []()
    {
        RegisterGameViewportReleaseShortcut();

        InputRouting::RegisterProcessor(BuildCaptureReleaseProcessorDesc());

        InputSurface surface = InputRouting::GetActiveSurface();
        surface.IsGameplayActive = true;
        surface.IsCaptured = false;
        InputRouting::SetActiveSurface(surface);
    };
    desc.OnDeactivateFn = []()
    {
        InputRouting::UnregisterProcessor("CaptureReleaseProcessor");
        InputRouting::ReleaseSurfaceCapture();

        InputSurface surface = InputRouting::GetActiveSurface();
        surface.IsGameplayActive = false;
        surface.IsCaptured = false;
        InputRouting::SetActiveSurface(surface);

        if (s_GameViewportShortcutRegistered)
        {
            ShortcutManager::RemoveListener("GameViewport");
            s_GameViewportShortcutRegistered = false;
        }
    };
    desc.OnViewportClickFn = [](const InputSurface &surface) -> bool
    {
        if (!surface.IsGameplayActive)
            return false;

        if (!InputRouting::IsSurfaceCaptured())
        {
            InputRouting::CaptureSurface();
            InputRouting::ConsumeMouseButton(Mouse::ButtonLeft);
            return true;
        }
        return false;
    };
    desc.OnOverlayFn = [](UIDrawList &dl, const InputSurface &surface)
    {
        if (!surface.IsValid())
            return;

        const TEVector2 vpMin = surface.Min;
        const TEVector2 vpMax = surface.Min + surface.Size;

        const TEColor borderColor =
            surface.IsCaptured ? TEColor::FromRGBA8(56, 193, 114, 204) : TEColor::FromRGBA8(245, 158, 11, 204);
        dl.AddRect(vpMin, vpMax, borderColor, 0.0f, 2.0f);

        const char *hintText = surface.IsCaptured ? "PLAYING (Shift+F1 or Esc to release cursor)"
                                                  : "Click inside viewport to capture input";
        const TEVector2 badgePos(vpMin.x + 12.0f, vpMin.y + 10.0f);
        const TEVector2 textSize = TimeGUI::CalcTextSize(hintText);
        const TEVector2 badgeMax(badgePos.x + textSize.x + 16.0f, badgePos.y + textSize.y + 8.0f);

        dl.AddRectFilled(badgePos, badgeMax, TEColor::FromRGBA8(16, 20, 28, 187), 4.0f);
        dl.AddText(TEVector2(badgePos.x + 8.0f, badgePos.y + 4.0f), hintText, borderColor);

        const UIRect pieRect{vpMin.x, vpMin.y, surface.Size.x, surface.Size.y};
        if (auto activeScene = SceneManager::Get().GetActiveScene())
            UISystemPipeline::Render(*activeScene, pieRect);
    };
    return desc;
}

TE_REGISTER_VIEWPORT_CLIENT(EditorViewport, BuildEditorViewportClientDesc);
TE_REGISTER_VIEWPORT_CLIENT(GameViewport, BuildGameViewportClientDesc);
