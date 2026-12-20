#include "PreRequisites.h"
#include "UIWidget.hpp"
#include "TScriptValue.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "TEViewModel.hpp"
#include "Reflection/TEReflection.hpp"
#include "Utils/TEFileSystem.hpp"

UIWidget::UIWidget(const TEString &id) : m_ID(id) {}

UIWidget::~UIWidget()
{
    for (size_t i = 0; i < m_ViewModelListenerHandles.Num(); ++i)
        TEReflectedDelegateHub::Get().Unbind(m_ViewModelListenerHandles[i]);
    m_ViewModelListenerHandles.Clear();
    TEReflectedDelegateHub::Get().ClearForInstance(this);
}

void UIWidget::BindScript(const TEString &tscriptPath)
{
    if (m_TScriptPath == tscriptPath && m_CachedInterpreter)
        return;
    m_TScriptPath = tscriptPath;
    m_CachedScriptPath = "";
    m_CachedInterpreter = nullptr;
    if (tscriptPath.IsEmpty() || !TEFileSystem::Exists(tscriptPath))
        return;

    TEString source = TEFileSystem::ReadAllText(tscriptPath);
    if (source.IsEmpty())
        return;
    TScriptLexer lexer(source);
    auto tokens = lexer.Tokenize();
    TScriptParser parser(tokens);
    TScriptProgram program = parser.ParseProgram();
    if (!parser.HasError())
    {
        auto interp = CreateRef<TScriptInterpreter>();
        interp->LoadProgram(program);
        interp->DispatchReady();
        m_CachedInterpreter = interp;
        m_CachedScriptPath = tscriptPath;
    }
}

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
    // 1. Broadcast to unified reflected delegate listeners (C++ and TScript)
    TESpan<const TScriptValue> argSpan(args.Data(), args.Num());
    TEReflectedDelegateHub::Get().Broadcast(this, eventName, argSpan);

    // 2. Lazily cache interpreter once per script path (zero re-lex/re-parse on clicks)
    if (!m_TScriptPath.IsEmpty() && (!m_CachedInterpreter || m_CachedScriptPath != m_TScriptPath))
    {
        BindScript(m_TScriptPath);
    }
    if (m_CachedInterpreter)
    {
        if (m_CachedInterpreter->HasFunction(eventName))
            m_CachedInterpreter->CallFunction(eventName, argSpan);
    }
}

uint64_t UIWidget::BindWidgetEvent(const TEString &widgetId, const TEString &delegateName, const TEString &handlerFn)
{
    TERef<UIWidget> target = widgetId.IsEmpty() ? shared_from_this() : FindWidget(widgetId);
    if (!target)
        return 0;
    if (!m_TScriptPath.IsEmpty() && (!m_CachedInterpreter || m_CachedScriptPath != m_TScriptPath))
        BindScript(m_TScriptPath);
    if (!m_CachedInterpreter)
        return 0;
    return m_CachedInterpreter->BindDelegate(target.get(), delegateName, handlerFn);
}

void UIWidget::SetViewModel(TERef<TEViewModel> vm)
{
    for (size_t i = 0; i < m_ViewModelListenerHandles.Num(); ++i)
        TEReflectedDelegateHub::Get().Unbind(m_ViewModelListenerHandles[i]);
    m_ViewModelListenerHandles.Clear();

    m_ViewModel = vm;
    if (m_ViewModel)
    {
        TEWeakRef<UIWidget> weakSelf = shared_from_this();
        uint64_t h = TEReflectedDelegateHub::Get().Bind(
            m_ViewModel.get(), "OnFieldChanged",
            [weakSelf](TESpan<const TScriptValue> args)
            {
                if (auto self = weakSelf.lock())
                {
                    if (args.size() > 0)
                    {
                        TEString changedField = args[0].ToString();
                        TERef<TEViewModel> activeVM = self->GetViewModel();
                        if (!activeVM)
                            return;
                        for (size_t i = 0; i < self->m_Bindings.Num(); ++i)
                        {
                            if (self->m_Bindings[i].SourceField == changedField)
                            {
                                self->SetReflectedProperty(self->m_Bindings[i].TargetProperty,
                                                           activeVM->GetFieldValue(changedField));
                            }
                        }
                    }
                    else
                    {
                        self->SyncBindingsFromViewModel();
                    }
                }
            });
        if (h != 0)
            m_ViewModelListenerHandles.Add(h);
        SyncBindingsFromViewModel();
    }
}

TERef<TEViewModel> UIWidget::GetViewModel() const
{
    if (m_ViewModel)
        return m_ViewModel;
    if (auto parent = m_Parent.lock())
        return parent->GetViewModel();
    return nullptr;
}

void UIWidget::AddBinding(const UIBindingEntry &binding)
{
    m_Bindings.Add(binding);
    if (auto vm = GetViewModel())
    {
        SetReflectedProperty(binding.TargetProperty, vm->GetFieldValue(binding.SourceField));
    }
}

void UIWidget::SyncBindingsFromViewModel()
{
    TERef<TEViewModel> vm = GetViewModel();
    if (!vm)
        return;
    for (size_t i = 0; i < m_Bindings.Num(); ++i)
    {
        SetReflectedProperty(m_Bindings[i].TargetProperty, vm->GetFieldValue(m_Bindings[i].SourceField));
    }
}

void UIWidget::SetReflectedProperty(const TEString &propName, const TScriptValue &val)
{
    if (propName == "Visible")
        m_IsVisible = val.IsBool() ? val.AsBool() : (val.AsNumber() != 0.0);
    else if (propName == "Enabled")
        m_IsEnabled = val.IsBool() ? val.AsBool() : (val.AsNumber() != 0.0);
    else if (propName == "Size" && val.IsVec2())
        m_Size = val.AsVec2();
    else if (propName == "Position" && val.IsVec2())
        m_Position = val.AsVec2();
}

void UIWidget::DrawDebugOverlay(TimeGUIDrawList &dl, const TEVector2 &minPos, const TEVector2 &maxPos) const
{
    dl.AddRect(minPos, maxPos, TIMEGUI_COL32(80, 210, 255, 210), 0.0f, 0, 1.2f);
    float w = maxPos.x - minPos.x;
    float h = maxPos.y - minPos.y;
    TEString tag = (m_ID.IsEmpty() ? GetWidgetTypeName() : (m_ID + " [" + GetWidgetTypeName() + "]")) +
                   "  " + TEString::FromInt(static_cast<int>(w)) + "x" + TEString::FromInt(static_cast<int>(h));
    dl.AddText(TEVector2(minPos.x + 3.0f, minPos.y + 2.0f), TIMEGUI_COL32(130, 235, 255, 240), tag.c_str());

    // Pivot / Alignment marker
    TEVector2 pivot(minPos.x + w * m_CanvasSlot.Alignment.x, minPos.y + h * m_CanvasSlot.Alignment.y);
    dl.AddCircleFilled(pivot, 3.0f, TIMEGUI_COL32(255, 210, 60, 235), 8);

    // Anchor indicator lines
    const auto &aMin = m_CanvasSlot.Anchors.Minimum;
    const auto &aMax = m_CanvasSlot.Anchors.Maximum;
    if (aMin.x != 0.0f || aMin.y != 0.0f || aMax.x != 0.0f || aMax.y != 0.0f)
    {
        dl.AddLine(TEVector2(minPos.x, minPos.y - 6.0f), TEVector2(minPos.x, minPos.y), TIMEGUI_COL32(80, 240, 140, 200), 1.0f);
        dl.AddLine(TEVector2(minPos.x - 6.0f, minPos.y), TEVector2(minPos.x, minPos.y), TIMEGUI_COL32(80, 240, 140, 200), 1.0f);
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
