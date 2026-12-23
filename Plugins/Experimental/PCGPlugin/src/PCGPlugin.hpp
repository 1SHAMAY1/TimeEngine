#pragma once

#include "Plugin/IPlugin.hpp"
#include "PreRequisites.h"

class PCGPlugin : public IPlugin
{
public:
    TEString GetName() const override { return "PCGPlugin"; }
    TEString GetVersion() const override { return "2.0.0"; }
    TEString GetAuthor() const override { return "TimeEngine Team"; }
    TEString GetDescription() const override { return "Deterministic Procedural Content Generation Engine"; }
    void OnLoad() override;
    void OnUnload() override;
};
