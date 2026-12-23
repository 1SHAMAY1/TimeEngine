#pragma once
#include "Plugin/IPlugin.hpp"
#include "PreRequisites.h"

class ParticleFXPlugin : public IPlugin
{
public:
    virtual void OnLoad() override;
    virtual void OnUnload() override;

    virtual TEString GetName() const override { return "ParticleFXPlugin"; }
    virtual TEString GetVersion() const override { return "2.0.0"; }
    virtual TEString GetAuthor() const override { return "TimeEngine Team"; }
    virtual TEString GetDescription() const override
    {
        return "DOD SoA + TScript-driven Particle FX Plugin with Collision Events & Potato-PC Scalability";
    }

    virtual void DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const override;
};
