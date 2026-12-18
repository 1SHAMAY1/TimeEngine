#pragma once
#include "PreRequisites.h"
#include "ProjectSettingsRegistry.hpp"

class GameplayTagProjectSettings : public TEProjectSettings
{
public:
    GameplayTagProjectSettings() = default;
    virtual ~GameplayTagProjectSettings() override = default;

    virtual TEString GetCategory() const override { return "Project"; }
    virtual TEString GetDisplayName() const override { return "Gameplay Tags"; }
    virtual void OnDrawSettingsUI(TERef<EditorLayer> editor) override;
};
