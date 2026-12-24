#pragma once
#include "CollisionTypes.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

TE_CLASS()
class CollisionComponent : public TComponent
{
public:
    GENERATED_BODY(CollisionComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    CollisionShape shape;

    TE_PROPERTY(DisplayName = "Is Static", Category = "Collision")
    bool isStatic = false;

    TE_PROPERTY(DisplayName = "Is Trigger", Category = "Collision")
    bool isTrigger = false;

    bool collided = false;

    TE_FUNCTION()
    bool IsStatic() const { return isStatic; }

    TE_FUNCTION()
    bool IsTrigger() const { return isTrigger; }

    TE_FUNCTION()
    void SetTrigger(bool trigger) { isTrigger = trigger; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) {}
};
