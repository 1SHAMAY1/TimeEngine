#include "PreRequisites.h"
#include "Plugin/TEPluginSDK.hpp"

class HybridCppModule : public IPlugin
{
public:
    void OnLoad() override
    {
        TE_CORE_INFO("HybridCpp game module loaded.");
    }

    void OnUnload() override
    {
        TE_CORE_INFO("HybridCpp game module unloaded.");
    }

    TEString GetName() const override { return "HybridCpp"; }
    TEString GetVersion() const override { return "1.0.0"; }
    TEString GetAuthor() const override { return "Creator"; }
    TEString GetDescription() const override { return "Hybrid C++ and TScript game module."; }
};

TE_DEFINE_PLUGIN(HybridCppModule)
