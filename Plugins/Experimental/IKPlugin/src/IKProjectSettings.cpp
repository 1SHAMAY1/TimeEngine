#include "PreRequisites.h"
#include "IKProjectSettings.hpp"
#include "Editor/ECS/EditorWorld.hpp"

IKPluginSettingsConfig &IKPluginSettingsConfig::Get()
{
    static IKPluginSettingsConfig s_Config;
    return s_Config;
}

static SettingsPageComponent BuildIKProjectSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Animation.IK";
    page.Category = "Animation";
    page.DisplayName = "Inverse Kinematics";
    page.Tooltip = "IK solver convergence limits, angle constraints, and debug visualization";
    page.Order = 80;
    page.TargetStructTypeId = TEReflectionRegistry::Get().InternTypeId("IKPluginSettingsConfig");
    page.TargetDataPtr = &IKPluginSettingsConfig::Get();
    page.ResetToDefaultsFn = []() { IKPluginSettingsConfig::Get() = IKPluginSettingsConfig{}; };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(IKProjectSettings, BuildIKProjectSettingsPage);
