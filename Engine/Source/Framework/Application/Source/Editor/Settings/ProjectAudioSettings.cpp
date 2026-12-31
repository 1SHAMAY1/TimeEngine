#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

static void DrawProjectAudioSettings()
{
    auto &settings = GeneralEngineSettings::Get();

    TimeGUIToolkit::SectionHeader("Master Output");

    bool audioEnabled = settings.IsAudioEnabled();
    if (TimeGUI::Checkbox("Enable Audio Engine", &audioEnabled))
        settings.SetAudioEnabled(audioEnabled);

    float volume = settings.GetAudioVolume();
    if (TimeGUI::SliderFloat("Master Volume", &volume, 0.0f, 1.0f, "%.2f"))
        settings.SetAudioVolume(volume);

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Hardware & Quality");

    int sampleRate = static_cast<int>(settings.GetAudioSampleRate());
    if (TimeGUI::SliderInt("Sample Rate", &sampleRate, 8000, 96000))
        settings.SetAudioSampleRate(static_cast<uint32_t>(sampleRate));

    int channels = static_cast<int>(settings.GetAudioChannels());
    if (TimeGUI::SliderInt("Channels", &channels, 1, 8))
        settings.SetAudioChannels(static_cast<uint32_t>(channels));
}

static SettingsPageComponent BuildProjectAudioSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Audio.Master";
    page.Category = "Audio";
    page.DisplayName = "Audio Master";
    page.Tooltip = "Audio engine enable toggle, master output gain, sample rate, and channel layout";
    page.Order = 60;
    page.CustomDrawFn = DrawProjectAudioSettings;
    page.ResetToDefaultsFn = []()
    {
        auto &settings = GeneralEngineSettings::Get();
        settings.SetAudioEnabled(true);
        settings.SetAudioVolume(1.0f);
        settings.SetAudioSampleRate(44100);
        settings.SetAudioChannels(2);
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectAudioSettings, BuildProjectAudioSettingsPage);
