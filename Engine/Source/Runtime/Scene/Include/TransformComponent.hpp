#pragma once
#include "TComponent.hpp"
#include "MathUtils.hpp"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

class TransformComponent : public TComponent
{
public:
    EntityID Parent = 0;
    TEArray<EntityID> Children;
    bool bIsSubSceneInstance = false; // Transient: skipped when saving parent scene

    TransformComponent() = default;
    TransformComponent(const TEVector &position) { Transform.Position = position; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    inline static const TEString StaticClassName = "TransformComponent";
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(TransformComponent, "Transform Component")
TE_REGISTER_PROPERTY(TransformComponent, EntityID, Parent, "Parent")
TE_COMPONENT_INTERNAL(TransformComponent)

inline static bool s_TransformComp_Props_Reg = []()
{
    auto &reg = ComponentRegistry::Get();
    reg.RegisterProperty<TransformComponent, TEVector>(
        "TransformComponent", "Position", "Position",
        [](void *inst) { return &static_cast<TransformComponent *>(inst)->Transform.Position; });
    reg.RegisterProperty<TransformComponent, TERotator>(
        "TransformComponent", "Rotation", "Rotation",
        [](void *inst) { return &static_cast<TransformComponent *>(inst)->Transform.Rotation; });
    reg.RegisterProperty<TransformComponent, TEScale>(
        "TransformComponent", "Scale", "Scale",
        [](void *inst) { return &static_cast<TransformComponent *>(inst)->Transform.Scale; });
    return true;
}();
#endif
