#pragma once

#include "Editor/Panels/IEditorPanel.hpp"
#include "Time/Instrumentor.hpp"
#include "TimeGUI.hpp"

struct MemoryAllocation
{
    TEString className;
    size_t count = 0;
    size_t sizeBytes = 0;
    bool isHeap = true;
};

struct StackProfileScope
{
    TEString funcName;
    StackProfileScope(const TEString &name, size_t size);
    ~StackProfileScope();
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

class TE_API ProfilingLayer : public IEditorPanel
{
public:
    ProfilingLayer();
    virtual ~ProfilingLayer();

    static ProfilingLayer *GetInstance() { return s_Instance; }

    // IEditorPanel interface overrides
    TEString GetID() const override { return "ProfilerPanel"; }
    TEString GetTitle() const override { return "Profiling Tool"; }
    bool IsWindowMenuExposed() const override { return true; }
    bool IsDefaultOpen() const override { return false; }
    EDockLocation GetDefaultDockLocation() const override { return EDockLocation::None; }
    void OnTimeGUIRender(TERef<EditorLayer> editor) override
    {
        (void)editor;
        OnTimeGUIRender();
    }

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnUpdate(Timestep ts = Timestep()) override;
    virtual void OnTimeGUIRender() override;
    virtual void OnEvent(Event &event) override;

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
    void SetVisible(bool visible) override
    {
        m_Visible = visible;
        m_IsVisible = visible;
    }
    bool IsVisible() const override { return m_Visible || m_IsVisible; }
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
    static void PushStackFrame(const TEString &functionName, size_t sizeBytes);
    static void PopStackFrame(const TEString &functionName);

private:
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
    TEArray<float> m_StackHistory;
    TEArray<float> m_DrawCallHistory;

    // Cached ring-buffer snapshot from Instrumentor
    TEArray<ProfileFrameSnapshot> m_CachedFrames;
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
    TEMap<TEString, size_t> m_ActiveStackFrames;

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
    TEVector2 m_WindowPos = TEVector2(40, 40);
    bool m_WindowResizable = true;
    bool m_IsFloating = false;
    bool m_IsVisible = false;
    TEString m_WindowTitle = "Performance Monitor";

    // ===== Colors =====
    TEVector4 m_FPSColor = TEVector4(0.2f, 0.92f, 0.35f, 1.0f);
    TEVector4 m_CPUColor = TEVector4(1.0f, 0.8f, 0.2f, 1.0f);
    TEVector4 m_RAMColor = TEVector4(0.2f, 0.8f, 1.0f, 1.0f);
    TEVector4 m_GPUColor = TEVector4(1.0f, 0.4f, 0.8f, 1.0f);
    TEVector4 m_WarningColor = TEVector4(1.0f, 0.55f, 0.0f, 1.0f);
    TEVector4 m_CriticalColor = TEVector4(1.0f, 0.2f, 0.2f, 1.0f);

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

    void RenderGraph(const TEString &title, const TEArray<float> &data, const TEVector4 &color, float minValue = 0.0f,
                     float maxValue = 100.0f);
    void UpdateMetrics();
    FrameStatsSummary ComputeFrameStats() const;
    float GetSystemCPUUsage();
    float GetSystemRAMUsage();
    float GetSystemGPUUsage();
    void GetSystemInfo();
    void PushHistorySample(TEArray<float> &history, float value);

    // ===== Graph Rendering =====
    void DrawLineGraph(TimeGUI::TimeGUIDrawList drawList, const TEVector2 &pos, const TEVector2 &size,
                       const TEArray<float> &data, const TEVector4 &color, float minValue, float maxValue,
                       const TEString &label);

    void ResetCountersIfNewFrame();

    // ===== Utility Functions =====
    static uint32_t GetCategoryColorU32(const char *category, uint8 alpha = 230);
    static TEVector4 GetCategoryColorVec4(const char *category);
    TEString FormatBytes(uint64_t bytes);
    TEVector4 GetColorForValue(float value, float warningThreshold, float criticalThreshold);

    uint32_t m_LastResetFrame = 0;
};
