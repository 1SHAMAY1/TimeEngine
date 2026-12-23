#pragma once
#include "TComponent.hpp"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

TE_CLASS(Component, Internal, DisplayName = "Folder Component")
class FolderComponent : public TComponent
{
public:
    GENERATED_BODY(FolderComponent)

    bool IsOpen = true;

    FolderComponent() = default;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_COMPONENT_INTERNAL(FolderComponent)
#endif
