#pragma once
#include "TriangleColliderComponent.hpp"
#include "ComponentRegistry.hpp"
#include "TEColor.hpp"
#include "Material.hpp"
#include "Renderer2D.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Triangle Component", Category = "Shapes", IconKey = "SpriteTools/TriangleIcon")
class TriangleComponent
{
public:
    GENERATED_BODY(TriangleComponent)

    TE_PROPERTY(DisplayName = "Point 1")
    TEVector2 Point1 = TEVector2(-0.5f, -0.5f);
    TE_PROPERTY(DisplayName = "Point 2")
    TEVector2 Point2 = TEVector2(0.5f, -0.5f);
    TE_PROPERTY(DisplayName = "Point 3")
    TEVector2 Point3 = TEVector2(0.0f, 0.5f);
    TE_PROPERTY(DisplayName = "Base Color")
    TEColor BaseColor = TEColor::White();
    TE_PROPERTY(DisplayName = "Visible")
    bool bIsVisible = true;
    TE_PROPERTY(DisplayName = "Outline Only")
    bool bOutlineOnly = false;
    TE_PROPERTY(DisplayName = "Outline Thickness")
    float OutlineThickness = 0.04f;

    void OnInitialize(EntityManager *em, EntityID ownerID)
    {
        if (!em)
            return;
        auto *collider = em->AddComponent<TriangleColliderComponent>(ownerID);
        if (collider)
        {
            collider->Vertices0 = Point1;
            collider->Vertices1 = Point2;
            collider->Vertices2 = Point3;
        }
    }

    void OnPropertyChanged(EntityManager *em, EntityID ownerID, const TEString &propertyName)
    {
        if (em && (propertyName == "Point1" || propertyName == "Point2" || propertyName == "Point3"))
        {
            if (auto *collider = em->GetComponent<TriangleColliderComponent>(ownerID))
            {
                collider->Vertices0 = Point1;
                collider->Vertices1 = Point2;
                collider->Vertices2 = Point3;
            }
        }
    }

    TEArray<TEVector2> GetWorldVertices(const TEMatrix4 &worldModel) const
    {
        TEArray<TEVector2> v;
        TEVector4 w1 = worldModel * TEVector4(Point1.x, Point1.y, 0, 1);
        TEVector4 w2 = worldModel * TEVector4(Point2.x, Point2.y, 0, 1);
        TEVector4 w3 = worldModel * TEVector4(Point3.x, Point3.y, 0, 1);
        v.Add({w1.x, w1.y});
        v.Add({w2.x, w2.y});
        v.Add({w3.x, w3.y});
        return v;
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!bIsVisible || !renderer)
            return;

        TEVector4 w1 = worldModel * TEVector4(Point1.x, Point1.y, 0.0f, 1.0f);
        TEVector4 w2 = worldModel * TEVector4(Point2.x, Point2.y, 0.0f, 1.0f);
        TEVector4 w3 = worldModel * TEVector4(Point3.x, Point3.y, 0.0f, 1.0f);

        renderer->DrawTriangle(TEVector2(w1.x, w1.y), TEVector2(w2.x, w2.y), TEVector2(w3.x, w3.y), BaseColor);
    }
};

