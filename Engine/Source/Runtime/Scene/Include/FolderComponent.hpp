#pragma once
#include "TComponent.hpp"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

class FolderComponent : public TComponent
{
public:
    bool IsOpen = true;

    FolderComponent() = default;

    virtual TEString GetClassName() const override { return StaticClassName; }

    inline static const TEString StaticClassName = "FolderComponent";
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(FolderComponent, "Folder Component")
TE_REGISTER_PROPERTY(FolderComponent, bool, IsOpen, "IsOpen")
TE_COMPONENT_INTERNAL(FolderComponent)
#endif
