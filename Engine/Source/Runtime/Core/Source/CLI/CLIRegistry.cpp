#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include <cstdio>

static thread_local TEArray<TEString> *g_CLICaptureSink = nullptr;

CLIRegistry &CLIRegistry::Get()
{
    static CLIRegistry s_Instance;
    return s_Instance;
}

void CLIRegistry::RegisterCommand(TEScope<ICLICommand> command)
{
    if (!command)
        return;

    const TEString name = command->GetName();
    if (name.IsEmpty())
        return;

    m_Commands[name] = TEMove(command);
}

bool CLIRegistry::UnregisterCommand(const TEString &name)
{
    if (m_Commands.Find(name) == nullptr)
        return false;

    m_Commands.Remove(name);
    return true;
}

ICLICommand *CLIRegistry::FindCommand(const TEString &name) const
{
    const TEScope<ICLICommand> *found = m_Commands.Find(name);
    return found ? found->Get() : nullptr;
}

TEArray<ICLICommand *> CLIRegistry::GetCommands(uint32 targetMask) const
{
    TEArray<ICLICommand *> result;
    for (auto &pair : m_Commands)
    {
        if (pair.second && (pair.second->GetTargetMask() & targetMask) != 0)
            result.Add(pair.second.Get());
    }
    return result;
}

void CLIRegistry::RegisterFlag(const CLIFlagDesc &desc, CLIFlagHandler handler)
{
    if (desc.LongName.IsEmpty())
        return;

    for (size_t i = 0; i < m_Flags.Size(); ++i)
    {
        if (m_Flags[i].Desc.LongName == desc.LongName)
        {
            m_Flags[i].Desc = desc;
            m_Flags[i].Handler = TEMove(handler);
            return;
        }
    }

    FlagEntry entry;
    entry.Desc = desc;
    entry.Handler = TEMove(handler);
    m_Flags.Add(TEMove(entry));
}

void CLIRegistry::RegisterCommonFlags()
{
    const uint32 allMask = TECast<uint32>(ECLITargetApp::All);
    RegisterFlag({"help", "h", "Show this help message and exit", "false", ECLIFlagType::Bool, allMask});
    RegisterFlag({"api", "", "Override graphics API (opengl, opengles, vulkan, dx11, metal)", "", ECLIFlagType::String, allMask});
    RegisterFlag({"ui", "", "Override UI backend (imgui, forgeui)", "", ECLIFlagType::String, allMask});
}

TEArray<CLIFlagDesc> CLIRegistry::GetFlags(uint32 targetMask) const
{
    TEArray<CLIFlagDesc> result;
    for (size_t i = 0; i < m_Flags.Size(); ++i)
    {
        if ((m_Flags[i].Desc.TargetMask & targetMask) != 0)
            result.Add(m_Flags[i].Desc);
    }
    return result;
}

const CLIRegistry::FlagEntry *CLIRegistry::FindFlagByLong(const TEString &longName) const
{
    for (size_t i = 0; i < m_Flags.Size(); ++i)
    {
        if (m_Flags[i].Desc.LongName == longName)
            return &m_Flags[i];
    }
    return nullptr;
}

const CLIRegistry::FlagEntry *CLIRegistry::FindFlagByShort(const TEString &shortName) const
{
    if (shortName.IsEmpty())
        return nullptr;

    for (size_t i = 0; i < m_Flags.Size(); ++i)
    {
        if (m_Flags[i].Desc.ShortName == shortName)
            return &m_Flags[i];
    }
    return nullptr;
}

static void StoreParsedFlag(CLIParsedArgs &out, const TEString &key, const TEString &value, bool repeatable)
{
    if (repeatable)
    {
        out.MultiValues[key].Add(value);
    }
    out.Values[key] = value;
}

CLIParsedArgs CLIRegistry::Parse(int32 argc, char **argv, bool firstPositionalIsCommand) const
{
    CLIParsedArgs out;
    if (argc > 0 && argv[0])
        out.Executable = TEString(argv[0]);

    for (int32 i = 1; i < argc; ++i)
    {
        if (!argv[i])
            continue;

        TEString token(argv[i]);
        if (token.StartsWith("--"))
        {
            TEString body = token.Substr(2);
            size_t eq = body.Find("=");
            if (eq != TEString::npos)
            {
                TEString key = body.Substr(0, eq);
                TEString val = body.Substr(eq + 1);
                const FlagEntry *entry = FindFlagByLong(key);
                bool repeatable = entry ? entry->Desc.Repeatable : (key == "var");
                StoreParsedFlag(out, key, val, repeatable);
            }
            else
            {
                const FlagEntry *entry = FindFlagByLong(body);
                bool wantsValue = entry ? (entry->Desc.Type != ECLIFlagType::Bool) : true;
                bool repeatable = entry ? entry->Desc.Repeatable : (body == "var");

                if (wantsValue && i + 1 < argc && argv[i + 1] && !TEString(argv[i + 1]).StartsWith("-"))
                {
                    StoreParsedFlag(out, body, TEString(argv[++i]), repeatable);
                }
                else
                {
                    StoreParsedFlag(out, body, "true", repeatable);
                }
            }
        }
        else if (token.StartsWith("-") && token.Length() > 1)
        {
            TEString shortName = token.Substr(1);
            const FlagEntry *entry = FindFlagByShort(shortName);
            TEString key = entry ? entry->Desc.LongName : shortName;
            bool wantsValue = entry ? (entry->Desc.Type != ECLIFlagType::Bool) : false;
            bool repeatable = entry ? entry->Desc.Repeatable : false;

            if (wantsValue && i + 1 < argc && argv[i + 1] && !TEString(argv[i + 1]).StartsWith("-"))
            {
                StoreParsedFlag(out, key, TEString(argv[++i]), repeatable);
            }
            else
            {
                StoreParsedFlag(out, key, "true", repeatable);
            }
        }
        else
        {
            if (firstPositionalIsCommand && out.CommandName.IsEmpty())
                out.CommandName = token;
            else
                out.Positionals.Add(token);
        }
    }

    return out;
}

int32 CLIRegistry::Dispatch(int32 argc, char **argv, uint32 targetMask) const
{
    CLIParsedArgs args = Parse(argc, argv, true);
    if (args.CommandName.IsEmpty())
        return TECast<int32>(ECLIExitCode::InvalidArgs);

    ICLICommand *cmd = FindCommand(args.CommandName);
    if (!cmd || (cmd->GetTargetMask() & targetMask) == 0)
        return TECast<int32>(ECLIExitCode::UnknownCommand);

    InvokeFlagHandlers(args, targetMask);
    return cmd->Execute(args);
}

TEArray<TEString> CLIRegistry::TokenizeCommandLine(const TEString &commandLine)
{
    TEArray<TEString> tokens;
    TEString current;
    bool inQuotes = false;
    char quoteChar = '\0';

    for (size_t i = 0; i < commandLine.Length(); ++i)
    {
        char ch = commandLine[i];
        if (inQuotes)
        {
            if (ch == quoteChar)
            {
                inQuotes = false;
                quoteChar = '\0';
            }
            else if (ch == '\\' && i + 1 < commandLine.Length() && commandLine[i + 1] == quoteChar)
            {
                current += quoteChar;
                ++i;
            }
            else
            {
                current += ch;
            }
        }
        else
        {
            if (ch == '"' || ch == '\'')
            {
                inQuotes = true;
                quoteChar = ch;
            }
            else if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
            {
                if (!current.IsEmpty())
                {
                    tokens.Add(current);
                    current.Clear();
                }
            }
            else
            {
                current += ch;
            }
        }
    }

    if (!current.IsEmpty())
        tokens.Add(current);

    return tokens;
}

void CLIRegistry::EmitOutput(const TEString &line)
{
    if (g_CLICaptureSink)
    {
        TEArray<TEString> lines = line.Split('\n');
        for (size_t i = 0; i < lines.Num(); ++i)
            g_CLICaptureSink->Add(lines[i]);
    }
    else
    {
        printf("%s\n", line.c_str());
    }
}

int32 CLIRegistry::DispatchLine(const TEString &commandLine, uint32 targetMask, TEArray<TEString> *outLines) const
{
    TEArray<TEString> tokens = TokenizeCommandLine(commandLine);
    if (tokens.IsEmpty())
        return TECast<int32>(ECLIExitCode::InvalidArgs);

    TEArray<TEString> storage;
    storage.Reserve(tokens.Num() + 1);
    storage.Add("TimeEngine");
    for (size_t i = 0; i < tokens.Num(); ++i)
        storage.Add(tokens[i]);

    TEArray<char *> argv;
    argv.Reserve(storage.Num());
    for (size_t i = 0; i < storage.Num(); ++i)
        argv.Add(const_cast<char *>(storage[i].c_str()));

    TEArray<TEString> *prevSink = g_CLICaptureSink;
    g_CLICaptureSink = outLines;
    int32 rc = Dispatch(TECast<int32>(argv.Num()), argv.Data(), targetMask);
    g_CLICaptureSink = prevSink;
    return rc;
}

void CLIRegistry::InvokeFlagHandlers(const CLIParsedArgs &args, uint32 targetMask) const
{
    for (size_t i = 0; i < m_Flags.Size(); ++i)
    {
        const FlagEntry &entry = m_Flags[i];
        if ((entry.Desc.TargetMask & targetMask) == 0)
            continue;
        if (!entry.Handler)
            continue;

        const TEString *val = args.Values.Find(entry.Desc.LongName);
        if (val)
        {
            entry.Handler(args, *val);
        }
    }
}

TEString CLIRegistry::FormatHelp(const TEString &appName, uint32 targetMask) const
{
    TEArray<ICLICommand *> commands = GetCommands(targetMask);
    TEString out;
    if (!commands.IsEmpty())
        out += "Usage: " + appName + " <command> [options]\n\n";
    else
        out += "Usage: " + appName + " [options]\n\n";

    if (!commands.IsEmpty())
    {
        out += "Commands:\n";
        for (size_t i = 0; i < commands.Size(); ++i)
        {
            ICLICommand *cmd = commands[i];
            out += "  " + cmd->GetName() + "  [" + cmd->GetCategory() + "]  " + cmd->GetSummary() + "\n";
        }
        out += "\n";
    }

    TEArray<CLIFlagDesc> flags = GetFlags(targetMask);
    if (!flags.IsEmpty())
    {
        out += "Flags:\n";
        for (size_t i = 0; i < flags.Size(); ++i)
        {
            const CLIFlagDesc &f = flags[i];
            out += "  --" + f.LongName;
            if (!f.ShortName.IsEmpty())
                out += ", -" + f.ShortName;
            if (!f.Description.IsEmpty())
                out += "  " + f.Description;
            out += "\n";
        }
    }

    return out;
}

TEString CLIRegistry::FormatCommandHelp(const TEString &appName, const ICLICommand &command) const
{
    TEString out;
    out += "Usage: " + appName + " " + command.GetName() + " [options]\n";
    if (!command.GetSummary().IsEmpty())
        out += command.GetSummary() + "\n";

    TEArray<CLIFlagDesc> flags;
    command.GetFlags(flags);
    if (!flags.IsEmpty())
    {
        out += "\nOptions:\n";
        for (size_t i = 0; i < flags.Size(); ++i)
        {
            const CLIFlagDesc &f = flags[i];
            out += "  --" + f.LongName;
            if (!f.ShortName.IsEmpty())
                out += ", -" + f.ShortName;
            if (!f.Description.IsEmpty())
                out += "  " + f.Description;
            out += "\n";
        }
    }
    return out;
}

void CLIRegistry::Clear()
{
    m_Commands.Clear();
    m_Flags.Clear();
}
