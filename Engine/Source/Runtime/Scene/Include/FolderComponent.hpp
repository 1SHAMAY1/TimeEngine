#pragma once
#include "PreRequisites.h"
#ifdef TE_EDITOR
#include "ComponentRegistry.hpp"
#endif

TE_CLASS(Component, Internal, DisplayName = "Folder Component")
class FolderComponent
{
public:
    GENERATED_BODY(FolderComponent)

    bool IsOpen = true;

    FolderComponent() = default;
};

