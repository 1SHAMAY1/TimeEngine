#pragma once
#include "PreRequisites.h"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

TE_CLASS(Component, Internal, DisplayName = "Tag Component")
class TagComponent
{
public:
    GENERATED_BODY(TagComponent)

    TEString Tag;

    TagComponent() = default;
    TagComponent(const TEString &tag) : Tag(tag) {}
};

