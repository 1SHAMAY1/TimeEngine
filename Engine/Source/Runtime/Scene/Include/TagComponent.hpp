#pragma once
#include "TComponent.hpp"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

class TagComponent : public TComponent
{
public:
    TEString Tag;

    TagComponent() = default;
    TagComponent(const TEString &tag) : Tag(tag) {}

    virtual TEString GetClassName() const override { return StaticClassName; }

    inline static const TEString StaticClassName = "TagComponent";
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(TagComponent, "Tag Component")
TE_REGISTER_PROPERTY(TagComponent, TEString, Tag, "Tag")
TE_COMPONENT_INTERNAL(TagComponent)
#endif
