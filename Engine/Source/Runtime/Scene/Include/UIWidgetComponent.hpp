#pragma once

#include "Asset.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "UIWidget.hpp"
#include "MathUtils.hpp"

enum class EWidgetSpace : uint8_t
{
    Screen = 0,
    World = 1
};

class TE_API UIWidgetComponent : public TComponent
{
public:
    GENERATED_BODY(UIWidgetComponent)

    TE_PROPERTY(int, Space, "Widget Space", static_cast<int>(EWidgetSpace::Screen))
    TE_PROPERTY(TEVector2, DrawSize, "Draw Size", TEVector2(200.0f, 100.0f))
    TE_PROPERTY(TEVector2, Pivot, "Pivot", TEVector2(0.5f, 0.5f))
    TE_PROPERTY(bool, Visible, "Visible", true)
    TE_PROPERTY(bool, Interactable, "Interactable", true)
    TE_PROPERTY(TEString, UIAssetPath, "UI Asset Path", "")

    UIWidgetComponent() = default;
    virtual ~UIWidgetComponent() override = default;

    virtual void OnAttach() override;
    virtual void Tick(float deltaTime) override;
    virtual void OnPropertyChanged(const TEString &propertyName) override;

    void SetWidget(TERef<UIWidget> widget) { m_RootWidget = widget; }
    TERef<UIWidget> GetWidget() const { return m_RootWidget; }

    bool LoadFromUIAsset(const TEString &path);

    EWidgetSpace GetWidgetSpace() const { return static_cast<EWidgetSpace>(Space); }
    void SetWidgetSpace(EWidgetSpace space) { Space = static_cast<int>(space); }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TERef<UIWidget> m_RootWidget = nullptr;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(UIWidgetComponent, "UI Widget Component")
TE_REGISTER_PROPERTY(UIWidgetComponent, int, Space, "Widget Space")
TE_REGISTER_PROPERTY(UIWidgetComponent, TEVector2, DrawSize, "Draw Size")
TE_REGISTER_PROPERTY(UIWidgetComponent, TEVector2, Pivot, "Pivot")
TE_REGISTER_PROPERTY(UIWidgetComponent, bool, Visible, "Visible")
TE_REGISTER_PROPERTY(UIWidgetComponent, bool, Interactable, "Interactable")
TE_REGISTER_PROPERTY(UIWidgetComponent, TEString, UIAssetPath, "UI Asset Path")
TE_REGISTER_PRESET(UIWidgetComponent, "UI Widget Container", "UI & HUD",
                  [](EntityID id, EntityManager *em) { em->AddComponent<UIWidgetComponent>(id); })
#endif
