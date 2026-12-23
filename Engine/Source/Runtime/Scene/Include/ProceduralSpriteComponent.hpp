#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Procedural Sprite Component")
class ProceduralSpriteComponent : public TComponent
{
public:
    GENERATED_BODY(ProceduralSpriteComponent)

    TE_PROPERTY(TEColor, BaseColor, "Base Color", TEColor::White())
    TE_PROPERTY(bool, bIsVisible, "Visible", true)

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_PRESET(ProceduralSpriteComponent, "Procedural Sprite", "2D Rendering",
                   [](EntityID id, EntityManager *em) { em->AddComponent<ProceduralSpriteComponent>(id); })
#endif
