#pragma once

#include "ComponentRegistry.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Line 2D Component", Category = "Shapes", IconKey = "SpriteTools/LineIcon")
class TE_API Line2DComponent
{
public:
    GENERATED_BODY(Line2DComponent)

    TE_PROPERTY(DisplayName = "Width")
    float Width = 0.05f;
    TE_PROPERTY(DisplayName = "Base Color")
    TEColor Color = TEColor::White();
    TE_PROPERTY(DisplayName = "Closed Loop")
    bool Closed = false;
    TE_PROPERTY(DisplayName = "Visible")
    bool Visible = true;

    Line2DComponent();
    ~Line2DComponent() = default;

    void AddPoint(const TEVector2 &p) { m_Points.Add(p); }
    void SetPoint(size_t index, const TEVector2 &p)
    {
        if (index < m_Points.Num())
            m_Points[index] = p;
    }
    void ClearPoints() { m_Points.Clear(); }

    const TEArray<TEVector2> &GetPoints() const { return m_Points; }
    size_t GetPointCount() const { return m_Points.Num(); }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const;

private:
    TEArray<TEVector2> m_Points;
};

