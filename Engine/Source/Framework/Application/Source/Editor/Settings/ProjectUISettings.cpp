#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

static void DrawProjectUISettings()
{
    const UITheme theme = TimeGUI::GetTheme();
    TimeGUIToolkit::SectionHeader("Active UI Engine");
    TimeGUI::TextColored(theme.Success, "ForgeUI v0.1.0 (Native)");
    TimeGUI::TextMuted("GPU backend is automatically selected from TimeEngine RHI.");
    TimeGUI::TextMuted("MSDF fonts, Flexbox layout, retained panels, multi-viewport docking, and pure-ECS TimeHUD.");
}

static SettingsPageComponent BuildProjectUISettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.UI.Engine";
    page.Category = "User Interface";
    page.DisplayName = "UI Engine";
    page.Tooltip = "Native ForgeUI backend status and gameplay TimeHUD architecture info";
    page.Order = 65;
    page.CustomDrawFn = DrawProjectUISettings;
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectUISettings, BuildProjectUISettingsPage);
