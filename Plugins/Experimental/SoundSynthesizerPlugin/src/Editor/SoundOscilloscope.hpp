#pragma once

#include "../SoundStudioTypes.hpp"
#include "GameplayUtils.hpp"
#include "TimeGUI.hpp"
class SoundOscilloscope
{
public:
    SoundOscilloscope(size_t historySize = 512);

    void PushBlock(const AudioBufferBlock &block);
    void Draw(float width, float height);

private:
    TEArray<float> m_WaveformHistory;
    size_t m_HistoryIndex = 0;
};
