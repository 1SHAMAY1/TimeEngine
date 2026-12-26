#pragma once

#include "ComponentRegistry.hpp"
#include "UIWidget.hpp"

TE_CLASS(Component, DisplayName = "Canvas Layer Component", Category = "UI & HUD")
class TE_API CanvasLayerComponent
{
public:
    GENERATED_BODY(CanvasLayerComponent)

    TE_PROPERTY(DisplayName = "Layer Order")
    int LayerOrder = 0;
    TE_PROPERTY(DisplayName = "Visible")
    bool Visible = true;
    TE_PROPERTY(DisplayName = "Input Enabled")
    bool InputEnabled = true;

    CanvasLayerComponent() = default;
    ~CanvasLayerComponent() = default;

    void OnAttach();
    void Tick(float deltaTime);
    void Draw();

    void AddWidget(TERef<UIWidget> widget);
    void RemoveWidget(TERef<UIWidget> widget);
    void ClearWidgets();

    const TEArray<TERef<UIWidget>> &GetWidgets() const { return m_Widgets; }

private:
    TEArray<TERef<UIWidget>> m_Widgets;
};

