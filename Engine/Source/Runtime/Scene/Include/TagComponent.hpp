#pragma once
#include "TComponent.hpp"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

TE_CLASS(Component, Internal, DisplayName = "Tag Component")
class TagComponent : public TComponent
{
public:
    GENERATED_BODY(TagComponent)

    TEString Tag;

    TagComponent() = default;
    TagComponent(const TEString &tag) : Tag(tag) {}

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_COMPONENT_INTERNAL(TagComponent)
#endif
