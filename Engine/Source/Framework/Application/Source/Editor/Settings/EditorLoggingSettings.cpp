#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

static void DrawEditorLoggingSettings()
{
    auto &settings = GeneralEngineSettings::Get();

    TimeGUIToolkit::SectionHeader("Output Channels");

    bool logToConsole = settings.IsLogToConsoleEnabled();
    if (TimeGUI::Checkbox("Output to Terminal / Console", &logToConsole))
        settings.SetLogToConsole(logToConsole);

    bool logToFile = settings.IsLogToFileEnabled();
    if (TimeGUI::Checkbox("Write Session Log to File", &logToFile))
        settings.SetLogToFile(logToFile);

    bool logTimestamps = settings.IsLogTimestampEnabled();
    if (TimeGUI::Checkbox("Include Millisecond Timestamps", &logTimestamps))
        settings.SetLogTimestamp(logTimestamps);

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Verbosity & Thresholds");

    static const TEArray<TEString> s_LogLevels = {"DEBUG", "INFO", "WARNING", "ERROR", "CRITICAL"};
    int currentLevelIdx = 1;
    const TEString curLevel = settings.GetLogLevel();
    for (int i = 0; i < static_cast<int>(s_LogLevels.Num()); ++i)
    {
        if (curLevel == s_LogLevels[static_cast<size_t>(i)])
        {
            currentLevelIdx = i;
            break;
        }
    }

    if (TimeGUI::Combo("Minimum Log Level", &currentLevelIdx, s_LogLevels))
    {
        if (currentLevelIdx >= 0 && currentLevelIdx < static_cast<int>(s_LogLevels.Num()))
            settings.SetLogLevel(s_LogLevels[static_cast<size_t>(currentLevelIdx)]);
    }

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Active Subsystem Channels");

    auto &categories = settings.GetLogCategories();
    for (auto it = categories.begin(); it != categories.end(); ++it)
    {
        bool enabled = it->second;
        if (TimeGUI::Checkbox(it->first + " Channel", &enabled))
            settings.SetLogCategory(it->first, enabled);
    }
}

static SettingsPageComponent BuildEditorLoggingSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Editor;
    page.PageId = "Editor.Tooling.Logging";
    page.Category = "Tooling";
    page.DisplayName = "Logging";
    page.Tooltip = "Console/file log channels, verbosity thresholds, and subsystem filters";
    page.Order = 40;
    page.CustomDrawFn = DrawEditorLoggingSettings;
    page.ResetToDefaultsFn = []()
    {
        auto &settings = GeneralEngineSettings::Get();
        settings.SetLogToConsole(true);
        settings.SetLogToFile(true);
        settings.SetLogTimestamp(true);
        settings.SetLogLevel("INFO");
        settings.SetLogCategory("Core", true);
        settings.SetLogCategory("Renderer", true);
        settings.SetLogCategory("Input", true);
        settings.SetLogCategory("Audio", true);
        settings.SetLogCategory("Physics", true);
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(EditorLoggingSettings, BuildEditorLoggingSettingsPage);
