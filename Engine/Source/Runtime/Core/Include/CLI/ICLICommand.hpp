#pragma once

#include "CLI/CLITypes.hpp"

class TE_API ICLICommand
{
public:
    virtual ~ICLICommand() = default;

    virtual TEString GetName() const = 0;
    virtual TEString GetCategory() const { return "General"; }
    virtual TEString GetSummary() const { return ""; }
    virtual uint32 GetTargetMask() const { return TECast<uint32>(ECLITargetApp::CLI); }
    virtual void GetFlags(TEArray<CLIFlagDesc> &outFlags) const {}
    virtual int32 Execute(const CLIParsedArgs &args) = 0;
};
