#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"

TE_CLASS(Component)
class {{CLASS_NAME}}
{
public:
    GENERATED_BODY({{CLASS_NAME}})

    {{CLASS_NAME}}() = default;
    ~{{CLASS_NAME}}() = default;

    void OnAttach(EntityManager *em, EntityID ownerID);
    void OnDetach(EntityManager *em, EntityID ownerID);
};
