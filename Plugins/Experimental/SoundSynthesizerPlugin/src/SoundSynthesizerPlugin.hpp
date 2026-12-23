#pragma once

#include "Plugin/IPlugin.hpp"
#include "PreRequisites.h"

class SoundSynthesizerPlugin : public IPlugin
{
public:
    virtual void OnLoad() override;
    virtual void OnUnload() override;

    virtual TEString GetName() const override { return "SoundSynthesizerPlugin"; }
    virtual TEString GetVersion() const override { return "2.0.0"; }
    virtual TEString GetAuthor() const override { return "TimeEngine Team"; }
    virtual TEString GetDescription() const override
    {
        return "Cinematic Sound Studio: Multi-Engine Stereo DSP, Multi-Track TScript Scores, Param/Trigger Library & "
               "Potato-PC WAV Baking";
    }

    virtual void DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const override;
};
