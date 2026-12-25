#pragma once

#include "CLI/ICLICommand.hpp"

class SpriteCLICommand final : public ICLICommand
{
public:
    TEString GetName() const override;
    TEString GetCategory() const override;
    TEString GetSummary() const override;
    void GetFlags(TEArray<CLIFlagDesc> &outFlags) const override;
    int32 Execute(const CLIParsedArgs &args) override;
};
