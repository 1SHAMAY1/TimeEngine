#pragma once
#include "BoxColliderComponent.hpp"
#include "ComponentRegistry.hpp"
#include "ProceduralSpriteComponent.hpp"
#include "Material.hpp"
#include "Renderer2D.hpp"
#include "MathUtils.hpp"

class BoxComponent : public ProceduralSpriteComponent
{
public:
    GENERATED_BODY(BoxComponent)

    TE_PROPERTY(TEVector2, Size, "Size", TEVector2(1.0f, 1.0f))
    TE_PROPERTY(TEColor, BaseColor, "Base Color", TEColor::White())
    TE_PROPERTY(bool, bIsVisible, "Visible", true)

    virtual void OnInitialize() override
    {
        ProceduralSpriteComponent::OnInitialize();

        auto *collider = GetOwnerEntity().AddComponent<BoxColliderComponent>();
        collider->Size = Size;
    }

    virtual void OnPropertyChanged(const TEString &propertyName) override
    {
        if (propertyName == "Size")
        {
            if (auto *collider = GetOwnerEntity().GetComponent<BoxColliderComponent>())
                collider->Size = Size;
        }
    }

    virtual TEString GetClassName() const override { return StaticClassName; }

    TEArray<TEVector2> GetWorldVertices(const TEMatrix4 &worldModel) const override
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
                  const TERef<class Material> &material) const override
    {
        if (!bIsVisible || !renderer)
            return;

        renderer->DrawQuad(TEMatrix4::Scale(worldModel, TEVector(Size.x, Size.y, 1.0f)), BaseColor);
    }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(BoxComponent, "Box Component")
TE_REGISTER_PROPERTY(BoxComponent, TEVector2, Size, "Size")
TE_REGISTER_PROPERTY(BoxComponent, TEColor, BaseColor, "Base Color")
TE_REGISTER_PROPERTY(BoxComponent, bool, bIsVisible, "Visible")
TE_REGISTER_PRESET(Box, "Box", "Shapes", ([](EntityID id, EntityManager *em) { em->AddComponent<BoxComponent>(id); }))
#endif
