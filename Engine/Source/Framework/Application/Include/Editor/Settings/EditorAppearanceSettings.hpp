#pragma once
#include "PreRequisites.h"
#include "EditorSettingsRegistry.hpp"

class TE_API EditorAppearanceSettings : public TEEditorSettings
{
public:
    EditorAppearanceSettings() = default;
    virtual ~EditorAppearanceSettings() override = default;

    virtual TEString GetCategory() const override { return "General"; }
    virtual TEString GetDisplayName() const override { return "Appearance & UI"; }
    virtual void OnDrawSettingsUI(TERef<EditorLayer> editor) override;
};
