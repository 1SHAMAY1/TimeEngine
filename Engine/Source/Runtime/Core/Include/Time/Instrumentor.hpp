#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Threading/Threading.hpp"

enum class EProfileDumpFormat : uint8
{
    ChromeTraceJson = 0,
    SummaryText,
    Csv,
    All
};

struct ProfileResult
{
    TEString Name;
    long long Start = 0;
    long long ElapsedTime = 0;
    size_t ThreadID = 0;
};

struct ProfileEvent
{
    const char *Name = "";
    const char *Category = "General";
    int64 StartUs = 0;
    int64 DurationUs = 0;
    uint32 ThreadId = 0;
    uint16 Depth = 0;
};

struct ProfileMarker
{
    TEString Label;
    int64 TimestampUs = 0;
    uint32 ThreadId = 0;
};

struct ProfileMemoryTag
{
    TEString Tag;
    int64 ActiveBytes = 0;
    int64 PeakBytes = 0;
    uint32 AllocCount = 0;
};

struct ProfileGpuScope
{
    const char *Name = "";
    float32 DurationMs = 0.0f;
    int64 StartUs = 0;
    uint16 Depth = 0;
};

struct ProfileFrameCounters
{
    float32 FrameTimeMs = 0.0f;
    float32 Fps = 0.0f;
    float32 GameTimeMs = 0.0f;
    float32 RenderTimeMs = 0.0f;
    float32 PhysicsTimeMs = 0.0f;
    float32 UITimeMs = 0.0f;
    float32 GpuTimeMs = 0.0f;
    uint32 DrawCalls = 0;
    uint32 Triangles = 0;
    uint32 Vertices = 0;
    uint32 Textures = 0;
    uint32 Shaders = 0;
    uint32 ActiveEntities = 0;
    float32 ProcessPrivateMB = 0.0f;
    float32 WorkingSetMB = 0.0f;
};

struct ProfileFrameSnapshot
{
    uint64 FrameIndex = 0;
    int64 FrameStartUs = 0;
    int64 FrameEndUs = 0;
    ProfileFrameCounters Counters;
    TEArray<ProfileEvent> Events;
    TEArray<ProfileGpuScope> GpuScopes;
    TEArray<ProfileMarker> Markers;
};

struct ProfileFrameSummary
{
    uint64 FrameIndex = 0;
    ProfileFrameCounters Counters;
    uint32 EventCount = 0;
    uint32 MarkerCount = 0;
    TEString FirstMarkerLabel;
};

struct ProfileSessionStatus
{
    bool IsRecording = false;
    bool IsPaused = false;
    TEString SessionName;
    TEString OutputPath;
    EProfileDumpFormat Format = EProfileDumpFormat::ChromeTraceJson;
    uint64 RecordedFrames = 0;
    uint64 RecordedEvents = 0;
    float32 ElapsedSeconds = 0.0f;
    uint32 BufferedFrames = 0;
    uint32 RingCapacity = 300;
};

struct InstrumentationSession
{
    TEString Name;
    TEString OutputBasePath;
    EProfileDumpFormat Format = EProfileDumpFormat::ChromeTraceJson;
    int64 StartTimeUs = 0;
    uint64 RecordedFrames = 0;
    uint64 RecordedEvents = 0;
};

struct NetworkTelemetrySample
{
    uint32_t Tick = 0;
    size_t BytesSent = 0;
    size_t BytesReceived = 0;
    float PingMs = 0.0f;
    uint32_t RollbackFrames = 0;
    uint32_t RpcCount = 0;
};

struct NetworkTelemetrySummary
{
    size_t TotalBytesSent = 0;
    size_t TotalBytesReceived = 0;
    size_t TotalRollbacks = 0;
    TEArray<NetworkTelemetrySample> RecentSamples;
    TEMap<TEString, size_t> RpcStats;
};

struct ThreadLocalProfileBuffer;

class TE_API Instrumentor
{
public:
    Instrumentor();
    ~Instrumentor();

    // ===== Session & Dump Control =====
    void BeginSession(const TEString &name, const TEString &filepath = "",
                      EProfileDumpFormat format = EProfileDumpFormat::ChromeTraceJson);
    bool EndSession(TEString *outSummary = nullptr, TEString *outWrittenPath = nullptr);
    bool DumpLastFrames(uint32 frameCount = 120, const TEString &filepath = "",
                        EProfileDumpFormat format = EProfileDumpFormat::All, TEString *outSummary = nullptr,
                        TEString *outWrittenPath = nullptr);

    ProfileSessionStatus GetSessionStatus() const;
    void ClearHistory();

    // ===== Frame Lifecycle =====
    void BeginFrame();
    void EndFrame();
    void SetPaused(bool paused);
    bool IsPaused() const;
    void SetMaxRingFrames(uint32 maxFrames);
    uint32 GetMaxRingFrames() const;

    // ===== Thread Metadata =====
    void SetThreadName(const char *name);
    static uint32 GetCurrentThreadId();
    TEString GetThreadName(uint32 threadId) const;
    void GetThreadNamesCopy(TEMap<uint32, TEString> &outNames) const;

    // ===== Scope, Marker & Counter Recording =====
    void WriteProfile(const ProfileResult &result);
    void WriteScopeEvent(const char *name, const char *category, int64 startUs, int64 durationUs, uint16 depth);
    const char *InternScopeName(const TEString &str);
    void RecordMarker(const TEString &label);
    void RecordMemoryDelta(const TEString &tag, int64 deltaBytes);

    void RecordGameTime(float32 ms);
    void RecordRenderTime(float32 ms);
    void RecordPhysicsTime(float32 ms);
    void RecordUITime(float32 ms);
    void RecordGpuFrameTime(float32 ms);
    void RecordGpuScope(const char *name, float32 durationMs, int64 startUs = 0, uint16 depth = 0);
    void SetGpuProfilingAvailable(bool available);
    bool IsGpuProfilingAvailable() const;
    void RecordRenderStats(uint32 drawCalls, uint32 triangles, uint32 vertices, uint32 textures = 0,
                           uint32 shaders = 0);
    void RecordEntityCount(uint32 count);
    void RecordProcessMemoryMB(float32 privateMB, float32 workingSetMB);

    // ===== Network Telemetry =====
    void RecordNetworkSample(const NetworkTelemetrySample &sample);
    void RecordNetworkRpc(const TEString &rpcName, size_t payloadBytes);
    NetworkTelemetrySummary GetNetworkSummaryCopy() const;

    // ===== Live Read API (Thread-Safe Snapshots for UI / CLI) =====
    void GetFrameHistoryCopy(TEArray<ProfileFrameSnapshot> &outFrames) const;
    void GetFrameSummariesCopy(TEArray<ProfileFrameSummary> &outSummaries) const;
    bool GetFrameSnapshotAt(size_t logicalIndex, ProfileFrameSnapshot &outFrame) const;
    bool GetLatestFrame(ProfileFrameSnapshot &outFrame) const;
    void GetMemoryTagsCopy(TEArray<ProfileMemoryTag> &outTags) const;

    // ===== Formatting Helpers =====
    static EProfileDumpFormat ParseFormat(const TEString &formatStr);
    static TEString FormatToString(EProfileDumpFormat format);
    static TEString BuildDefaultDumpPath(const TEString &sessionName, const TEString &extension = ".json");

    // ===== Internal Thread Buffer Registration =====
    void RegisterThreadBuffer(ThreadLocalProfileBuffer *buffer);
    void UnregisterThreadBuffer(ThreadLocalProfileBuffer *buffer);

    static bool IsAlive();
    static bool IsDestroyed();
    static Instrumentor &Get();

private:
    static TEString BuildChromeTraceJson(const TEArray<ProfileFrameSnapshot> &frames,
                                         const TEMap<uint32, TEString> &threadNames, size_t totalNetBytesSent,
                                         size_t totalNetBytesReceived, size_t totalNetRollbacks);
    static TEString BuildSummaryText(const TEArray<ProfileFrameSnapshot> &frames, const TEString &title);
    static TEString BuildCsv(const TEArray<ProfileFrameSnapshot> &frames);
    static bool WriteExportFiles(const TEArray<ProfileFrameSnapshot> &frames,
                                 const TEMap<uint32, TEString> &threadNames, size_t totalNetBytesSent,
                                 size_t totalNetBytesReceived, size_t totalNetRollbacks, const TEString &sessionName,
                                 const TEString &basePath, EProfileDumpFormat format, TEString *outSummary,
                                 TEString *outPrimaryPath);
    const char *InternDynamicString(const TEString &str);

    mutable TEMutex m_Mutex;
    TEScope<InstrumentationSession> m_CurrentSession;
    TEArray<ProfileFrameSnapshot> m_SessionFrames;
    TEArray<ProfileFrameSnapshot> m_FrameRing;
    size_t m_RingHead = 0;  // Index of oldest valid frame in m_FrameRing
    size_t m_RingCount = 0; // Number of valid frames currently stored in m_FrameRing
    uint32 m_MaxRingFrames = 300;
    uint64 m_FrameCounter = 0;
    int64 m_CurrentFrameStartUs = 0;
    bool m_FrameInProgress = false;
    bool m_Paused = false;

    ProfileFrameCounters m_PendingCounters;
    TEArray<ProfileGpuScope> m_PendingGpuScopes;
    TEArray<ProfileMarker> m_PendingMarkers;
    bool m_GpuProfilingAvailable = false;

    TEMap<uint32, TEString> m_ThreadNames;
    TEArray<ThreadLocalProfileBuffer *> m_ThreadBuffers;
    TEMap<TEString, ProfileMemoryTag> m_MemoryTags;
    TEArray<TEScope<TEString>> m_InternedStrings;

    TEArray<NetworkTelemetrySample> m_NetworkSamples;
    TEMap<TEString, size_t> m_RpcStats;
    size_t m_TotalNetBytesSent = 0;
    size_t m_TotalNetBytesReceived = 0;
    size_t m_TotalNetRollbacks = 0;
};

class TE_API InstrumentationTimer
{
public:
    explicit InstrumentationTimer(const char *name, const char *category = "General");
    ~InstrumentationTimer();

    void Stop();

private:
    const char *m_Name;
    const char *m_Category;
    TETimePoint m_StartTimepoint;
    uint16 m_Depth;
    bool m_Stopped;
};

#ifndef TE_PROFILE
#if defined(TE_SHIPPING)
#define TE_PROFILE 0
#else
#define TE_PROFILE 1
#endif
#endif

#if TE_PROFILE && !defined(TE_PROFILE_FILE_DISABLE)
#define TE_PROFILE_BEGIN_SESSION(name, filepath) Instrumentor::Get().BeginSession(name, filepath)
#define TE_PROFILE_END_SESSION() Instrumentor::Get().EndSession()
#define TE_PROFILE_FRAME_BEGIN() Instrumentor::Get().BeginFrame()
#define TE_PROFILE_FRAME_END() Instrumentor::Get().EndFrame()
#define TE_PROFILE_THREAD(name) Instrumentor::Get().SetThreadName(name)
#define TE_PROFILE_MARKER(label) Instrumentor::Get().RecordMarker(label)
#define TE_PROFILE_SCOPE(name) InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(name, "General")
#define TE_PROFILE_CATEGORY(category, name) InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(name, category)
#define TE_PROFILE_MEMORY(tag, bytes)                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!Instrumentor::IsDestroyed())                                                                              \
            Instrumentor::Get().RecordMemoryDelta(tag, static_cast<int64>(bytes));                                     \
    } while (0)
#if defined(__GNUC__) || (defined(__MWERKS__) && (__MWERKS__ >= 0x3000)) || (defined(__ICC) && (__ICC >= 600)) ||      \
    defined(__ghs__)
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__PRETTY_FUNCTION__, "Function")
#elif defined(__DMC__) && (__DMC__ >= 0x810)
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__PRETTY_FUNCTION__, "Function")
#elif defined(__FUNCSIG__)
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__FUNCSIG__, "Function")
#elif (defined(__INTEL_COMPILER) && (__INTEL_COMPILER >= 600)) || (defined(__IBMCPP__) && (__IBMCPP__ >= 600))
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__FUNCTION__, "Function")
#elif defined(__BORLANDC__) && (__BORLANDC__ >= 0x550)
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__FUNC__, "Function")
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 199901)
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__func__, "Function")
#elif defined(__cplusplus) && (__cplusplus >= 201103)
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__func__, "Function")
#else
#define TE_PROFILE_FUNCTION() InstrumentationTimer TE_CONCAT(teProfileTimer_, __LINE__)(__FUNCTION__, "Function")
#endif
#else
#define TE_PROFILE_BEGIN_SESSION(name, filepath)
#define TE_PROFILE_END_SESSION()
#define TE_PROFILE_FRAME_BEGIN()
#define TE_PROFILE_FRAME_END()
#define TE_PROFILE_THREAD(name)
#define TE_PROFILE_MARKER(label)
#define TE_PROFILE_SCOPE(name)
#define TE_PROFILE_CATEGORY(category, name)
#define TE_PROFILE_MEMORY(tag, bytes)
#define TE_PROFILE_FUNCTION()
#endif
