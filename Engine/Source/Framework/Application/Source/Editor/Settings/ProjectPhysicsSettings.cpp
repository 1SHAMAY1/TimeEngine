#include "PreRequisites.h"
#include "Editor/Settings/ProjectPhysicsSettings.hpp"
#include "Editor/ECS/EditorWorld.hpp"

ProjectPhysicsConfig &ProjectPhysicsConfig::Get()
{
    static ProjectPhysicsConfig s_Config;
    return s_Config;
}

static SettingsPageComponent BuildProjectPhysicsSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Physics.2D";
    page.Category = "Physics";
    page.DisplayName = "2D Physics";
    page.Tooltip = "Default 2D physics gravity, solver iterations, and material response";
    page.Order = 50;
    page.TargetStructTypeId = TEReflectionRegistry::Get().InternTypeId("ProjectPhysicsConfig");
    page.TargetDataPtr = &ProjectPhysicsConfig::Get();
    page.ResetToDefaultsFn = []() { ProjectPhysicsConfig::Get() = ProjectPhysicsConfig{}; };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectPhysicsSettings, BuildProjectPhysicsSettingsPage);
