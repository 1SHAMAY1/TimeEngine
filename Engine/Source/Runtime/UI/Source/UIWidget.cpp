#include "PreRequisites.h"
#include "UIWidget.hpp"
#include "TScriptValue.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "Utils/TEFileSystem.hpp"

UIWidget::UIWidget(const TEString &id) : m_ID(id) {}

void UIWidget::AddChild(TERef<UIWidget> child)
{
    if (!child)
        return;

    child->m_Parent = shared_from_this();
    m_Children.Add(child);
}

void UIWidget::RemoveChild(TERef<UIWidget> child)
{
    if (!child)
        return;

    for (size_t i = 0; i < m_Children.Num(); ++i)
    {
        if (m_Children[i] == child)
        {
            m_Children[i]->m_Parent.reset();
            m_Children.RemoveAt(i);
            break;
        }
    }
}

void UIWidget::ClearChildren()
{
    for (auto &child : m_Children)
    {
        if (child)
            child->m_Parent.reset();
    }
    m_Children.Empty();
}

void UIWidget::Activate()
{
    if (m_IsActive)
        return;

    m_IsActive = true;
    NativeConstruct();
    if (OnActivated)
        OnActivated(this);

    // Auto activate children
    for (auto &child : m_Children)
    {
        if (child)
            child->Activate();
    }
}

void UIWidget::Deactivate()
{
    if (!m_IsActive)
        return;

    m_IsActive = false;
    NativeDestruct();
    if (OnDeactivated)
        OnDeactivated(this);

    // Auto deactivate children
    for (auto &child : m_Children)
    {
        if (child)
            child->Deactivate();
    }
}

void UIWidget::PushScreen(TERef<UIWidget> screen)
{
    if (!screen)
        return;

    // Deactivate current top screen if present
    if (!m_ScreenStack.empty())
    {
        auto top = m_ScreenStack[m_ScreenStack.Num() - 1];
        if (top)
            top->Deactivate();
    }

    m_ScreenStack.Add(screen);
    screen->m_Parent = shared_from_this();
    screen->Activate();
}

TERef<UIWidget> UIWidget::PopScreen()
{
    if (m_ScreenStack.empty())
        return nullptr;

    auto popped = m_ScreenStack[m_ScreenStack.Num() - 1];
    if (popped)
    {
        popped->Deactivate();
        popped->m_Parent.reset();
    }
    m_ScreenStack.RemoveAt(m_ScreenStack.Num() - 1);

    // Reactivate new top screen
    if (!m_ScreenStack.empty())
    {
        auto newTop = m_ScreenStack[m_ScreenStack.Num() - 1];
        if (newTop)
            newTop->Activate();
    }

    return popped;
}

TERef<UIWidget> UIWidget::GetActiveScreen() const
{
    if (m_ScreenStack.empty())
        return nullptr;
    return m_ScreenStack[m_ScreenStack.Num() - 1];
}

void UIWidget::ClearScreenStack()
{
    while (!m_ScreenStack.empty())
    {
        PopScreen();
    }
}

void UIWidget::DispatchEvent(const TEString &eventName, const TEArray<TScriptValue> &args)
{
    // Dispatch to registered TScript file interpreter if path is specified
    if (!m_TScriptPath.empty() && TEFileSystem::Exists(m_TScriptPath))
    {
        TEString source = TEFileSystem::ReadAllText(m_TScriptPath);
        if (!source.empty())
        {
            TScriptLexer lexer(source);
            auto tokens = lexer.Tokenize();
            TScriptParser parser(tokens);
            TScriptProgram program = parser.ParseProgram();
            if (!parser.HasError())
            {
                TScriptInterpreter runner;
                runner.LoadProgram(program);
                runner.DispatchReady();
            }
        }
    }
}

TERef<UIWidget> UIWidget::FindWidget(const TEString &id)
{
    if (m_ID == id)
        return shared_from_this();

    for (auto &child : m_Children)
    {
        if (child)
        {
            auto found = child->FindWidget(id);
            if (found)
                return found;
        }
    }

    for (auto &screen : m_ScreenStack)
    {
        if (screen)
        {
            auto found = screen->FindWidget(id);
            if (found)
                return found;
        }
    }

    return nullptr;
}

void UIWidget::Draw()
{
    if (!m_IsVisible)
        return;

    DrawSelf();

    // Render children
    for (auto &child : m_Children)
    {
        if (child && child->IsVisible())
        {
            child->Draw();
        }
    }

    // Render screen stack (active top screen)
    if (!m_ScreenStack.empty())
    {
        auto active = m_ScreenStack[m_ScreenStack.Num() - 1];
        if (active && active->IsVisible())
        {
            active->Draw();
        }
    }
}

void UIWidget::OnUpdate(float dt)
{
    if (!m_IsActive)
        return;

    NativeTick(dt);

    for (auto &child : m_Children)
    {
        if (child)
        {
            child->OnUpdate(dt);
        }
    }

    if (!m_ScreenStack.empty())
    {
        auto active = m_ScreenStack[m_ScreenStack.Num() - 1];
        if (active)
        {
            active->OnUpdate(dt);
        }
    }
}

static TEArray<TERef<UIWidget>> s_ViewportWidgets;

void UIWidget::AddToViewport(int zOrder)
{
    m_ZOrder = zOrder;
    m_IsInViewport = true;
    auto self = shared_from_this();
    for (size_t i = 0; i < s_ViewportWidgets.Num(); ++i)
    {
        if (s_ViewportWidgets[i] == self)
            return;
    }

    s_ViewportWidgets.Add(self);
    s_ViewportWidgets.StableSortBy([](const TERef<UIWidget> &a, const TERef<UIWidget> &b)
                                   { return a->GetZOrder() < b->GetZOrder(); });

    Activate();
}

void UIWidget::RemoveFromViewport()
{
    m_IsInViewport = false;
    auto self = shared_from_this();
    for (size_t i = 0; i < s_ViewportWidgets.Num(); ++i)
    {
        if (s_ViewportWidgets[i] == self)
        {
            s_ViewportWidgets.RemoveAt(i);
            break;
        }
    }

    Deactivate();
}

void UIWidget::DrawViewportWidgets()
{
    for (auto &widget : s_ViewportWidgets)
    {
        if (widget && widget->IsVisible())
        {
            widget->Draw();
        }
    }
}

void UIWidget::UpdateViewportWidgets(float dt)
{
    for (auto &widget : s_ViewportWidgets)
    {
        if (widget)
        {
            widget->OnUpdate(dt);
        }
    }
}

void UIWidget::ClearViewportWidgets() { s_ViewportWidgets.Clear(); }
