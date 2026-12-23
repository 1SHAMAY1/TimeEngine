#pragma once
#include "TComponent.hpp"
#include "MathUtils.hpp"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

TE_CLASS(Component, Internal, DisplayName = "Transform Component")
class TransformComponent : public TComponent
{
public:
    GENERATED_BODY(TransformComponent)

    EntityID Parent = 0;
    TEArray<EntityID> Children;
    bool bIsSubSceneInstance = false; // Transient: skipped when saving parent scene

    TransformComponent() = default;
    TransformComponent(const TEVector &position) { Transform.Position = position; }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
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
    reg.RegisterProperty<TransformComponent, EntityID>("TransformComponent", "Parent", "Parent", [](void *inst)
                                                       { return &static_cast<TransformComponent *>(inst)->Parent; });
    return true;
}();
#endif
