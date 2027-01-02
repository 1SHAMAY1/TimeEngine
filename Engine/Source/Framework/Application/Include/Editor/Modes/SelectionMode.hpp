#pragma once
#include "PreRequisites.h"
#include "Editor/ECS/EditorComponents.hpp"

class TE_API SelectionMode
{
public:
    SelectionMode() = default;
    ~SelectionMode() = default;

    static EditorModeComponent BuildDescriptor();

    void OnEnter();
    void OnUpdate(float dt);
    void OnTimeGUIRender();
    void OnExit();
};
