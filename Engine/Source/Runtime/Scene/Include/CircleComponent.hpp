#pragma once
#include "CircleColliderComponent.hpp"
#include "ComponentRegistry.hpp"
#include "TEColor.hpp"
#include "Material.hpp"
#include "Renderer2D.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Circle Component", Category = "Shapes", IconKey = "SpriteTools/CircleIcon")
class CircleComponent
{
public:
    GENERATED_BODY(CircleComponent)

    TE_PROPERTY(DisplayName = "Radius")
    float Radius = 0.5f;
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
        auto *collider = em->AddComponent<CircleColliderComponent>(ownerID);
        if (collider)
            collider->Radius = Radius;
    }

    void OnPropertyChanged(EntityManager *em, EntityID ownerID, const TEString &propertyName)
    {
        if (em && propertyName == "Radius")
        {
            if (auto *collider = em->GetComponent<CircleColliderComponent>(ownerID))
                collider->Radius = Radius;
        }
    }

    TEArray<TEVector2> GetWorldVertices(const TEMatrix4 &worldModel) const
    {
        TEArray<TEVector2> v;
        for (int i = 0; i < 12; i++)
        {
            float angle = (float)i / 12.0f * 2.0f * 3.14159265f;
            TEVector4 p = worldModel * TEVector4(cos(angle) * Radius, sin(angle) * Radius, 0, 1);
            v.Add({p.x, p.y});
        }
        return v;
    }

    bool ContainsPoint(const TEMatrix4 &worldModel, const TEVector2 &point) const
    {
        TEVector2 worldCenter(worldModel[3][0], worldModel[3][1]);
        float scaleX = TEVector3(worldModel[0][0], worldModel[0][1], worldModel[0][2]).Length();
        float worldRadius = Radius * (scaleX > 0.0001f ? scaleX : 1.0f);
        float dx = point.x - worldCenter.x;
        float dy = point.y - worldCenter.y;
        return (dx * dx + dy * dy) <= (worldRadius * worldRadius);
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!bIsVisible || !renderer)
            return;

        TEVector2 worldPos = {worldModel.m[3][0], worldModel.m[3][1]};
        float scaleX = worldModel.m[0][0], scaleY = worldModel.m[0][1], scaleZ = worldModel.m[0][2];
        float radius = Radius * Sqrt(scaleX * scaleX + scaleY * scaleY + scaleZ * scaleZ);
        if (bOutlineOnly)
            renderer->DrawCircleOutline(worldPos, radius, OutlineThickness, BaseColor);
        else
            renderer->DrawCircle(worldPos, radius, BaseColor);
    }
};

