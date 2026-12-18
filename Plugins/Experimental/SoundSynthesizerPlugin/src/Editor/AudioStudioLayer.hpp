#pragma once

#include "../Graph/SoundGraph.hpp"
#include "Layers/Layer.hpp"
#include "SoundAssetEditor.hpp"

class AudioStudioLayer : public Layer
{
public:
    AudioStudioLayer(SoundAssetEditor *editor);
    virtual ~AudioStudioLayer() = default;

    void OnAttach() override {}
    void OnDetach() override {}
    void OnUpdate(Timestep ts) override { (void)ts; }
    void OnTimeGUIRender() override;

private:
    SoundAssetEditor *m_Editor = nullptr;
};
