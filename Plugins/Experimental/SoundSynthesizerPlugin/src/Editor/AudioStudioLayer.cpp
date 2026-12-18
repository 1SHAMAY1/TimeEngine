#include "AudioStudioLayer.hpp"

AudioStudioLayer::AudioStudioLayer(SoundAssetEditor *editor) : Layer("AudioStudioLayer"), m_Editor(editor) {}

void AudioStudioLayer::OnTimeGUIRender()
{
    if (m_Editor)
    {
        EditorTab tab;
        tab.Title = "Audio Studio";
        tab.Type = "SoundSynth";
        tab.AssetPath = "NewSoundGraph.tesoundgraph";
        m_Editor->DrawEditor(tab);
    }
}
