#include "PreRequisites.h"
#include "ClientUINavigationProcessor.hpp"
#include "InputRouter.hpp"
#include "Input.hpp"
#include "Events/KeyEvent.h"
#include "Events/MouseEvent.h"

bool ClientUINavigationProcessor::IsEnabled() const
{
    return InputRouter::Get().GetActiveSurface().IsGameplayActive;
}

TERef<UIWidget> ClientUINavigationProcessor::FindTopmostActiveRoot() const
{
    const auto &widgets = UIWidget::GetViewportWidgets();
    for (size_t i = widgets.Num(); i > 0; --i)
    {
        const auto &w = widgets[i - 1];
        if (!w || !w->IsVisible() || !w->IsActive())
            continue;

        if (auto topScreen = w->GetActiveScreen())
            return topScreen;
        return w;
    }
    return nullptr;
}

TEOption<InputPolicy> ClientUINavigationProcessor::GetInputPolicy() const
{
    const auto &widgets = UIWidget::GetViewportWidgets();
    for (size_t i = widgets.Num(); i > 0; --i)
    {
        const auto &w = widgets[i - 1];
        if (!w || !w->IsVisible() || !w->IsActive())
            continue;

        TERef<UIWidget> effective = w->GetActiveScreen() ? w->GetActiveScreen() : w;
        if (!effective)
            continue;

        const UIInputConfig &cfg = effective->GetInputConfig();
        if (!cfg.HasExplicitConfig && !effective->IsModal())
            continue;

        InputPolicy policy;
        if (effective->IsModal() && !cfg.HasExplicitConfig)
        {
            policy.AllowGameplayKeyboard = false;
            policy.AllowGameplayMouse = false;
            policy.IgnoreMoveInput = true;
            policy.IgnoreLookInput = true;
            policy.CursorLockMode = ECursorLockMode::None;
            policy.ShowCursor = true;
            return policy;
        }

        switch (cfg.InputMode)
        {
        case EUIInputMode::UIOnly:
            policy.AllowGameplayKeyboard = false;
            policy.AllowGameplayMouse = false;
            break;
        case EUIInputMode::GameAndUI:
            policy.AllowGameplayKeyboard = true;
            policy.AllowGameplayMouse = true;
            break;
        case EUIInputMode::GameOnly:
        default:
            policy.AllowGameplayKeyboard = true;
            policy.AllowGameplayMouse = true;
            break;
        }

        policy.IgnoreMoveInput = cfg.IgnoreMoveInput;
        policy.IgnoreLookInput = cfg.IgnoreLookInput;
        policy.CursorLockMode = cfg.CursorLockMode;
        policy.ShowCursor = cfg.ShowCursor;
        return policy;
    }

    return TENone;
}

void ClientUINavigationProcessor::SetFocusedWidget(TERef<UIWidget> widget)
{
    if (auto prev = m_FocusedWidget.lock())
    {
        if (prev == widget)
            return;
        prev->SetFocused(false);
    }

    m_FocusedWidget = widget;
    if (widget)
    {
        widget->SetFocused(true);
    }
}

void ClientUINavigationProcessor::CollectFocusableWidgets(const TERef<UIWidget> &root,
                                                          TEArray<TERef<UIWidget>> &out) const
{
    if (!root || !root->IsVisible() || !root->IsEnabled())
        return;

    if (root->IsFocusable())
    {
        out.Add(root);
    }

    for (const auto &child : root->GetChildren())
    {
        CollectFocusableWidgets(child, out);
    }
}

bool ClientUINavigationProcessor::HandleNavigationKey(KeyCode key, bool shiftHeld)
{
    TERef<UIWidget> root = FindTopmostActiveRoot();
    if (!root)
        return false;

    // Back / Escape pops active screen when auto-handle is enabled
    if (key == Key::Escape)
    {
        const auto &widgets = UIWidget::GetViewportWidgets();
        for (size_t i = widgets.Num(); i > 0; --i)
        {
            const auto &w = widgets[i - 1];
            if (!w || !w->IsVisible() || !w->IsActive())
                continue;

            if (auto activeScreen = w->GetActiveScreen())
            {
                if (activeScreen->DoesAutoHandleBackButton())
                {
                    w->PopScreen();
                    SetFocusedWidget(nullptr);
                    InputRouter::Get().ConsumeKey(key);
                    return true;
                }
            }
            else if (w->IsModal() && w->DoesAutoHandleBackButton())
            {
                w->RemoveFromViewport();
                SetFocusedWidget(nullptr);
                InputRouter::Get().ConsumeKey(key);
                return true;
            }
        }
        return false;
    }

    TEArray<TERef<UIWidget>> focusables;
    CollectFocusableWidgets(root, focusables);
    if (focusables.IsEmpty())
        return false;

    focusables.StableSortBy([](const TERef<UIWidget> &a, const TERef<UIWidget> &b)
                            { return a->GetTabIndex() < b->GetTabIndex(); });

    int currentIndex = -1;
    TERef<UIWidget> current = m_FocusedWidget.lock();
    for (size_t i = 0; i < focusables.Num(); ++i)
    {
        if (focusables[i] == current)
        {
            currentIndex = static_cast<int>(i);
            break;
        }
    }

    if (key == Key::Tab || key == Key::Down || key == Key::Right || key == Key::Up || key == Key::Left)
    {
        const bool backwards = (key == Key::Up || key == Key::Left || (key == Key::Tab && shiftHeld));
        const int count = static_cast<int>(focusables.Num());
        int nextIndex = 0;
        if (currentIndex >= 0)
        {
            nextIndex = backwards ? (currentIndex - 1 + count) % count : (currentIndex + 1) % count;
        }
        else if (backwards)
        {
            nextIndex = count - 1;
        }

        SetFocusedWidget(focusables[static_cast<size_t>(nextIndex)]);
        InputRouter::Get().ConsumeKey(key);
        return true;
    }

    if ((key == Key::Enter || key == Key::Space) && current && current->IsEnabled())
    {
        current->OnClicked.Broadcast(current.get());
        current->DispatchEvent("OnClicked");
        InputRouter::Get().ConsumeKey(key);
        return true;
    }

    return false;
}

TERef<UIWidget> ClientUINavigationProcessor::HitTestWidgets(const TERef<UIWidget> &root, const TEVector2 &localPos,
                                                            const TEVector2 &parentSize) const
{
    if (!root || !root->IsVisible() || !root->IsEnabled())
        return nullptr;

    TEVector4 rect = root->GetResolvedLayout(parentSize);
    TEVector2 minPos = {rect.x, rect.y};
    TEVector2 size = {rect.z, rect.w};
    if (size.x <= 0.0f && size.y <= 0.0f)
    {
        minPos = root->GetPosition();
        size = root->GetSize();
    }

    const auto &children = root->GetChildren();
    for (size_t i = children.Num(); i > 0; --i)
    {
        if (auto hit = HitTestWidgets(children[i - 1], localPos, size.x > 0.0f ? size : parentSize))
            return hit;
    }

    if (size.x > 0.0f && size.y > 0.0f)
    {
        const bool inside = localPos.x >= minPos.x && localPos.x <= (minPos.x + size.x) && localPos.y >= minPos.y &&
                            localPos.y <= (minPos.y + size.y);
        if (inside && (root->IsFocusable() || root->IsModal()))
            return root;
    }

    return nullptr;
}

bool ClientUINavigationProcessor::HandleMouseButton(MouseCode button, const InputSurface &surface)
{
    if (!surface.IsValid())
        return false;

    auto [rx, ry] = Input::GetMousePosition();
    TEVector2 rawPos(rx, ry);
    if (!surface.ContainsPoint(rawPos))
        return false;

    TEVector2 localPos = surface.ScreenToLocal(rawPos);
    const auto &widgets = UIWidget::GetViewportWidgets();
    for (size_t i = widgets.Num(); i > 0; --i)
    {
        const auto &w = widgets[i - 1];
        if (!w || !w->IsVisible() || !w->IsActive())
            continue;

        TERef<UIWidget> root = w->GetActiveScreen() ? w->GetActiveScreen() : w;
        if (auto hit = HitTestWidgets(root, localPos, surface.Size))
        {
            if (auto prevHover = m_HoveredWidget.lock(); prevHover && prevHover != hit)
            {
                prevHover->OnUnhovered.Broadcast(prevHover.get());
            }
            m_HoveredWidget = hit;
            hit->OnHovered.Broadcast(hit.get());

            if (hit->IsFocusable())
                SetFocusedWidget(hit);

            hit->OnClicked.Broadcast(hit.get());
            hit->DispatchEvent("OnClicked");
            InputRouter::Get().ConsumeMouseButton(button);
            return true;
        }

        if (root->IsModal())
        {
            // Modal widget swallows clicks inside the viewport
            InputRouter::Get().ConsumeMouseButton(button);
            return true;
        }
    }

    return false;
}

EInputConsumeResult ClientUINavigationProcessor::OnEvent(Event &event, const InputSurface &surface)
{
    bool handled = false;
    EventDispatcher dispatcher(event);

    dispatcher.Dispatch<KeyPressedEvent>(
        [&](KeyPressedEvent &e)
        {
            if (e.IsRepeat())
                return false;
            const bool shiftHeld = Input::IsKeyPressed(Key::LeftShift) || Input::IsKeyPressed(Key::RightShift);
            handled = HandleNavigationKey(e.GetKeyCode(), shiftHeld);
            return handled;
        });

    if (handled)
        return EInputConsumeResult::Consumed;

    dispatcher.Dispatch<MouseButtonPressedEvent>(
        [&](MouseButtonPressedEvent &e)
        {
            handled = HandleMouseButton(e.GetMouseButton(), surface);
            return handled;
        });

    return handled ? EInputConsumeResult::Consumed : EInputConsumeResult::Unhandled;
}
