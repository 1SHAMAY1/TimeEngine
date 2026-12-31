#pragma once

#include "ComponentRegistry.hpp"
#include "TimeHUD.hpp"

TE_CLASS(Component, DisplayName = "Canvas Layer Component", Category = "UI & HUD")
class TE_API CanvasLayerComponent
{
public:
    GENERATED_BODY(CanvasLayerComponent)

    TE_PROPERTY(DisplayName = "Layer Order", Category = "Canvas")
    int LayerOrder = 0;
    TE_PROPERTY(DisplayName = "Visible", Category = "Canvas")
    bool Visible = true;
    TE_PROPERTY(DisplayName = "Input Enabled", Category = "Canvas")
    bool InputEnabled = true;
    TE_PROPERTY(DisplayName = "HUD Layout Path", Category = "Canvas")
    TEString HUDLayoutPath = "";

    CanvasLayerComponent() = default;
    ~CanvasLayerComponent() = default;

    void OnAttach();
    void Tick(float deltaTime);
    void Draw();

    bool LoadHUDLayout(const TEString &path);
    bool HasHUDLayout() const { return m_HUDLayout != nullptr; }

    TERef<TimeHUDLayout> GetHUDLayout();
    TERef<TimeHUDScene> GetHUDScene();
    TERef<TimeHUDCache> GetHUDCache();
    TERef<TimeHUDNav> GetHUDNav();
    TERef<TimeHUDAnim> GetHUDAnim();

private:
    TERef<TimeHUDLayout> m_HUDLayout;
    TERef<TimeHUDScene> m_HUDScene;
    TERef<TimeHUDCache> m_HUDCache;
    TERef<TimeHUDNav> m_HUDNav;
    TERef<TimeHUDAnim> m_HUDAnim;
    float m_ElapsedTime = 0.0f;
};
