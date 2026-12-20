#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

class TE_API Line2DComponent : public TComponent
{
public:
    GENERATED_BODY(Line2DComponent)

    TE_PROPERTY(float, Width, "Width", 0.05f)
    TE_PROPERTY(TEColor, Color, "Color", TEColor::White())
    TE_PROPERTY(bool, Closed, "Closed Loop", false)
    TE_PROPERTY(bool, Visible, "Visible", true)

    Line2DComponent();
    virtual ~Line2DComponent() override = default;

    void AddPoint(const TEVector2 &p) { m_Points.Add(p); }
    void SetPoint(size_t index, const TEVector2 &p)
    {
        if (index < m_Points.Num())
            m_Points[index] = p;
    }
    void ClearPoints() { m_Points.Clear(); }

    const TEArray<TEVector2> &GetPoints() const { return m_Points; }
    size_t GetPointCount() const { return m_Points.Num(); }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TEArray<TEVector2> m_Points;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(Line2DComponent, "Line 2D Component")
TE_REGISTER_PROPERTY(Line2DComponent, float, Width, "Width")
TE_REGISTER_PROPERTY(Line2DComponent, TEColor, Color, "Color")
TE_REGISTER_PROPERTY(Line2DComponent, bool, Closed, "Closed Loop")
TE_REGISTER_PROPERTY(Line2DComponent, bool, Visible, "Visible")
TE_REGISTER_PRESET(Line2DComponent, "Line 2D", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<Line2DComponent>(id); })
#endif
