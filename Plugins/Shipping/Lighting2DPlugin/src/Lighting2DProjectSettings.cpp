#include "PreRequisites.h"
#include "Lighting2DProjectSettings.hpp"
#include "Editor/ECS/EditorWorld.hpp"

Lighting2DSettingsConfig &Lighting2DSettingsConfig::Get()
{
    static Lighting2DSettingsConfig s_Config;
    return s_Config;
}

static SettingsPageComponent BuildLighting2DProjectSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Rendering.Lighting2D";
    page.Category = "Rendering";
    page.DisplayName = "2D Lighting";
    page.Tooltip = "Global 2D ambient lighting, shadow raymarching, and attenuation defaults";
    page.Order = 85;
    page.TargetStructTypeId = TEReflectionRegistry::Get().InternTypeId("Lighting2DSettingsConfig");
    page.TargetDataPtr = &Lighting2DSettingsConfig::Get();
    page.ResetToDefaultsFn = []() { Lighting2DSettingsConfig::Get() = Lighting2DSettingsConfig{}; };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(Lighting2DProjectSettings, BuildLighting2DProjectSettingsPage);
