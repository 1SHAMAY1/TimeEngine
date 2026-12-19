#include "SoundTransportBar.hpp"
#include "EditorUtils.hpp"
#include "TimeGUI.hpp"

void SoundTransportBar::Draw(bool isPlaying, float &masterGain)
{
    bool clicked = isPlaying ? EditorUtils::DangerIconButton("Stop (Space)", "Playback/StopIcon", TEVector2(124.0f, 28.0f))
                             : EditorUtils::SuccessIconButton("Play (Space)", "Playback/PlayButtonIcon", TEVector2(124.0f, 28.0f));
    if (clicked)
    {
        if (isPlaying && OnStop)
            OnStop();
        else if (!isPlaying && OnPlay)
            OnPlay();
    }

    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Bake Audio to WAV", "Assets/Core/AudioIcon", TEVector2(160.0f, 28.0f)))
    {
        if (OnBake)
            OnBake();
    }

    TimeGUI::SameLine();
    TimeGUI::SliderFloat("Master Gain", &masterGain, 0.0f, 2.0f, "%.2f");

    TimeGUI::Separator();
}
