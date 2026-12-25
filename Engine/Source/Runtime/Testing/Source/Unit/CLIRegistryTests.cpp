#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

namespace
{
    class MockCLICommand final : public ICLICommand
    {
    public:
        MockCLICommand(TEString name, int32 returnCode, int32 *outCalls, TEString *outFirstPos)
            : m_Name(TEMove(name)), m_ReturnCode(returnCode), m_OutCalls(outCalls), m_OutFirstPos(outFirstPos)
        {
        }

        TEString GetName() const override { return m_Name; }
        TEString GetCategory() const override { return "Tests"; }
        TEString GetSummary() const override { return "Mock CLI command for unit testing"; }

        void GetFlags(TEArray<CLIFlagDesc> &outFlags) const override
        {
            outFlags.Add({"mode", "m", "Execution mode", "fast", ECLIFlagType::String});
        }

        int32 Execute(const CLIParsedArgs &args) override
        {
            if (m_OutCalls)
                ++(*m_OutCalls);
            if (m_OutFirstPos && !args.Positionals.IsEmpty())
                *m_OutFirstPos = args.Positionals[0];
            return m_ReturnCode;
        }

    private:
        TEString m_Name;
        int32 m_ReturnCode = 0;
        int32 *m_OutCalls = nullptr;
        TEString *m_OutFirstPos = nullptr;
    };
} // namespace

TE_TEST_CASE(CLIRegistry, ParseFlagsAndPositionals)
{
    CLIRegistry &cli = CLIRegistry::Get();
    cli.Clear();

    cli.RegisterFlag({"count", "c", "Item count", "1", ECLIFlagType::Int, TECast<uint32>(ECLITargetApp::CLI)});
    cli.RegisterFlag({"verbose", "v", "Verbose logging", "false", ECLIFlagType::Bool, TECast<uint32>(ECLITargetApp::CLI)});
    cli.RegisterFlag({"var", "", "Key=value override", "", ECLIFlagType::StringList,
                      TECast<uint32>(ECLITargetApp::CLI), true});

    const char *argv[] = {"TimeEngineCLI.exe", "mycmd", "pos0", "--count", "42", "--name=hero",
                          "-v", "--var", "fps=12", "--var=seed=99"};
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
    cli.RegisterCommand(CreateScope<MockCLICommand>("mock", 7, &calls, &firstPos));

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

    cli.RegisterCommand(CreateScope<MockCLICommand>("mock", 0, nullptr, nullptr));
    TEString cliHelp = cli.FormatHelp("TimeEngineCLI.exe", TECast<uint32>(ECLITargetApp::CLI));
    TE_CHECK(cliHelp.Contains("<command>"));
    TE_CHECK(cliHelp.Contains("mock"));

    cli.Clear();
}
