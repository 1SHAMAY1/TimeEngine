#pragma once

#include "PreRequisites.h"
#include "Scene/TComponent.hpp"

TE_CLASS(Component)
class {{CLASS_NAME}} : public {{PARENT_CLASS}}
{
public:
    {{CLASS_NAME}}() = default;
    ~{{CLASS_NAME}}() override = default;

    void OnAttach();
    void OnDetach();
    void OnUpdate(float dt);
};
