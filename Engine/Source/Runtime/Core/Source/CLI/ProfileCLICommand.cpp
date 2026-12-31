#include "PreRequisites.h"
#include "CLI/ProfileCLICommand.hpp"
#include "CLI/CLIRegistry.hpp"
#include "Time/Instrumentor.hpp"

static void PrintProfileUsage()
{
    CLIRegistry::EmitOutput("Usage: profile <subcommand> [options]");
    CLIRegistry::EmitOutput("Subcommands:");
    CLIRegistry::EmitOutput(
        "  start [--name <session>] [--out <path>] [--format json|summary|csv|all]  Start recording session");
    CLIRegistry::EmitOutput(
        "  stop                                                                     Stop session & write capture");
    CLIRegistry::EmitOutput(
        "  dump [--frames <N>] [--format json|summary|csv|all] [--out <path>]       Dump last N buffered frames");
    CLIRegistry::EmitOutput(
        "  status [--json]                                                          Show profiler session & buffer status");
    CLIRegistry::EmitOutput(
        "  mark <label>                                                             Record an instant timeline marker");
    CLIRegistry::EmitOutput(
        "  clear                                                                    Clear ring buffer & telemetry");
}

static int32 ExecuteProfileCommand(const CLIParsedArgs &args)
{
    if (args.HasFlag("help") || args.HasFlag("h") || args.Positionals.IsEmpty())
    {
        PrintProfileUsage();
        return TECast<int32>(ECLIExitCode::Ok);
    }

    const TEString sub = args.Positionals[0].ToLower();
    Instrumentor &inst = Instrumentor::Get();

    if (sub == "help")
    {
        PrintProfileUsage();
        return TECast<int32>(ECLIExitCode::Ok);
    }

    if (sub == "start")
    {
        TEString name = args.GetString("name", "Capture");
        if (name == "Capture" && args.Positionals.Num() >= 2)
            name = args.Positionals[1];
        TEString outPath = args.GetString("out", "");
        EProfileDumpFormat fmt = Instrumentor::ParseFormat(args.GetString("format", "all"));

        inst.BeginSession(name, outPath, fmt);
        ProfileSessionStatus st = inst.GetSessionStatus();
        CLIRegistry::EmitOutput("[Profiler] Recording started: '" + st.SessionName + "' (format=" +
                                Instrumentor::FormatToString(st.Format) + ", out=" + st.OutputPath + ")");
        return TECast<int32>(ECLIExitCode::Ok);
    }

    if (sub == "stop")
    {
        ProfileSessionStatus before = inst.GetSessionStatus();
        if (!before.IsRecording)
        {
            CLIRegistry::EmitOutput("[Profiler] No active recording session. Use 'profile start' or 'profile dump'.");
            return TECast<int32>(ECLIExitCode::ExecutionFailed);
        }

        TEString summary;
        TEString writtenPath;
        bool ok = inst.EndSession(&summary, &writtenPath);
        if (!ok)
        {
            CLIRegistry::EmitOutput("[Profiler] Failed to write profiling capture.");
            return TECast<int32>(ECLIExitCode::ExecutionFailed);
        }

        CLIRegistry::EmitOutput("[Profiler] Recording stopped. Saved capture: " + writtenPath);
        if (!summary.IsEmpty())
            CLIRegistry::EmitOutput(summary);
        return TECast<int32>(ECLIExitCode::Ok);
    }

    if (sub == "dump")
    {
        int32 frameCountInt = args.GetInt("frames", 120);
        if (frameCountInt < 0)
            frameCountInt = 0;
        TEString outPath = args.GetString("out", "");
        EProfileDumpFormat fmt = Instrumentor::ParseFormat(args.GetString("format", "all"));

        TEString summary;
        TEString writtenPath;
        bool ok = inst.DumpLastFrames(TECast<uint32>(frameCountInt), outPath, fmt, &summary, &writtenPath);
        if (!ok)
        {
            CLIRegistry::EmitOutput("[Profiler] Dump failed: " +
                                    (summary.IsEmpty() ? TEString("No frames available.") : summary));
            return TECast<int32>(ECLIExitCode::ExecutionFailed);
        }

        CLIRegistry::EmitOutput("[Profiler] Dumped capture to: " + writtenPath);
        if (!summary.IsEmpty())
            CLIRegistry::EmitOutput(summary);
        return TECast<int32>(ECLIExitCode::Ok);
    }

    if (sub == "status")
    {
        ProfileSessionStatus st = inst.GetSessionStatus();
        ProfileFrameSnapshot latest;
        bool hasLatest = inst.GetLatestFrame(latest);

        if (args.GetBool("json", false))
        {
            TEString json = "{";
            json += "\"recording\":" + TEString(st.IsRecording ? "true" : "false") + ",";
            json += "\"paused\":" + TEString(st.IsPaused ? "true" : "false") + ",";
            json += "\"session\":\"" + st.SessionName + "\",";
            json += "\"output\":\"" + st.OutputPath + "\",";
            json += "\"recordedFrames\":" + TEString::FromUInt64(st.RecordedFrames) + ",";
            json += "\"recordedEvents\":" + TEString::FromUInt64(st.RecordedEvents) + ",";
            json += "\"elapsedSeconds\":" + TEString::FromFloat(st.ElapsedSeconds, 2) + ",";
            json += "\"bufferedFrames\":" + TEString::FromUInt64(TECast<uint64>(st.BufferedFrames)) + ",";
            json += "\"ringCapacity\":" + TEString::FromUInt64(TECast<uint64>(st.RingCapacity)) + ",";
            json += "\"fps\":" + TEString::FromFloat(hasLatest ? latest.Counters.Fps : 0.0f, 1) + ",";
            json += "\"frameMs\":" + TEString::FromFloat(hasLatest ? latest.Counters.FrameTimeMs : 0.0f, 2) + ",";
            json += "\"gpuMs\":" + TEString::FromFloat(hasLatest ? latest.Counters.GpuTimeMs : 0.0f, 2) + ",";
            json += "\"gpuAvailable\":" + TEString(inst.IsGpuProfilingAvailable() ? "true" : "false");
            json += "}";
            CLIRegistry::EmitOutput(json);
        }
        else
        {
            CLIRegistry::EmitOutput("[Profiler] Status:");
            CLIRegistry::EmitOutput("  Recording       : " + TEString(st.IsRecording ? "ACTIVE" : "Idle") +
                                    (st.IsPaused ? " (PAUSED)" : ""));
            if (st.IsRecording)
            {
                CLIRegistry::EmitOutput("  Session         : " + st.SessionName + " (" +
                                        TEString::FromFloat(st.ElapsedSeconds, 1) + "s, " +
                                        TEString::FromUInt64(st.RecordedFrames) + " frames, " +
                                        TEString::FromUInt64(st.RecordedEvents) + " events)");
                CLIRegistry::EmitOutput("  Output          : " + st.OutputPath);
            }
            CLIRegistry::EmitOutput("  Ring Buffer     : " + TEString::FromUInt64(TECast<uint64>(st.BufferedFrames)) +
                                    " / " + TEString::FromUInt64(TECast<uint64>(st.RingCapacity)) + " frames");
            if (hasLatest)
            {
                TEString gpuStr = inst.IsGpuProfilingAvailable()
                                      ? (TEString::FromFloat(latest.Counters.GpuTimeMs, 2) + " ms")
                                      : "N/A";
                CLIRegistry::EmitOutput("  Latest Frame    : " + TEString::FromFloat(latest.Counters.Fps, 1) +
                                        " FPS (" + TEString::FromFloat(latest.Counters.FrameTimeMs, 2) +
                                        " ms) | GPU: " + gpuStr + " | DrawCalls: " +
                                        TEString::FromUInt64(TECast<uint64>(latest.Counters.DrawCalls)) +
                                        " | Heap: " + TEString::FromFloat(latest.Counters.ProcessPrivateMB, 1) + " MB");
            }
        }
        return TECast<int32>(ECLIExitCode::Ok);
    }

    if (sub == "mark")
    {
        if (args.Positionals.Num() < 2)
        {
            CLIRegistry::EmitOutput("[Profiler] Usage: profile mark <label>");
            return TECast<int32>(ECLIExitCode::InvalidArgs);
        }
        TEString label;
        for (size_t i = 1; i < args.Positionals.Num(); ++i)
        {
            if (i > 1)
                label += " ";
            label += args.Positionals[i];
        }
        inst.RecordMarker(label);
        CLIRegistry::EmitOutput("[Profiler] Recorded marker: '" + label + "'");
        return TECast<int32>(ECLIExitCode::Ok);
    }

    if (sub == "clear")
    {
        inst.ClearHistory();
        CLIRegistry::EmitOutput("[Profiler] Cleared ring buffer and telemetry history.");
        return TECast<int32>(ECLIExitCode::Ok);
    }

    CLIRegistry::EmitOutput("[Profiler] Unknown subcommand: '" + sub + "'");
    PrintProfileUsage();
    return TECast<int32>(ECLIExitCode::InvalidArgs);
}

CLICommandDescriptor BuildProfileCLICommand()
{
    const uint32 allMask = TECast<uint32>(ECLITargetApp::All);
    CLICommandDescriptor desc;
    desc.Name = "profile";
    desc.Category = "Diagnostics";
    desc.Summary = "Control live profiling sessions and dumps (start|stop|dump|status|mark|clear)";
    desc.TargetMask = allMask;
    desc.Flags.Add({"name", "n", "Session name for profile start", "Session", ECLIFlagType::String, allMask});
    desc.Flags.Add({"out", "o", "Output file path (default: Saved/Profiling/<name>_<ts>.*)", "", ECLIFlagType::String,
                    allMask});
    desc.Flags.Add({"frames", "f", "Number of recent frames to dump (0 = all buffered)", "120", ECLIFlagType::Int,
                    allMask});
    desc.Flags.Add({"format", "", "Output format: json | summary | csv | all", "all", ECLIFlagType::String, allMask});
    desc.Flags.Add({"json", "", "Format status output as JSON", "false", ECLIFlagType::Bool, allMask});
    desc.ExecuteFn = ExecuteProfileCommand;
    return desc;
}

void RegisterBuiltInProfileCommand()
{
    if (CLIRegistry::Get().FindCommand("profile") == nullptr)
        CLIRegistry::Get().RegisterCommand(BuildProfileCLICommand());
}
