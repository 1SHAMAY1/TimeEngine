#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/RestartEditorToolbarOverlay.hpp"
#include "Application.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/ToolbarOverlays/SaveAllToolbarOverlay.hpp"
#include "Layers/EditorLayer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "TimeGUI.hpp"

static bool s_IsRestartPending = false;

static void RenderRestartToolbarButton()
{
    const float btnWidth = 32.0f;
    const float btnHeight = 30.0f;

    bool clicked = TimeGUI::Button("##RestartEditorButton", TEVector2(btnWidth, btnHeight));
    const TEVector4 btnRect = TimeGUI::GetItemRect();
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Restart Editor");

    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    const TEVector2 center(btnRect.x + btnWidth * 0.5f, btnRect.y + btnHeight * 0.5f);
    EditorUtils::DrawRestartIcon(dl, center, 18.0f, 0xFFFFFFFF);

    if (clicked)
        RestartEditorToolbarOverlay::RequestRestart();
}

void RestartEditorToolbarOverlay::RequestRestart()
{
    TE_CORE_INFO("[Toolbar] Restart button clicked!");
    s_IsRestartPending = true;
    if (EditorWorld::HasUnsavedChanges())
    {
        TE_CORE_INFO("[Toolbar] Unsaved changes detected, opening save modal before restart.");
        SaveAllToolbarOverlay::OpenSaveModal(true);
    }
    else
    {
        TE_CORE_INFO("[Toolbar] No unsaved changes, restarting immediately.");
        s_IsRestartPending = false;
        RestartEditor();
    }
}

void RestartEditorToolbarOverlay::RestartEditor()
{
    TEString exePath = PlatformUtils::GetExecutablePath();
    TEString args = "--new-instance";
    if (Project::GetActive())
    {
        TEString projPath = Project::GetProjectFilePath();
        if (projPath.empty())
            projPath = Project::GetProjectDirectory() / (Project::GetActiveConfig().Name + ".teproj");
        args += " --project \"" + projPath + "\"";
    }
    TE_CORE_INFO("Restarting Editor: {0} {1}", exePath, args);
    PlatformUtils::LaunchProcess(exePath, args);
    Application::Get().ForceClose();
}

static EditorSessionContributorDesc BuildRestartContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Toolbar.RestartEditor";
    desc.OnAttachFn = [](TERef<EditorLayer>)
    {
        EditorCommandComponent cmd;
        cmd.ID = "RestartEditorButton";
        cmd.Label = "##RestartEditorButton";
        cmd.Tooltip = "Restart Editor";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarRight;
        place.Priority = 5;
        place.Width = 32.0f;
        place.CustomDrawFn = RenderRestartToolbarButton;
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(RestartEditorToolbar, BuildRestartContributor);
