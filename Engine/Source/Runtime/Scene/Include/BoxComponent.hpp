#pragma once
#include "BoxColliderComponent.hpp"
#include "ComponentRegistry.hpp"
#include "TEColor.hpp"
#include "Material.hpp"
#include "Renderer2D.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Box Component", Category = "Shapes", IconKey = "SpriteTools/RectIcon")
class BoxComponent
{
public:
    GENERATED_BODY(BoxComponent)

    TE_PROPERTY(DisplayName = "Size")
    TEVector2 Size = TEVector2(1.0f, 1.0f);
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
        auto *collider = em->AddComponent<BoxColliderComponent>(ownerID);
        if (collider)
            collider->Size = Size;
    }

    void OnPropertyChanged(EntityManager *em, EntityID ownerID, const TEString &propertyName)
    {
        if (em && propertyName == "Size")
        {
            if (auto *collider = em->GetComponent<BoxColliderComponent>(ownerID))
                collider->Size = Size;
        }
    }

    TEArray<TEVector2> GetWorldVertices(const TEMatrix4 &worldModel) const
    {
        float hx = Size.x * 0.5f, hy = Size.y * 0.5f;
        TEVector4 local[4] = {{-hx, -hy, 0, 1}, {hx, -hy, 0, 1}, {hx, hy, 0, 1}, {-hx, hy, 0, 1}};
        TEArray<TEVector2> v;
        for (int i = 0; i < 4; i++)
        {
            TEVector4 w = worldModel * local[i];
            v.Add({w.x, w.y});
        }
        return v;
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!bIsVisible || !renderer)
            return;

        renderer->DrawQuad(TEMatrix4::Scale(worldModel, TEVector(Size.x, Size.y, 1.0f)), BaseColor);
    }
};

