#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"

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
