#pragma once

#include "CLI/ICLICommand.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/EngineTypes.hpp"

using CLIFlagHandler = TEFunction<void(const CLIParsedArgs &, const TEString &)>;

class TE_API CLIRegistry
{
public:
    static CLIRegistry &Get();

    void RegisterCommand(TEScope<ICLICommand> command);
    bool UnregisterCommand(const TEString &name);
    ICLICommand *FindCommand(const TEString &name) const;
    TEArray<ICLICommand *> GetCommands(uint32 targetMask = TECast<uint32>(ECLITargetApp::All)) const;

    void RegisterFlag(const CLIFlagDesc &desc, CLIFlagHandler handler = CLIFlagHandler());
    void RegisterCommonFlags();
    TEArray<CLIFlagDesc> GetFlags(uint32 targetMask = TECast<uint32>(ECLITargetApp::All)) const;

    CLIParsedArgs Parse(int32 argc, char **argv, bool firstPositionalIsCommand = true) const;
    int32 Dispatch(int32 argc, char **argv, uint32 targetMask = TECast<uint32>(ECLITargetApp::CLI)) const;
    int32 DispatchLine(const TEString &commandLine, uint32 targetMask = TECast<uint32>(ECLITargetApp::All),
                       TEArray<TEString> *outLines = nullptr) const;
    void InvokeFlagHandlers(const CLIParsedArgs &args, uint32 targetMask = TECast<uint32>(ECLITargetApp::All)) const;

    static void EmitOutput(const TEString &line);
    static TEArray<TEString> TokenizeCommandLine(const TEString &commandLine);

    TEString FormatHelp(const TEString &appName, uint32 targetMask = TECast<uint32>(ECLITargetApp::All)) const;
    TEString FormatCommandHelp(const TEString &appName, const ICLICommand &command) const;

    void Clear();

private:
    struct FlagEntry
    {
        CLIFlagDesc Desc;
        CLIFlagHandler Handler;
    };

    CLIRegistry() = default;
    CLIRegistry(const CLIRegistry &) = delete;
    CLIRegistry &operator=(const CLIRegistry &) = delete;

    const FlagEntry *FindFlagByLong(const TEString &longName) const;
    const FlagEntry *FindFlagByShort(const TEString &shortName) const;

    TEMap<TEString, TEScope<ICLICommand>> m_Commands;
    TEArray<FlagEntry> m_Flags;
};
