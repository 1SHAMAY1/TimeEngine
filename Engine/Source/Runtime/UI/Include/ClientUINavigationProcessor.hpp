#pragma once

#include "PreRequisites.h"
#include "IInputProcessor.hpp"
#include "UIWidget.hpp"

TE_CLASS()
class TE_API ClientUINavigationProcessor : public IInputProcessor
{
public:
    GENERATED_BODY(ClientUINavigationProcessor)

    ClientUINavigationProcessor() = default;
    virtual ~ClientUINavigationProcessor() override = default;

    virtual TEString GetName() const override { return "ClientUINavigationProcessor"; }
    virtual int32 GetPriority() const override { return static_cast<int32>(EInputPriority::ClientUI); }
    virtual bool IsEnabled() const override;
    virtual TEOption<InputPolicy> GetInputPolicy() const override;
    virtual EInputConsumeResult OnEvent(Event &event, const InputSurface &surface) override;

    TE_FUNCTION()
    TERef<UIWidget> GetFocusedWidget() const { return m_FocusedWidget.lock(); }

    TE_FUNCTION()
    void SetFocusedWidget(TERef<UIWidget> widget);

private:
    TERef<UIWidget> FindTopmostActiveRoot() const;
    void CollectFocusableWidgets(const TERef<UIWidget> &root, TEArray<TERef<UIWidget>> &out) const;
    bool HandleNavigationKey(KeyCode key, bool shiftHeld);
    TERef<UIWidget> HitTestWidgets(const TERef<UIWidget> &root, const TEVector2 &localPos,
                                   const TEVector2 &parentSize) const;
    bool HandleMouseButton(MouseCode button, const InputSurface &surface);

    TEWeakRef<UIWidget> m_FocusedWidget;
    TEWeakRef<UIWidget> m_HoveredWidget;
};
