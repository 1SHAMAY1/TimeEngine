#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

static CLICommandDescriptor MakeMockCLICommand(const TEString &name, int32 returnCode, int32 *outCalls,
                                               TEString *outFirstPos)
{
    CLICommandDescriptor desc;
    desc.Name = name;
    desc.Category = "Tests";
    desc.Summary = "Mock CLI command for unit testing";
    desc.TargetMask = TECast<uint32>(ECLITargetApp::CLI);
    desc.Flags.Add({"mode", "m", "Execution mode", "fast", ECLIFlagType::String});
    desc.ExecuteFn = [returnCode, outCalls, outFirstPos](const CLIParsedArgs &args) -> int32
    {
        if (outCalls)
            ++(*outCalls);
        if (outFirstPos && !args.Positionals.IsEmpty())
            *outFirstPos = args.Positionals[0];
        return returnCode;
    };
    return desc;
}

TE_TEST_CASE(CLIRegistry, ParseFlagsAndPositionals)
{
    CLIRegistry &cli = CLIRegistry::Get();
    cli.Clear();

    cli.RegisterFlag({"count", "c", "Item count", "1", ECLIFlagType::Int, TECast<uint32>(ECLITargetApp::CLI)});
    cli.RegisterFlag(
        {"verbose", "v", "Verbose logging", "false", ECLIFlagType::Bool, TECast<uint32>(ECLITargetApp::CLI)});
    cli.RegisterFlag(
        {"var", "", "Key=value override", "", ECLIFlagType::StringList, TECast<uint32>(ECLITargetApp::CLI), true});

    const char *argv[] = {"TimeEngineCLI.exe", "mycmd", "pos0",  "--count", "42",
                          "--name=hero",       "-v",    "--var", "fps=12",  "--var=seed=99"};
    CLIParsedArgs parsed = cli.Parse(10, const_cast<char **>(argv), true);

    TE_CHECK_EQ(parsed.CommandName, TEString("mycmd"));
    TE_CHECK_EQ(parsed.Positionals.Num(), static_cast<size_t>(1));
    TE_CHECK_EQ(parsed.Positionals[0], TEString("pos0"));
    TE_CHECK_EQ(parsed.GetInt("count"), 42);
    TE_CHECK_EQ(parsed.GetString("name"), TEString("hero"));
    TE_CHECK(parsed.GetBool("verbose"));
    TE_CHECK_EQ(parsed.GetList("var").Num(), static_cast<size_t>(2));

    cli.Clear();
}

TE_TEST_CASE(CLIRegistry, RegisterDispatchAndUnregisterCommand)
{
    CLIRegistry &cli = CLIRegistry::Get();
    cli.Clear();

    int32 calls = 0;
    TEString firstPos;
    cli.RegisterCommand(MakeMockCLICommand("mock", 7, &calls, &firstPos));

    TE_CHECK(cli.FindCommand("mock") != nullptr);

    const char *argv[] = {"TimeEngineCLI.exe", "mock", "hello"};
    int32 rc = cli.Dispatch(3, const_cast<char **>(argv), TECast<uint32>(ECLITargetApp::CLI));
    TE_CHECK_EQ(rc, 7);
    TE_CHECK_EQ(calls, 1);
    TE_CHECK_EQ(firstPos, TEString("hello"));

    TE_CHECK(cli.UnregisterCommand("mock"));
    TE_CHECK(cli.FindCommand("mock") == nullptr);

    cli.Clear();
}

TE_TEST_CASE(CLIRegistry, FormatHelpAndFlagHandlers)
{
    CLIRegistry &cli = CLIRegistry::Get();
    cli.Clear();

    TEString capturedValue;
    cli.RegisterFlag({"custom", "", "Custom flag", "", ECLIFlagType::String, TECast<uint32>(ECLITargetApp::Editor)},
                     [&](const CLIParsedArgs &, const TEString &val) { capturedValue = val; });

    TEString editorHelp = cli.FormatHelp("TimeEditor.exe", TECast<uint32>(ECLITargetApp::Editor));
    TE_CHECK(!editorHelp.Contains("<command>"));
    TE_CHECK(editorHelp.Contains("--custom"));

    const char *argv[] = {"TimeEditor.exe", "--custom", "enabled"};
    CLIParsedArgs parsed = cli.Parse(3, const_cast<char **>(argv), false);
    cli.InvokeFlagHandlers(parsed, TECast<uint32>(ECLITargetApp::Editor));
    TE_CHECK_EQ(capturedValue, TEString("enabled"));

    cli.RegisterCommand(MakeMockCLICommand("mock", 0, nullptr, nullptr));
    TEString cliHelp = cli.FormatHelp("TimeEngineCLI.exe", TECast<uint32>(ECLITargetApp::CLI));
    TE_CHECK(cliHelp.Contains("<command>"));
    TE_CHECK(cliHelp.Contains("mock"));

    cli.Clear();
}
