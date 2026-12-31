#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "CLI/ProfileCLICommand.hpp"
#include "RenderCommand.hpp"
#include "Time/Instrumentor.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(Profiler, ThreadLocalScopesAndRingBuffer)
{
    Instrumentor &inst = Instrumentor::Get();
    inst.ClearHistory();
    inst.SetPaused(false);
    inst.SetMaxRingFrames(16);
    inst.SetThreadName("TestMainThread");

    inst.BeginFrame();
    {
        TE_PROFILE_CATEGORY("Game", "OuterScope");
        {
            TE_PROFILE_CATEGORY("Physics", "InnerScope");
        }
    }
    inst.RecordMarker("TestFrameMarker");
    inst.RecordGameTime(3.5f);
    inst.RecordRenderStats(12, 240, 480);
    inst.RecordEntityCount(42);
    inst.EndFrame();

    ProfileFrameSnapshot latest;
    TE_CHECK(inst.GetLatestFrame(latest));
    TE_CHECK(latest.Events.Num() >= 2);
    TE_CHECK_EQ(latest.Markers.Num(), static_cast<size_t>(1));
    TE_CHECK_EQ(latest.Markers[0].Label, TEString("TestFrameMarker"));
    TE_CHECK_EQ(latest.Counters.DrawCalls, static_cast<uint32>(12));
    TE_CHECK_EQ(latest.Counters.ActiveEntities, static_cast<uint32>(42));

    bool foundOuter = false;
    bool foundInner = false;
    for (size_t i = 0; i < latest.Events.Num(); ++i)
    {
        const ProfileEvent &ev = latest.Events[i];
        TE_CHECK(ev.ThreadId != 0);
        if (TEString(ev.Name) == "OuterScope")
        {
            foundOuter = true;
            TE_CHECK_EQ(TEString(ev.Category), TEString("Game"));
            TE_CHECK_EQ(ev.Depth, static_cast<uint16>(0));
        }
        else if (TEString(ev.Name) == "InnerScope")
        {
            foundInner = true;
            TE_CHECK_EQ(TEString(ev.Category), TEString("Physics"));
            TE_CHECK_EQ(ev.Depth, static_cast<uint16>(1));
        }
    }
    TE_CHECK(foundOuter);
    TE_CHECK(foundInner);

    // Verify Pause freezes ring buffer
    inst.SetPaused(true);
    TEArray<ProfileFrameSnapshot> beforePause;
    inst.GetFrameHistoryCopy(beforePause);
    inst.BeginFrame();
    inst.EndFrame();
    TEArray<ProfileFrameSnapshot> afterPause;
    inst.GetFrameHistoryCopy(afterPause);
    TE_CHECK_EQ(beforePause.Num(), afterPause.Num());

    inst.SetPaused(false);
    inst.SetMaxRingFrames(300);
    inst.ClearHistory();
}

TE_TEST_CASE(Profiler, ModularCLICommandsAndDumpFormats)
{
    CLIRegistry &cli = CLIRegistry::Get();
    cli.Clear();
    RegisterBuiltInProfileCommand();

    Instrumentor &inst = Instrumentor::Get();
    inst.ClearHistory();
    inst.SetPaused(false);
    inst.SetThreadName("CLITestThread");

    const uint32 mask = TECast<uint32>(ECLITargetApp::All);
    const TEString sessionOut = "Saved/Profiling/Tests/cli_session_test.json";
    const TEString dumpOut = "Saved/Profiling/Tests/cli_dump_test";

    TEArray<TEString> outLines;
    int32 rcStart = cli.DispatchLine("profile start --name UnitTest --format all --out " + sessionOut, mask, &outLines);
    TE_CHECK_EQ(rcStart, TECast<int32>(ECLIExitCode::Ok));
    TE_CHECK(inst.GetSessionStatus().IsRecording);

    inst.BeginFrame();
    {
        TE_PROFILE_CATEGORY("Render", "TestRenderPass");
    }
    outLines.Clear();
    int32 rcMark = cli.DispatchLine("profile mark \"Boss Spawn\"", mask, &outLines);
    TE_CHECK_EQ(rcMark, TECast<int32>(ECLIExitCode::Ok));
    inst.EndFrame();

    outLines.Clear();
    int32 rcStatus = cli.DispatchLine("profile status --json", mask, &outLines);
    TE_CHECK_EQ(rcStatus, TECast<int32>(ECLIExitCode::Ok));
    TE_CHECK(!outLines.IsEmpty());
    TE_CHECK(outLines[0].Contains("\"recording\":true"));

    outLines.Clear();
    int32 rcStop = cli.DispatchLine("profile stop", mask, &outLines);
    TE_CHECK_EQ(rcStop, TECast<int32>(ECLIExitCode::Ok));
    TE_CHECK(!inst.GetSessionStatus().IsRecording);

    TE_CHECK(TEFileSystem::Exists("Saved/Profiling/Tests/cli_session_test.json"));
    TE_CHECK(TEFileSystem::Exists("Saved/Profiling/Tests/cli_session_test.txt"));
    TE_CHECK(TEFileSystem::Exists("Saved/Profiling/Tests/cli_session_test.csv"));

    TEString jsonContent = TEFileSystem::ReadAllText("Saved/Profiling/Tests/cli_session_test.json");
    TE_CHECK(jsonContent.Contains("\"thread_name\""));
    TE_CHECK(jsonContent.Contains("TestRenderPass"));
    TE_CHECK(jsonContent.Contains("Boss Spawn"));

    outLines.Clear();
    int32 rcDump = cli.DispatchLine("profile dump --frames 5 --format all --out " + dumpOut, mask, &outLines);
    TE_CHECK_EQ(rcDump, TECast<int32>(ECLIExitCode::Ok));
    TE_CHECK(TEFileSystem::Exists("Saved/Profiling/Tests/cli_dump_test.json"));
    TE_CHECK(TEFileSystem::Exists("Saved/Profiling/Tests/cli_dump_test.txt"));
    TE_CHECK(TEFileSystem::Exists("Saved/Profiling/Tests/cli_dump_test.csv"));

    // Cleanup temporary test outputs
    TEFileSystem::RemoveAll("Saved/Profiling/Tests");
    inst.ClearHistory();
    cli.Clear();
}

TE_TEST_CASE(Profiler, GpuTimestampsAndExport)
{
    Instrumentor &inst = Instrumentor::Get();
    inst.ClearHistory();
    inst.SetPaused(false);
    inst.SetGpuProfilingAvailable(true);

    // Ensure RHI GPU profiling hooks are safe in headless/uninitialized mode
    RenderCommand::BeginGpuProfileFrame();
    {
        TE_GPU_PROFILE_SCOPE("HeadlessSafePass");
    }
    RenderCommand::EndGpuProfileFrame();

    inst.BeginFrame();
    inst.RecordGpuFrameTime(4.25f);
    inst.RecordGpuScope("LayerStack::OnRender", 2.80f, 100, 0);
    inst.RecordGpuScope("RenderBatcher::Flush", 1.15f, 350, 1);
    inst.RecordGpuScope("TimeGUI::RenderDrawData", 0.90f, 3000, 0);
    inst.EndFrame();

    ProfileFrameSnapshot latest;
    TE_CHECK(inst.GetLatestFrame(latest));
    TE_CHECK(latest.Counters.GpuTimeMs > 4.2f && latest.Counters.GpuTimeMs < 4.3f);
    TE_CHECK_EQ(latest.GpuScopes.Num(), 3u);
    TE_CHECK(TEString(latest.GpuScopes[1].Name) == "RenderBatcher::Flush");
    TE_CHECK_EQ(latest.GpuScopes[1].Depth, 1u);

    TEString gpuOut = "Saved/Profiling/Tests/gpu_dump_test.json";
    TEString summary;
    TE_CHECK(inst.DumpLastFrames(5, gpuOut, EProfileDumpFormat::All, &summary, nullptr));
    TE_CHECK(summary.Contains("GPU Time (ms)"));
    TE_CHECK(summary.Contains("Top GPU Passes"));
    TE_CHECK(summary.Contains("RenderBatcher::Flush"));

    TEString jsonContent = TEFileSystem::ReadAllText("Saved/Profiling/Tests/gpu_dump_test.json");
    TE_CHECK(jsonContent.Contains("\"name\":\"GPU\""));
    TE_CHECK(jsonContent.Contains("\"GpuMs\":"));
    TE_CHECK(jsonContent.Contains("\"cat\":\"GPU\""));
    TE_CHECK(jsonContent.Contains("RenderBatcher::Flush"));

    TEString csvContent = TEFileSystem::ReadAllText("Saved/Profiling/Tests/gpu_dump_test.csv");
    TE_CHECK(csvContent.Contains("FrameIndex,FrameMs,GpuMs,FPS"));

    TEFileSystem::RemoveAll("Saved/Profiling/Tests");
    inst.SetGpuProfilingAvailable(false);
    inst.ClearHistory();
}

TE_TEST_CASE(Profiler, CircularRingWrapAndSummaryAPI)
{
    Instrumentor &inst = Instrumentor::Get();
    inst.ClearHistory();
    inst.SetPaused(false);
    inst.SetMaxRingFrames(10); // Minimum ring capacity is 10

    // Push 25 frames into a 10-slot circular ring to exercise multiple wrap-arounds
    for (int i = 1; i <= 25; ++i)
    {
        inst.BeginFrame();
        {
            TE_PROFILE_CATEGORY("Game", "WrapScope");
        }
        inst.RecordEntityCount(static_cast<uint32>(i * 10));
        if (i == 20)
            inst.RecordMarker("MarkerTwenty");
        inst.EndFrame();
    }

    TEArray<ProfileFrameSummary> summaries;
    inst.GetFrameSummariesCopy(summaries);
    TE_CHECK_EQ(summaries.Num(), static_cast<size_t>(10));

    // Oldest kept frame should be #16 (ActiveEntities == 160), newest #25 (ActiveEntities == 250)
    for (size_t idx = 0; idx < summaries.Num(); ++idx)
    {
        const uint32 expectedEntities = static_cast<uint32>((16 + idx) * 10);
        TE_CHECK_EQ(summaries[idx].Counters.ActiveEntities, expectedEntities);
        if (idx > 0)
            TE_CHECK(summaries[idx].FrameIndex > summaries[idx - 1].FrameIndex);
    }
    TE_CHECK_EQ(summaries[4].MarkerCount, static_cast<uint32>(1));
    TE_CHECK_EQ(summaries[4].FirstMarkerLabel, TEString("MarkerTwenty"));

    // Verify GetFrameSnapshotAt matches logical circular indices and rejects out-of-range
    ProfileFrameSnapshot snap0;
    ProfileFrameSnapshot snap9;
    ProfileFrameSnapshot snapOob;
    TE_CHECK(inst.GetFrameSnapshotAt(0, snap0));
    TE_CHECK(inst.GetFrameSnapshotAt(9, snap9));
    TE_CHECK(!inst.GetFrameSnapshotAt(10, snapOob));
    TE_CHECK_EQ(snap0.Counters.ActiveEntities, static_cast<uint32>(160));
    TE_CHECK_EQ(snap9.Counters.ActiveEntities, static_cast<uint32>(250));
    TE_CHECK(snap9.Events.Num() >= 1u);

    ProfileFrameSnapshot latest;
    TE_CHECK(inst.GetLatestFrame(latest));
    TE_CHECK_EQ(latest.FrameIndex, snap9.FrameIndex);

    TEArray<ProfileFrameSnapshot> fullCopy;
    inst.GetFrameHistoryCopy(fullCopy);
    TE_CHECK_EQ(fullCopy.Num(), static_cast<size_t>(10));
    TE_CHECK_EQ(fullCopy[0].FrameIndex, snap0.FrameIndex);
    TE_CHECK_EQ(fullCopy[9].FrameIndex, snap9.FrameIndex);

    inst.SetMaxRingFrames(300);
    inst.ClearHistory();
}
