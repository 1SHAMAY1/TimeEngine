#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Layers/EditorLayer.hpp"
#include "TimeGUI.hpp"

static void RenderModeSelectorWidget()
{
    EditorModeComponent *activeMode = EditorWorld::GetActiveMode();
    TEString modeLabel = activeMode ? activeMode->Name : "Selection Mode";

    if (TimeGUI::BeginCombo("##ModeSelectorCombo", modeLabel, UIDimension::Px(170.0f)))
    {
        for (const auto &mode : EditorWorld::GetModes())
        {
            bool isSelected = (activeMode == &mode);
            if (TimeGUI::Selectable(mode.Name, isSelected))
            {
                EditorWorld::SetActiveMode(mode.ModeId);
                TimeGUI::CloseCurrentPopup();
            }
        }
        TimeGUI::EndCombo();
    }
}

static EditorSessionContributorDesc BuildModeSelectorContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Toolbar.ModeSelector";
    desc.OnAttachFn = [](TERef<EditorLayer>)
    {
        EditorCommandComponent cmd;
        cmd.ID = "ModeSelector";
        cmd.Label = "Mode Selector";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarLeft;
        place.Priority = 0;
        place.Width = 170.0f;
        place.CustomDrawFn = RenderModeSelectorWidget;
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(ModeSelectorToolbar, BuildModeSelectorContributor);
