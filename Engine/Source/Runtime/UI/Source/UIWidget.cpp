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
    for (const auto &[k, handle] : m_NamedVMHandles)
        TEReflectedDelegateHub::Get().Unbind(handle);
    m_NamedVMHandles.Clear();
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
        uint64_t h =
            TEReflectedDelegateHub::Get().Bind(m_ViewModel.get(), "OnFieldChanged",
                                               [weakSelf](TESpan<const TScriptValue> args)
                                               {
                                                   if (auto self = weakSelf.lock())
                                                   {
                                                       if (args.size() > 0)
                                                           self->NotifyBoundFieldChanged(args[0].ToString(), "");
                                                       else
                                                           self->SyncBindingsFromViewModel();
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

void UIWidget::BindViewModel(const TEString &vmName, TERef<TEViewModel> vm)
{
    if (vmName.IsEmpty())
        return;
    RemoveViewModel(vmName);
    if (!vm)
        return;

    m_NamedViewModels[vmName] = vm;
    TEWeakRef<UIWidget> weakSelf = shared_from_this();
    uint64_t h =
        TEReflectedDelegateHub::Get().Bind(vm.get(), "OnFieldChanged",
                                           [weakSelf, vmName](TESpan<const TScriptValue> args)
                                           {
                                               if (auto self = weakSelf.lock())
                                               {
                                                   if (args.size() > 0)
                                                       self->NotifyBoundFieldChanged(args[0].ToString(), vmName);
                                                   else
                                                       self->SyncBindingsFromViewModel();
                                               }
                                           });
    if (h != 0)
        m_NamedVMHandles[vmName] = h;
    SyncBindingsFromViewModel();
}

TERef<TEViewModel> UIWidget::GetNamedViewModel(const TEString &vmName) const
{
    if (const TERef<TEViewModel> *found = m_NamedViewModels.Find(vmName))
        return *found;
    if (auto parent = m_Parent.lock())
        return parent->GetNamedViewModel(vmName);
    return nullptr;
}

void UIWidget::RemoveViewModel(const TEString &vmName)
{
    if (const uint64_t *handle = m_NamedVMHandles.Find(vmName))
    {
        TEReflectedDelegateHub::Get().Unbind(*handle);
        m_NamedVMHandles.Remove(vmName);
    }
    m_NamedViewModels.Remove(vmName);
}

TScriptValue UIWidget::ApplyBindingOp(const UIBindingEntry &binding, const TScriptValue &rawVal)
{
    switch (binding.Op)
    {
    case EUIBindingOp::Direct:
        return rawVal;
    case EUIBindingOp::ToText:
        return TScriptValue::String(rawVal.ToString());
    case EUIBindingOp::FormatText:
    {
        TEString fmt = binding.FormatParam.IsEmpty() ? TEString("{0}") : binding.FormatParam;
        return TScriptValue::String(fmt.Replace("{0}", rawVal.ToString()));
    }
    case EUIBindingOp::InvertBool:
    {
        bool b = rawVal.IsBool() ? rawVal.AsBool() : (rawVal.AsNumber() != 0.0);
        return TScriptValue::Bool(!b);
    }
    case EUIBindingOp::BoolToVisible:
    {
        bool b = rawVal.IsBool() ? rawVal.AsBool() : (rawVal.AsNumber() != 0.0);
        return TScriptValue::Bool(b);
    }
    case EUIBindingOp::Normalize:
    {
        float denom = (Abs(binding.ParamA) > 0.0001f) ? binding.ParamA : 100.0f;
        return TScriptValue::Number(Clamp(static_cast<float>(rawVal.AsNumber()) / denom, 0.0f, 1.0f));
    }
    case EUIBindingOp::Negate:
        return TScriptValue::Number(-rawVal.AsNumber());
    case EUIBindingOp::ScaleOffset:
        return TScriptValue::Number(rawVal.AsNumber() * binding.ParamA + binding.ParamB);
    case EUIBindingOp::Clamp:
    {
        float lo = Min(binding.ParamA, binding.ParamB);
        float hi = Max(binding.ParamA, binding.ParamB);
        return TScriptValue::Number(Clamp(static_cast<float>(rawVal.AsNumber()), lo, hi));
    }
    default:
        return rawVal;
    }
}

void UIWidget::NotifyBoundFieldChanged(const TEString &fieldName, const TEString &vmName)
{
    TEString qualifiedKey = vmName.IsEmpty() ? fieldName : (vmName + "." + fieldName);
    for (size_t i = 0; i < m_Bindings.Num(); ++i)
    {
        const auto &b = m_Bindings[i];
        bool matches =
            (!vmName.IsEmpty() && b.SourceField == qualifiedKey) || (vmName.IsEmpty() && b.SourceField == fieldName);
        if (!matches)
            continue;

        TERef<TEViewModel> srcVM = vmName.IsEmpty() ? GetViewModel() : GetNamedViewModel(vmName);
        if (srcVM && srcVM->HasField(fieldName))
            SetReflectedProperty(b.TargetProperty, ApplyBindingOp(b, srcVM->GetFieldValue(fieldName)));
    }

    // Propagate live push notification down to ALL children (fixes root-only listener bug)
    for (size_t c = 0; c < m_Children.Num(); ++c)
    {
        if (m_Children[c])
            m_Children[c]->NotifyBoundFieldChanged(fieldName, vmName);
    }
    for (size_t s = 0; s < m_ScreenStack.Num(); ++s)
    {
        if (m_ScreenStack[s])
            m_ScreenStack[s]->NotifyBoundFieldChanged(fieldName, vmName);
    }
}

void UIWidget::AddBinding(const UIBindingEntry &binding)
{
    m_Bindings.Add(binding);
    SyncBindingsFromViewModel();
}

void UIWidget::SyncBindingsFromViewModel()
{
    for (size_t i = 0; i < m_Bindings.Num(); ++i)
    {
        const auto &b = m_Bindings[i];
        int dot = b.SourceField.Find(".");
        if (dot > 0)
        {
            TEString vmName = b.SourceField.Substr(0, static_cast<size_t>(dot));
            TEString fName = b.SourceField.Substr(static_cast<size_t>(dot + 1));
            if (auto vm = GetNamedViewModel(vmName))
            {
                if (vm->HasField(fName))
                    SetReflectedProperty(b.TargetProperty, ApplyBindingOp(b, vm->GetFieldValue(fName)));
                continue;
            }
        }
        if (auto vm = GetViewModel())
        {
            if (vm->HasField(b.SourceField))
                SetReflectedProperty(b.TargetProperty, ApplyBindingOp(b, vm->GetFieldValue(b.SourceField)));
        }
    }
    for (size_t c = 0; c < m_Children.Num(); ++c)
    {
        if (m_Children[c])
            m_Children[c]->SyncBindingsFromViewModel();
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
    TEString tag = (m_ID.IsEmpty() ? GetWidgetTypeName() : (m_ID + " [" + GetWidgetTypeName() + "]")) + "  " +
                   TEString::FromInt(static_cast<int>(w)) + "x" + TEString::FromInt(static_cast<int>(h));
    dl.AddText(TEVector2(minPos.x + 3.0f, minPos.y + 2.0f), TIMEGUI_COL32(130, 235, 255, 240), tag.c_str());

    // Pivot / Alignment marker
    TEVector2 pivot(minPos.x + w * m_CanvasSlot.Alignment.x, minPos.y + h * m_CanvasSlot.Alignment.y);
    dl.AddCircleFilled(pivot, 3.0f, TIMEGUI_COL32(255, 210, 60, 235), 8);

    // Anchor indicator lines
    const auto &aMin = m_CanvasSlot.Anchors.Minimum;
    const auto &aMax = m_CanvasSlot.Anchors.Maximum;
    if (aMin.x != 0.0f || aMin.y != 0.0f || aMax.x != 0.0f || aMax.y != 0.0f)
    {
        dl.AddLine(TEVector2(minPos.x, minPos.y - 6.0f), TEVector2(minPos.x, minPos.y),
                   TIMEGUI_COL32(80, 240, 140, 200), 1.0f);
        dl.AddLine(TEVector2(minPos.x - 6.0f, minPos.y), TEVector2(minPos.x, minPos.y),
                   TIMEGUI_COL32(80, 240, 140, 200), 1.0f);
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

const TEArray<TERef<UIWidget>> &UIWidget::GetViewportWidgets() { return s_ViewportWidgets; }
