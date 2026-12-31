#pragma once

#include "Editor/ECS/EditorWorld.hpp"
#include "Events/Event.h"
#include "Time/Instrumentor.hpp"
#include "Time/Timestep.hpp"
#include "TimeGUI.hpp"

struct MemoryAllocation
{
    TEString className;
    size_t count = 0;
    size_t sizeBytes = 0;
    bool isHeap = true;
};

struct PerformanceMetrics
{
    float fps = 0.0f;
    float frameTime = 0.0f;
    float cpuUsage = 0.0f;
    float ramUsage = 0.0f;
    float gpuUsage = 0.0f;
    uint32_t drawCalls = 0;
    uint32_t triangles = 0;
    uint32_t vertices = 0;
    uint32_t textures = 0;
    uint32_t shaders = 0;
    float gpuMemory = 0.0f;
    float vramUsage = 0.0f;

    // Timing Breakdown (in ms)
    float gameTime = 0.0f;
    float renderTime = 0.0f;
    float physicsTime = 0.0f;
    float uiTime = 0.0f;
};

class TE_API ProfilingLayer
{
public:
    ProfilingLayer();
    ~ProfilingLayer();

    static ProfilingLayer *GetInstance() { return s_Instance; }

    TEString GetID() const { return "ProfilerPanel"; }
    TEString GetTitle() const { return "Profiling Tool"; }
    bool IsWindowMenuExposed() const { return true; }
    bool IsDefaultOpen() const { return false; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::None; }
    void OnTimeGUIRender(TERef<EditorLayer> editor)
    {
        (void)editor;
        OnTimeGUIRender();
    }

    void OnAttach();
    void OnDetach();
    void OnUpdate(Timestep ts = Timestep());
    void OnTimeGUIRender();
    void OnEvent(Event &event);

    // ===== Performance Tracking =====
    void BeginFrame();
    void EndFrame();
    void RecordDrawCall();
    void RecordTriangle(uint32_t count);
    void RecordVertex(uint32_t count);
    void RecordTexture(uint32_t count);
    void RecordShader(uint32_t count);

    // ===== Timing Registration =====
    void RecordGameTime(float ms) { m_CurrentMetrics.gameTime = ms; }
    void RecordRenderTime(float ms) { m_CurrentMetrics.renderTime = ms; }
    void RecordPhysicsTime(float ms) { m_CurrentMetrics.physicsTime = ms; }
    void RecordUITime(float ms) { m_CurrentMetrics.uiTime = ms; }

    // ===== System Info =====
    void UpdateSystemMetrics();
    void UpdateGPUMetrics();

    // ===== Getters =====
    const PerformanceMetrics &GetCurrentMetrics() const { return m_CurrentMetrics; }
    float GetAverageFPS() const;
    float GetAverageFrameTime() const;
    float GetAverageCPUUsage() const;
    float GetAverageRAMUsage() const;
    float GetAverageGPUUsage() const;

    // ===== Settings =====
    void SetMaxHistorySize(size_t size)
    {
        m_MaxHistorySize = size < 10 ? 10 : size;
        Instrumentor::Get().SetMaxRingFrames(TECast<uint32>(m_MaxHistorySize));
    }
    void SetUpdateInterval(float interval) { m_UpdateInterval = interval; }
    void SetShowDetailedInfo(bool show) { m_ShowDetailedInfo = show; }
    void SetShowGraphs(bool show) { m_ShowGraphs = show; }
    void SetFloating(bool floating) { m_IsFloating = floating; }
    void SetVisible(bool visible)
    {
        m_Visible = visible;
        m_IsVisible = visible;
    }
    bool IsVisible() const { return m_Visible || m_IsVisible; }
    void ToggleVisibility() { SetVisible(!IsVisible()); }
    void SetWindowTitle(const TEString &title) { m_WindowTitle = title; }
    void SetWindowPosition(const TEVector2 &pos) { m_WindowPos = pos; }
    void SetWindowSize(const TEVector2 &size) { m_WindowSize = size; }

    // Timing Histories (Standalone TEArray)
    TEArray<float> m_GameTimeHistory;
    TEArray<float> m_RenderTimeHistory;
    TEArray<float> m_PhysicsTimeHistory;
    TEArray<float> m_UITimeHistory;

    // ===== Memory Tracking =====
    static void TrackClassAllocation(const TEString &className, size_t sizeBytes, bool isHeap = true);
    static void TrackClassDeallocation(const TEString &className, size_t sizeBytes, bool isHeap = true);

private:
    bool m_Visible = false;
    static ProfilingLayer *s_Instance;

    enum class EPerformanceStatus : uint8
    {
        Good,
        Notice,
        Critical
    };

    enum class ECpuViewMode : uint8
    {
        Split = 0,
        FlameGraph,
        CallTree,
        Hotspots
    };

    struct FrameStatsSummary
    {
        float32 AvgMs = 0.0f;
        float32 MinMs = 0.0f;
        float32 MaxMs = 0.0f;
        float32 P95Ms = 0.0f;
        float32 P99Ms = 0.0f;
        float32 AvgFps = 0.0f;
        float32 OnePctLowFps = 0.0f;
    };

    // ===== Performance Data =====
    PerformanceMetrics m_CurrentMetrics;
    EPerformanceStatus m_FPSStatus = EPerformanceStatus::Good;
    float m_SmoothedFPS = 60.0f;

    TEArray<float> m_FPSHistory;
    TEArray<float> m_FrameTimeHistory;
    TEArray<float> m_CPUHistory;
    TEArray<float> m_RAMHistory;
    TEArray<float> m_GPUHistory;
    TEArray<float> m_HeapHistory;
    TEArray<float> m_DrawCallHistory;

    struct HotspotRow
    {
        TEString Name;
        TEString Category;
        TEString IncText;
        TEString SelfText;
        TEString PctText;
        TEString CallsText;
        TEColor CatColor = TEColor::White();
        int64 InclusiveUs = 0;
        int64 SelfUs = 0;
        uint32 Calls = 0;
    };

    struct FlameThreadLane
    {
        uint32 ThreadId = 0;
        TEString Label;
        uint16 MaxDepth = 0;
        TEArray<size_t> EventIndices;
    };

    // Lightweight ring-buffer summaries + single selected frame snapshot from Instrumentor
    TEArray<ProfileFrameSummary> m_CachedSummaries;
    FrameStatsSummary m_CachedStats;
    TEString m_CachedToolbarFpsText;
    TEString m_CachedToolbarMetaText;
    TEColor m_CachedToolbarFpsColor = TEColor(0.2f, 0.92f, 0.35f, 1.0f);
    ProfileFrameSnapshot m_SelectedFrameSnap;
    bool m_HasSelectedFrameSnap = false;
    int32 m_LastPulledSelectedIndex = -2;
    TETimePoint m_LastSnapshotPullTime;
    TEArray<HotspotRow> m_CachedHotspots;
    uint64 m_CachedHotspotsFrameIdx = 0;
    bool m_CachedHotspotsBySelf = false;
    TEString m_CachedHotspotsFilter;
    uint64 m_CachedFlameFrameIdx = 0;
    int64 m_CachedFlameMinTs = 0;
    int64 m_CachedFlameSpanUs = 1;
    uint16 m_CachedFlameGpuMaxDepth = 0;
    int64 m_CachedFlameGpuSpanUs = 1;
    TEString m_CachedFlameGpuHeader;
    TEArray<FlameThreadLane> m_CachedFlameLanes;
    TEMap<uint32, TEString> m_CachedThreadNames;
    int32 m_SelectedFrameIndex = -1; // -1 = follow latest live frame

    // CPU Profiler UI State
    ECpuViewMode m_CpuViewMode = ECpuViewMode::Split;
    TEString m_ScopeSearchFilter;
    float32 m_FlameZoom = 1.0f;
    bool m_SortHotspotsBySelf = false;
    TEString m_LastActionMessage;

    // Memory Allocations Tracking
    TEMap<TEString, MemoryAllocation> m_ClassAllocations;

    // ===== Timing =====
    TETimePoint m_LastFrameTime;
    TETimePoint m_LastUpdateTime;
    float m_UpdateInterval = 0.1f;
    float m_AccumulatedTime = 0.0f;
    uint32_t m_FrameCount = 0;

    // ===== Display Settings =====
    size_t m_MaxHistorySize = 300;
    bool m_ShowDetailedInfo = true;
    bool m_ShowGraphs = true;
    bool m_ShowSystemInfo = true;

    // ===== Window Settings =====
    TEVector2 m_WindowSize = TEVector2(920, 640);
    TEVector2 m_WindowPos = TEVector2(80, 96);
    bool m_WindowResizable = true;
    bool m_IsFloating = false;
    bool m_IsVisible = false;
    TEString m_WindowTitle = "Performance Monitor";

    // ===== Colors =====
    TEColor m_FPSColor = TEColor(0.2f, 0.92f, 0.35f, 1.0f);
    TEColor m_CPUColor = TEColor(1.0f, 0.8f, 0.2f, 1.0f);
    TEColor m_RAMColor = TEColor(0.2f, 0.8f, 1.0f, 1.0f);
    TEColor m_GPUColor = TEColor(1.0f, 0.4f, 0.8f, 1.0f);
    TEColor m_WarningColor = TEColor(1.0f, 0.55f, 0.0f, 1.0f);
    TEColor m_CriticalColor = TEColor(1.0f, 0.2f, 0.2f, 1.0f);

    TimeGUISignalID m_DirtySignal = 0;
    float m_FlameScrollY = 0.0f;

    // ===== System Info =====
    TEString m_CPUName;
    TEString m_GPUName;
    uint32_t m_CPUCores = 0;
    uint32_t m_RAMTotal = 0;
    uint32_t m_VRAMTotal = 0;

    // ===== Helper Functions =====
    void RenderPerformanceWindow();
    void RenderToolbar(const FrameStatsSummary &stats);
    void RenderFrameScrubber();
    void RenderCpuProfilerTab(const ProfileFrameSnapshot *selectedFrame);
    void RenderFlameGraph(const ProfileFrameSnapshot &frame, float32 height);
    void RenderCallTreeTable(const ProfileFrameSnapshot &frame);
    void RenderHotspotsTable(const ProfileFrameSnapshot &frame);
    void RenderSystemInfo(const FrameStatsSummary &stats, const ProfileFrameSnapshot *selectedFrame);
    void RenderRenderingInfo(const ProfileFrameSnapshot *selectedFrame);
    void RenderMemoryInfo();
    void RenderSubsystemsTab(const ProfileFrameSnapshot *selectedFrame);
    void RenderPerformanceGraphs();

    void RenderGraph(const TEString &title, const TEArray<float> &data, const TEColor &color, float minValue = 0.0f,
                     float maxValue = 100.0f);
    void UpdateMetrics();
    FrameStatsSummary ComputeFrameStats() const;
    float GetSystemCPUUsage();
    float GetSystemRAMUsage();
    float GetSystemGPUUsage();
    void GetSystemInfo();
    void PushHistorySample(TEArray<float> &history, float value);

    // ===== Graph Rendering =====
    void DrawLineGraph(const TimeGUIDrawList &drawList, const TEVector2 &pos, const TEVector2 &size,
                       const TEArray<float> &data, const TEColor &color, float minValue, float maxValue,
                       const TEString &label);

    void ResetCountersIfNewFrame();

    // ===== Utility Functions =====
    static TEColor GetCategoryColor(const char *category, float alpha = 0.9f);
    TEString FormatBytes(uint64_t bytes);
    TEColor GetColorForValue(float value, float warningThreshold, float criticalThreshold);

    uint32_t m_LastResetFrame = 0;
};
