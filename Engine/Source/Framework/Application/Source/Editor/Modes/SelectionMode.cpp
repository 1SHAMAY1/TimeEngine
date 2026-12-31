#include "PreRequisites.h"
#include "Editor/Modes/SelectionMode.hpp"
#include "Editor/ECS/EditorWorld.hpp"

void SelectionMode::OnEnter() {}
void SelectionMode::OnUpdate(float /*dt*/) {}
void SelectionMode::OnTimeGUIRender() {}
void SelectionMode::OnExit() {}

EditorModeComponent SelectionMode::BuildDescriptor()
{
    auto state = CreateRef<SelectionMode>();
    EditorModeComponent desc;
    desc.ModeId = "Selection Mode";
    desc.Name = "Selection Mode";
    desc.OnEnterFn = [state]() { state->OnEnter(); };
    desc.OnUpdateFn = [state](float dt) { state->OnUpdate(dt); };
    desc.OnTimeGUIRenderFn = [state]() { state->OnTimeGUIRender(); };
    desc.OnExitFn = [state]() { state->OnExit(); };
    return desc;
}

TE_REGISTER_EDITOR_MODE_DESC(SelectionMode, SelectionMode::BuildDescriptor);
