#pragma once

#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "EngineTypes/TEString.hpp"

struct LaunchArgs
{
    bool IsGameMode = false;
    bool IsDedicatedServer = false;
    bool IsListenServer = false;
    TEString ConnectAddress;
    uint16_t ServerPort = 7777;
    TEString ProjectPath;
    TEString ScenePath;
    TEString WindowTitle;
    int32_t WindowX = -1;
    int32_t WindowY = -1;
    uint32_t WindowWidth = 0;
    uint32_t WindowHeight = 0;
    float SimulatedLatencyMs = 0.0f;
    float SimulatedJitterMs = 0.0f;
    float PacketLossPercentage = 0.0f;

    static LaunchArgs &Get()
    {
        static LaunchArgs s_Instance;
        return s_Instance;
    }

    static void Parse(int argc, char **argv)
    {
        const uint32 mask = TECast<uint32>(ECLITargetApp::Runtime);
        CLIRegistry &cli = CLIRegistry::Get();
        cli.RegisterCommonFlags();
        cli.RegisterFlag({"game", "", "Launch in standalone game mode", "false", ECLIFlagType::Bool, mask});
        cli.RegisterFlag({"server", "", "Launch as dedicated server", "false", ECLIFlagType::Bool, mask});
        cli.RegisterFlag({"listen", "", "Launch as listen server", "false", ECLIFlagType::Bool, mask});
        cli.RegisterFlag({"connect", "", "Server address to connect to", "", ECLIFlagType::String, mask});
        cli.RegisterFlag({"port", "", "Server port", "7777", ECLIFlagType::Int, mask});
        cli.RegisterFlag({"project", "", "Project path (.teproj)", "", ECLIFlagType::String, mask});
        cli.RegisterFlag({"scene", "", "Initial scene path (.teasset)", "", ECLIFlagType::String, mask});
        cli.RegisterFlag({"title", "", "Window title override", "", ECLIFlagType::String, mask});
        cli.RegisterFlag({"winx", "", "Window X position", "-1", ECLIFlagType::Int, mask});
        cli.RegisterFlag({"winy", "", "Window Y position", "-1", ECLIFlagType::Int, mask});
        cli.RegisterFlag({"winw", "", "Window width", "0", ECLIFlagType::Int, mask});
        cli.RegisterFlag({"winh", "", "Window height", "0", ECLIFlagType::Int, mask});
        cli.RegisterFlag({"simping", "", "Simulated network latency (ms)", "0", ECLIFlagType::Float, mask});
        cli.RegisterFlag({"simjitter", "", "Simulated network jitter (ms)", "0", ECLIFlagType::Float, mask});
        cli.RegisterFlag({"simloss", "", "Simulated packet loss (%)", "0", ECLIFlagType::Float, mask});

        const CLIParsedArgs parsed = cli.Parse(argc, argv, false);
        LaunchArgs &args = Get();
        args.IsGameMode = parsed.GetBool("game", false);
        args.IsDedicatedServer = parsed.GetBool("server", false);
        args.IsListenServer = parsed.GetBool("listen", false);
        if (parsed.HasFlag("connect"))
            args.ConnectAddress = parsed.GetString("connect");
        if (parsed.HasFlag("port"))
            args.ServerPort = TECast<uint16_t>(parsed.GetInt("port", 7777));
        if (parsed.HasFlag("project"))
            args.ProjectPath = parsed.GetString("project");
        if (parsed.HasFlag("scene"))
            args.ScenePath = parsed.GetString("scene");
        if (parsed.HasFlag("title"))
            args.WindowTitle = parsed.GetString("title");
        if (parsed.HasFlag("winx"))
            args.WindowX = parsed.GetInt("winx", -1);
        if (parsed.HasFlag("winy"))
            args.WindowY = parsed.GetInt("winy", -1);
        if (parsed.HasFlag("winw"))
            args.WindowWidth = TECast<uint32_t>(parsed.GetInt("winw", 0));
        if (parsed.HasFlag("winh"))
            args.WindowHeight = TECast<uint32_t>(parsed.GetInt("winh", 0));
        if (parsed.HasFlag("simping"))
            args.SimulatedLatencyMs = parsed.GetFloat("simping", 0.0f);
        if (parsed.HasFlag("simjitter"))
            args.SimulatedJitterMs = parsed.GetFloat("simjitter", 0.0f);
        if (parsed.HasFlag("simloss"))
            args.PacketLossPercentage = parsed.GetFloat("simloss", 0.0f);
    }
};
