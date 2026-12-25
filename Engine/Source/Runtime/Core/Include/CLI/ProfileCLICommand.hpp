#pragma once

#include "CLI/ICLICommand.hpp"

class TE_API ProfileCLICommand : public ICLICommand
{
public:
    TEString GetName() const override { return "profile"; }
    TEString GetCategory() const override { return "Diagnostics"; }
    TEString GetSummary() const override
    {
        return "Control live profiling sessions and dumps (start|stop|dump|status|mark|clear)";
    }
    uint32 GetTargetMask() const override { return TECast<uint32>(ECLITargetApp::All); }
    void GetFlags(TEArray<CLIFlagDesc> &outFlags) const override;
    int32 Execute(const CLIParsedArgs &args) override;
};

TE_API void RegisterBuiltInProfileCommand();
