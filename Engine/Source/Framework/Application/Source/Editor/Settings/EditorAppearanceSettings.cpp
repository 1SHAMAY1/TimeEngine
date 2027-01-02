#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

static int s_SelectedThemePreset = 0;
static const TEArray<TEString> s_ThemePresets = {"TimeEngine Dark (Default)",
                                                 "Obsidian Indigo",
                                                 "Monochrome Slate",
                                                 "Deep Canvas Sky",
                                                 "Carbon Coral",
                                                 "Glass",
                                                 "Light",
                                                 "Cyberpunk",
                                                 "Custom"};

static bool s_LayoutDebugOverlay = false;
static bool s_ConsoleAutoScroll = true;
static bool s_HighlightActiveTab = true;
static bool s_ShowAssetExtensions = true;

static void ApplyAppearanceThemePreset(int presetIdx)
{
    s_SelectedThemePreset = presetIdx;
    switch (presetIdx)
    {
    case 0:
        TimeGUI::SetTheme(UITheme::Dark());
        break;
    case 1:
        TimeGUI::SetTheme(UITheme::ObsidianIndigo());
        break;
    case 2:
        TimeGUI::SetTheme(UITheme::MonochromeSlate());
        break;
    case 3:
        TimeGUI::SetTheme(UITheme::DeepCanvasSky());
        break;
    case 4:
        TimeGUI::SetTheme(UITheme::CarbonCoral());
        break;
    case 5:
        TimeGUI::SetTheme(UITheme::Glass());
        break;
    case 6:
        TimeGUI::SetTheme(UITheme::Light());
        break;
    case 7:
        TimeGUI::SetTheme(UITheme::Cyberpunk());
        break;
    default:
        break;
    }
    TimeGUI::RequestRedraw();
}

static void DrawEditorAppearanceSettings()
{
    UITheme theme = TimeGUI::GetTheme();
    bool themeModified = false;

    TimeGUIToolkit::SectionHeader("Theme & Color Palette");

    if (TimeGUI::Combo("Theme Preset##ActiveThemePreset", &s_SelectedThemePreset, s_ThemePresets))
    {
        if (s_SelectedThemePreset < static_cast<int>(s_ThemePresets.Num()) - 1)
        {
            ApplyAppearanceThemePreset(s_SelectedThemePreset);
            theme = TimeGUI::GetTheme();
        }
    }

    if (TimeGUI::Checkbox("UI Layout Debug Overlay", &s_LayoutDebugOverlay))
    {
        TimeGUI::SetLayoutDebugOverlay(s_LayoutDebugOverlay);
        TimeGUI::RequestRedraw();
    }

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Surface & Background Colors");

    if (TimeGUI::ColorEdit4("Background", theme.Background))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Panel Background", theme.PanelBg))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Panel Header", theme.PanelHeader))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Widget Base", theme.WidgetBase))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Widget Hover", theme.WidgetHover))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Widget Active", theme.WidgetActive))
        themeModified = true;

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Accents, Text & Borders");

    if (TimeGUI::ColorEdit4("Accent", theme.Accent))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Accent Hover", theme.AccentHover))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Text Primary", theme.TextPrimary))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Text Muted", theme.TextMuted))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Border", theme.Border))
        themeModified = true;
    if (TimeGUI::ColorEdit4("Focus Ring", theme.FocusRingColor))
        themeModified = true;

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Geometry & Rounding");

    if (TimeGUI::SliderFloat("Window Rounding", &theme.WindowRounding, 0.0f, 16.0f, "%.1f px"))
        themeModified = true;
    if (TimeGUI::SliderFloat("Widget Rounding", &theme.WidgetRounding, 0.0f, 12.0f, "%.1f px"))
        themeModified = true;
    if (TimeGUI::SliderFloat("Border Width", &theme.BorderWidth, 0.0f, 3.0f, "%.1f px"))
        themeModified = true;
    if (TimeGUI::SliderFloat("Item Spacing", &theme.ItemSpacing, 2.0f, 20.0f, "%.1f px"))
        themeModified = true;
    if (TimeGUI::SliderFloat("Scrollbar Width", &theme.ScrollbarWidth, 4.0f, 16.0f, "%.1f px"))
        themeModified = true;

    if (themeModified)
    {
        s_SelectedThemePreset = static_cast<int>(s_ThemePresets.Num()) - 1;
        TimeGUI::SetTheme(theme);
    }

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Editor Panel Behaviors");

    TimeGUI::Checkbox("Console Auto-Scroll to Latest Log", &s_ConsoleAutoScroll);
    TimeGUI::Checkbox("Highlight Active Docked Tab", &s_HighlightActiveTab);
    TimeGUI::Checkbox("Show File Extensions in Content Browser", &s_ShowAssetExtensions);
}

static SettingsPageComponent BuildEditorAppearanceSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Editor;
    page.PageId = "Editor.General.Appearance";
    page.Category = "General";
    page.DisplayName = "Appearance & UI";
    page.Tooltip = "Native ForgeUI theme presets, surface palette, rounding metrics, and panel behaviors";
    page.Order = 10;
    page.CustomDrawFn = DrawEditorAppearanceSettings;
    page.ResetToDefaultsFn = []()
    {
        ApplyAppearanceThemePreset(0);
        s_LayoutDebugOverlay = false;
        TimeGUI::SetLayoutDebugOverlay(false);
        s_ConsoleAutoScroll = true;
        s_HighlightActiveTab = true;
        s_ShowAssetExtensions = true;
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(EditorAppearanceSettings, BuildEditorAppearanceSettingsPage);
