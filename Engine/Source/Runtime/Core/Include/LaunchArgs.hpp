#pragma once

#include "PreRequisites.h"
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
        LaunchArgs &args = Get();
        for (int i = 1; i < argc; ++i)
        {
            if (!argv[i])
                continue;

            TEString token(argv[i]);
            if (token == "--game")
            {
                args.IsGameMode = true;
            }
            else if (token == "--server")
            {
                args.IsDedicatedServer = true;
            }
            else if (token == "--listen")
            {
                args.IsListenServer = true;
            }
            else if (token == "--connect" && i + 1 < argc)
            {
                args.ConnectAddress = TEString(argv[++i]);
            }
            else if (token == "--port" && i + 1 < argc)
            {
                args.ServerPort = (uint16_t)TEString(argv[++i]).ToInt();
            }
            else if (token == "--project" && i + 1 < argc)
            {
                args.ProjectPath = TEString(argv[++i]);
            }
            else if (token == "--scene" && i + 1 < argc)
            {
                args.ScenePath = TEString(argv[++i]);
            }
            else if (token == "--title" && i + 1 < argc)
            {
                args.WindowTitle = TEString(argv[++i]);
            }
            else if (token == "--winx" && i + 1 < argc)
            {
                args.WindowX = (int32_t)TEString(argv[++i]).ToInt();
            }
            else if (token == "--winy" && i + 1 < argc)
            {
                args.WindowY = (int32_t)TEString(argv[++i]).ToInt();
            }
            else if (token == "--winw" && i + 1 < argc)
            {
                args.WindowWidth = (uint32_t)TEString(argv[++i]).ToInt();
            }
            else if (token == "--winh" && i + 1 < argc)
            {
                args.WindowHeight = (uint32_t)TEString(argv[++i]).ToInt();
            }
            else if (token == "--simping" && i + 1 < argc)
            {
                args.SimulatedLatencyMs = TEString(argv[++i]).ToFloat();
            }
            else if (token == "--simjitter" && i + 1 < argc)
            {
                args.SimulatedJitterMs = TEString(argv[++i]).ToFloat();
            }
            else if (token == "--simloss" && i + 1 < argc)
            {
                args.PacketLossPercentage = TEString(argv[++i]).ToFloat();
            }
        }
    }
};
