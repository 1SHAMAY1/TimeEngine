#pragma once
#include "PreRequisites.h"
#include "ProjectSettingsRegistry.hpp"

class TE_API ProjectNetworkSettings : public TEProjectSettings
{
public:
    ProjectNetworkSettings() = default;
    virtual ~ProjectNetworkSettings() override = default;

    virtual TEString GetCategory() const override { return "Project"; }
    virtual TEString GetDisplayName() const override { return "Networking & Multiplayer"; }
    virtual void OnDrawSettingsUI(TERef<EditorLayer> editor) override;
};
