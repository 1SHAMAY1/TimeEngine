#pragma once

#include "PreRequisites.h"
#include "Plugin/IPlugin.hpp"

class {{CLASS_NAME}} : public {{PARENT_CLASS}}
{
public:
    void OnLoad() override;
    void OnUnload() override;

    TEString GetName() const override { return "{{CLASS_NAME}}"; }
    TEString GetVersion() const override { return "1.0.0"; }
    TEString GetAuthor() const override { return "Creator"; }
    TEString GetDescription() const override { return "{{CLASS_NAME}} plugin module."; }
};
