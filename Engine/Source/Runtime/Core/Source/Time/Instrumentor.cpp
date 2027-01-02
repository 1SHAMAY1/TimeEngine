#include "PreRequisites.h"
#include "Time/Instrumentor.hpp"
#include "MathUtils.hpp"

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

static TEAtomic<bool> g_InstrumentorAlive{false};
static TEAtomic<bool> g_InstrumentorDestroyed{false};

struct ThreadLocalProfileBuffer
{
    uint32 ThreadId = 0;
    uint16 CurrentDepth = 0;
    bool Registered = false;
    TEMutex BufferMutex;
    TEArray<ProfileEvent> Events;

    ThreadLocalProfileBuffer()
    {
        ThreadId = Instrumentor::GetCurrentThreadId();
        EnsureRegistered();
    }

    ~ThreadLocalProfileBuffer()
    {
        if (Registered && g_InstrumentorAlive)
            Instrumentor::Get().UnregisterThreadBuffer(this);
        Registered = false;
    }

    void EnsureRegistered()
    {
        if (!Registered && g_InstrumentorAlive)
        {
            Instrumentor::Get().RegisterThreadBuffer(this);
            Registered = true;
        }
    }

    void Push(const ProfileEvent &ev)
    {
        EnsureRegistered();
        TELockGuard<TEMutex> lock(BufferMutex);
        if (Events.Num() < 32768)
            Events.Add(ev);
    }

    void DrainInto(TEArray<ProfileEvent> &dest)
    {
        TELockGuard<TEMutex> lock(BufferMutex);
        for (size_t i = 0; i < Events.Num(); ++i)
            dest.Add(Events[i]);
        Events.Clear();
    }
};

static ThreadLocalProfileBuffer &GetThreadLocalBuffer()
{
    static thread_local ThreadLocalProfileBuffer s_Buffer;
    return s_Buffer;
}

static TEString EscapeJsonString(const char *raw)
{
    if (!raw)
        return "";
    TEString s(raw);
    s.Replace("\\", "\\\\");
    s.Replace("\"", "\\\"");
    s.Replace("\n", "\\n");
    s.Replace("\r", "\\r");
    s.Replace("\t", "\\t");
    return s;
}

static TEString StripExtension(const TEString &path)
{
    size_t lastDot = TEString::npos;
    size_t lastSlash = TEString::npos;
    for (size_t i = 0; i < path.Length(); ++i)
    {
        char c = path[i];
        if (c == '/' || c == '\\')
            lastSlash = i;
        else if (c == '.')
            lastDot = i;
    }
    if (lastDot != TEString::npos && (lastSlash == TEString::npos || lastDot > lastSlash))
        return path.Substr(0, lastDot);
    return path;
}

static TEString GetParentDirectory(const TEString &path)
{
    size_t lastSlash = TEString::npos;
    for (size_t i = path.Length(); i > 0; --i)
    {
        char c = path[i - 1];
        if (c == '/' || c == '\\')
        {
            lastSlash = i - 1;
            break;
        }
    }
    if (lastSlash == TEString::npos || lastSlash == 0)
        return "";
    return path.Substr(0, lastSlash);
}

static void SortFloatsAscending(TEArray<float32> &values)
{
    for (size_t i = 1; i < values.Num(); ++i)
    {
        float32 key = values[i];
        size_t j = i;
        while (j > 0 && values[j - 1] > key)
        {
            values[j] = values[j - 1];
            --j;
        }
        values[j] = key;
    }
}

Instrumentor::Instrumentor()
{
    g_InstrumentorDestroyed.store(false);
    g_InstrumentorAlive.store(true);
}

Instrumentor::~Instrumentor()
{
    g_InstrumentorAlive.store(false);
    g_InstrumentorDestroyed.store(true);
    if (m_CurrentSession)
    {
        TEString shutdownSummary;
        EndSession(&shutdownSummary, nullptr);
    }
}

bool Instrumentor::IsAlive() { return g_InstrumentorAlive.load(); }

bool Instrumentor::IsDestroyed() { return g_InstrumentorDestroyed.load(); }

Instrumentor &Instrumentor::Get()
{
    static Instrumentor instance;
    return instance;
}

uint32 Instrumentor::GetCurrentThreadId()
{
#ifdef _WIN32
    return TECast<uint32>(::GetCurrentThreadId());
#else
    pthread_t self = pthread_self();
    uint64 raw = 0;
    const size_t copySize = sizeof(self) < sizeof(raw) ? sizeof(self) : sizeof(raw);
    memcpy(&raw, &self, copySize);
    return TECast<uint32>(raw ^ (raw >> 32));
#endif
}

void Instrumentor::SetThreadName(const char *name)
{
    if (!name || name[0] == '\0')
        return;
    uint32 tid = GetCurrentThreadId();
    // Ensure buffer exists and is registered for this thread (even if created before Instrumentor::Get())
    GetThreadLocalBuffer().EnsureRegistered();
    TELockGuard<TEMutex> lock(m_Mutex);
    m_ThreadNames[tid] = TEString(name);
}

TEString Instrumentor::GetThreadName(uint32 threadId) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    const TEString *found = m_ThreadNames.Find(threadId);
    if (found && !found->IsEmpty())
        return *found;
    return "Thread " + TEString::FromUInt64(TECast<uint64>(threadId));
}

void Instrumentor::GetThreadNamesCopy(TEMap<uint32, TEString> &outNames) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outNames = m_ThreadNames;
}

void Instrumentor::RegisterThreadBuffer(ThreadLocalProfileBuffer *buffer)
{
    if (!buffer)
        return;
    TELockGuard<TEMutex> lock(m_Mutex);
    for (size_t i = 0; i < m_ThreadBuffers.Num(); ++i)
    {
        if (m_ThreadBuffers[i] == buffer)
            return;
    }
    m_ThreadBuffers.Add(buffer);
}

void Instrumentor::UnregisterThreadBuffer(ThreadLocalProfileBuffer *buffer)
{
    if (!buffer)
        return;
    TELockGuard<TEMutex> lock(m_Mutex);
    for (size_t i = 0; i < m_ThreadBuffers.Num(); ++i)
    {
        if (m_ThreadBuffers[i] == buffer)
        {
            m_ThreadBuffers.RemoveAt(i);
            return;
        }
    }
}

const char *Instrumentor::InternDynamicString(const TEString &str)
{
    for (size_t i = 0; i < m_InternedStrings.Num(); ++i)
    {
        if (m_InternedStrings[i] && *m_InternedStrings[i] == str)
            return m_InternedStrings[i]->c_str();
    }
    if (m_InternedStrings.Num() >= 4096)
        return "DynamicScope";
    m_InternedStrings.Add(CreateScope<TEString>(str));
    return m_InternedStrings[m_InternedStrings.Num() - 1]->c_str();
}

const char *Instrumentor::InternScopeName(const TEString &str)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return InternDynamicString(str);
}

EProfileDumpFormat Instrumentor::ParseFormat(const TEString &formatStr)
{
    TEString lower = formatStr.ToLower().Trim();
    if (lower == "json" || lower == "trace" || lower == "perfetto" || lower == "chrome")
        return EProfileDumpFormat::ChromeTraceJson;
    if (lower == "summary" || lower == "txt" || lower == "text")
        return EProfileDumpFormat::SummaryText;
    if (lower == "csv")
        return EProfileDumpFormat::Csv;
    if (lower == "all")
        return EProfileDumpFormat::All;
    return EProfileDumpFormat::ChromeTraceJson;
}

TEString Instrumentor::FormatToString(EProfileDumpFormat format)
{
    switch (format)
    {
    case EProfileDumpFormat::ChromeTraceJson:
        return "json";
    case EProfileDumpFormat::SummaryText:
        return "summary";
    case EProfileDumpFormat::Csv:
        return "csv";
    case EProfileDumpFormat::All:
        return "all";
    default:
        return "json";
    }
}

TEString Instrumentor::BuildDefaultDumpPath(const TEString &sessionName, const TEString &extension)
{
    TEString cleanName = sessionName.IsEmpty() ? "capture" : sessionName;
    cleanName.Replace(" ", "_");
    cleanName.Replace("/", "_");
    cleanName.Replace("\\", "_");
    cleanName.Replace(":", "_");
    int64 stampMs = TETimePoint::Now().TicksNanoseconds / 1000000;
    return "Saved/Profiling/" + cleanName + "_" + TEString::FromInt64(stampMs) + extension;
}

void Instrumentor::BeginSession(const TEString &name, const TEString &filepath, EProfileDumpFormat format)
{
    bool hadSession = false;
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        hadSession = (m_CurrentSession != nullptr);
    }
    if (hadSession)
        EndSession();

    TELockGuard<TEMutex> lock(m_Mutex);
    TEString sessionName = name.IsEmpty() ? "Session" : name;
    TEString resolvedPath = filepath.IsEmpty() ? BuildDefaultDumpPath(sessionName, ".json") : filepath;

    auto session = CreateScope<InstrumentationSession>();
    session->Name = sessionName;
    session->OutputBasePath = resolvedPath;
    session->Format = format;
    session->StartTimeUs = TETimePoint::Now().TicksNanoseconds / 1000;
    session->RecordedFrames = 0;
    session->RecordedEvents = 0;

    m_SessionFrames.Clear();
    m_CurrentSession = TEMove(session);
}

bool Instrumentor::EndSession(TEString *outSummary, TEString *outWrittenPath)
{
    TEArray<ProfileFrameSnapshot> framesToWrite;
    TEString sessionName;
    TEString outputPath;
    EProfileDumpFormat format = EProfileDumpFormat::ChromeTraceJson;
    TEMap<uint32, TEString> threadNames;
    size_t netSent = 0;
    size_t netRecv = 0;
    size_t netRollbacks = 0;

    {
        TELockGuard<TEMutex> lock(m_Mutex);
        if (!m_CurrentSession)
            return false;

        sessionName = m_CurrentSession->Name;
        outputPath = m_CurrentSession->OutputBasePath;
        format = m_CurrentSession->Format;

        // Drain any un-framed events (e.g., headless tests or calls outside BeginFrame/EndFrame)
        TEArray<ProfileEvent> looseEvents;
        for (size_t i = 0; i < m_ThreadBuffers.Num(); ++i)
        {
            if (m_ThreadBuffers[i])
                m_ThreadBuffers[i]->DrainInto(looseEvents);
        }
        if (!looseEvents.IsEmpty() || !m_PendingMarkers.IsEmpty())
        {
            ProfileFrameSnapshot tail;
            tail.FrameIndex = m_FrameCounter;
            tail.FrameStartUs = m_CurrentSession->StartTimeUs;
            tail.FrameEndUs = TETimePoint::Now().TicksNanoseconds / 1000;
            tail.Counters = m_PendingCounters;
            tail.Events = TEMove(looseEvents);
            tail.Markers = TEMove(m_PendingMarkers);
            m_PendingMarkers.Clear();
            m_SessionFrames.Add(TEMove(tail));
        }

        framesToWrite = TEMove(m_SessionFrames);
        m_SessionFrames.Clear();
        m_CurrentSession.reset();
        threadNames = m_ThreadNames;
        netSent = m_TotalNetBytesSent;
        netRecv = m_TotalNetBytesReceived;
        netRollbacks = m_TotalNetRollbacks;
    }

    if (!outSummary)
    {
        if (outWrittenPath)
            *outWrittenPath = outputPath;
        TEThread(
            [frames = TEMove(framesToWrite), names = TEMove(threadNames), netSent, netRecv, netRollbacks, sessionName,
             outputPath, format]()
            {
                WriteExportFiles(frames, names, netSent, netRecv, netRollbacks, sessionName, outputPath, format,
                                 nullptr, nullptr);
            })
            .detach();
        return true;
    }

    return WriteExportFiles(framesToWrite, threadNames, netSent, netRecv, netRollbacks, sessionName, outputPath, format,
                            outSummary, outWrittenPath);
}

bool Instrumentor::DumpLastFrames(uint32 frameCount, const TEString &filepath, EProfileDumpFormat format,
                                  TEString *outSummary, TEString *outWrittenPath)
{
    TEArray<ProfileFrameSnapshot> framesToWrite;
    TEMap<uint32, TEString> threadNames;
    size_t netSent = 0;
    size_t netRecv = 0;
    size_t netRollbacks = 0;
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        const size_t cap = m_FrameRing.Num();
        uint32 available = TECast<uint32>(m_RingCount);
        uint32 count = (frameCount == 0 || frameCount > available) ? available : frameCount;
        size_t startOffset = m_RingCount - count;
        framesToWrite.Reserve(count);
        for (size_t i = 0; i < count && cap > 0; ++i)
        {
            const size_t slotIdx = (m_RingHead + startOffset + i) % cap;
            framesToWrite.Add(m_FrameRing[slotIdx]);
        }
        threadNames = m_ThreadNames;
        netSent = m_TotalNetBytesSent;
        netRecv = m_TotalNetBytesReceived;
        netRollbacks = m_TotalNetRollbacks;
    }

    if (framesToWrite.IsEmpty())
    {
        if (outSummary)
            *outSummary = "No buffered frames available to dump.";
        return false;
    }

    TEString resolvedPath = filepath.IsEmpty() ? BuildDefaultDumpPath("dump", ".json") : filepath;
    if (!outSummary)
    {
        if (outWrittenPath)
            *outWrittenPath = resolvedPath;
        TEThread(
            [frames = TEMove(framesToWrite), names = TEMove(threadNames), netSent, netRecv, netRollbacks, resolvedPath,
             format]()
            {
                WriteExportFiles(frames, names, netSent, netRecv, netRollbacks, "Dump", resolvedPath, format, nullptr,
                                 nullptr);
            })
            .detach();
        return true;
    }

    return WriteExportFiles(framesToWrite, threadNames, netSent, netRecv, netRollbacks, "Dump", resolvedPath, format,
                            outSummary, outWrittenPath);
}

ProfileSessionStatus Instrumentor::GetSessionStatus() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    ProfileSessionStatus st;
    st.IsPaused = m_Paused;
    st.BufferedFrames = TECast<uint32>(m_RingCount);
    st.RingCapacity = m_MaxRingFrames;
    if (m_CurrentSession)
    {
        st.IsRecording = true;
        st.SessionName = m_CurrentSession->Name;
        st.OutputPath = m_CurrentSession->OutputBasePath;
        st.Format = m_CurrentSession->Format;
        st.RecordedFrames = m_CurrentSession->RecordedFrames;
        st.RecordedEvents = m_CurrentSession->RecordedEvents;
        int64 nowUs = TETimePoint::Now().TicksNanoseconds / 1000;
        st.ElapsedSeconds = TECast<float32>(nowUs - m_CurrentSession->StartTimeUs) / 1000000.0f;
    }
    return st;
}

void Instrumentor::ClearHistory()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_FrameRing.Clear();
    m_RingHead = 0;
    m_RingCount = 0;
    m_PendingGpuScopes.Clear();
    m_PendingMarkers.Clear();
    m_MemoryTags.Clear();
    m_NetworkSamples.Clear();
    m_RpcStats.Clear();
    m_TotalNetBytesSent = 0;
    m_TotalNetBytesReceived = 0;
    m_TotalNetRollbacks = 0;
}

void Instrumentor::BeginFrame()
{
    int64 nowUs = TETimePoint::Now().TicksNanoseconds / 1000;
    TELockGuard<TEMutex> lock(m_Mutex);
    m_CurrentFrameStartUs = nowUs;
    m_FrameInProgress = true;
    m_PendingCounters = ProfileFrameCounters{};
}

void Instrumentor::EndFrame()
{
    int64 nowUs = TETimePoint::Now().TicksNanoseconds / 1000;
    TELockGuard<TEMutex> lock(m_Mutex);

    int64 startUs = m_FrameInProgress ? m_CurrentFrameStartUs : nowUs;
    int64 elapsedUs = nowUs - startUs;
    if (elapsedUs < 0)
        elapsedUs = 0;

    const uint64 nextFrameIdx = ++m_FrameCounter;
    const float32 frameMs = TECast<float32>(elapsedUs) / 1000.0f;
    const float32 fps = frameMs > 0.0001f ? (1000.0f / frameMs) : 0.0f;

    // Select destination slot directly inside the circular ring (O(1), reuses existing TEArray capacity)
    ProfileFrameSnapshot tempSnap;
    ProfileFrameSnapshot *target = &tempSnap;
    if (!m_Paused && m_MaxRingFrames > 0)
    {
        if (m_FrameRing.Num() < m_MaxRingFrames)
        {
            m_FrameRing.Add(ProfileFrameSnapshot{});
            target = &m_FrameRing[m_FrameRing.Num() - 1];
            m_RingCount = m_FrameRing.Num();
        }
        else
        {
            const size_t writeIdx = (m_RingHead + m_RingCount) % m_FrameRing.Num();
            if (m_RingCount == m_FrameRing.Num())
                m_RingHead = (m_RingHead + 1) % m_FrameRing.Num();
            else
                ++m_RingCount;
            target = &m_FrameRing[writeIdx];
        }
    }

    target->FrameIndex = nextFrameIdx;
    target->FrameStartUs = startUs;
    target->FrameEndUs = nowUs;
    target->Counters = m_PendingCounters;
    target->Counters.FrameTimeMs = frameMs;
    target->Counters.Fps = fps;
    target->Events.Clear();
    target->GpuScopes.Clear();
    for (size_t g = 0; g < m_PendingGpuScopes.Num(); ++g)
        target->GpuScopes.Add(m_PendingGpuScopes[g]);
    m_PendingGpuScopes.Clear();
    target->Markers.Clear();
    for (size_t m = 0; m < m_PendingMarkers.Num(); ++m)
        target->Markers.Add(TEMove(m_PendingMarkers[m]));
    m_PendingMarkers.Clear();

    for (size_t i = 0; i < m_ThreadBuffers.Num(); ++i)
    {
        if (m_ThreadBuffers[i])
            m_ThreadBuffers[i]->DrainInto(target->Events);
    }

    if (m_CurrentSession)
    {
        m_CurrentSession->RecordedFrames++;
        m_CurrentSession->RecordedEvents += target->Events.Num();
        // Cap in-memory session frames at 3600 (~60s at 60fps) to protect RAM
        if (m_SessionFrames.Num() < 3600)
            m_SessionFrames.Add(*target);
    }

    m_FrameInProgress = false;
}

void Instrumentor::SetPaused(bool paused)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_Paused = paused;
}

bool Instrumentor::IsPaused() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Paused;
}

void Instrumentor::SetMaxRingFrames(uint32 maxFrames)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_MaxRingFrames = maxFrames < 10 ? 10 : (maxFrames > 2000 ? 2000 : maxFrames);
    if (m_FrameRing.Num() > m_MaxRingFrames)
    {
        TEArray<ProfileFrameSnapshot> compacted;
        const size_t cap = m_FrameRing.Num();
        const size_t keep = m_RingCount < m_MaxRingFrames ? m_RingCount : m_MaxRingFrames;
        const size_t skip = m_RingCount - keep;
        compacted.Reserve(keep);
        for (size_t i = 0; i < keep; ++i)
            compacted.Add(TEMove(m_FrameRing[(m_RingHead + skip + i) % cap]));
        m_FrameRing = TEMove(compacted);
        m_RingHead = 0;
        m_RingCount = m_FrameRing.Num();
    }
}

uint32 Instrumentor::GetMaxRingFrames() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_MaxRingFrames;
}

void Instrumentor::WriteProfile(const ProfileResult &result)
{
    const char *internedName = nullptr;
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        internedName = InternDynamicString(result.Name);
    }
    ProfileEvent ev;
    ev.Name = internedName;
    ev.Category = "General";
    ev.StartUs = TECast<int64>(result.Start);
    ev.DurationUs = TECast<int64>(result.ElapsedTime);
    ev.ThreadId = result.ThreadID != 0 ? TECast<uint32>(result.ThreadID) : GetCurrentThreadId();
    ev.Depth = 0;
    GetThreadLocalBuffer().Push(ev);
}

void Instrumentor::WriteScopeEvent(const char *name, const char *category, int64 startUs, int64 durationUs,
                                   uint16 depth)
{
    ThreadLocalProfileBuffer &buf = GetThreadLocalBuffer();
    ProfileEvent ev;
    ev.Name = name ? name : "Unnamed";
    ev.Category = category ? category : "General";
    ev.StartUs = startUs;
    ev.DurationUs = durationUs < 0 ? 0 : durationUs;
    ev.ThreadId = buf.ThreadId;
    ev.Depth = depth;
    buf.Push(ev);
}

void Instrumentor::RecordMarker(const TEString &label)
{
    if (g_InstrumentorDestroyed.load())
        return;
    ProfileMarker marker;
    marker.Label = label;
    marker.TimestampUs = TETimePoint::Now().TicksNanoseconds / 1000;
    marker.ThreadId = GetCurrentThreadId();
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingMarkers.Add(TEMove(marker));
}

void Instrumentor::RecordMemoryDelta(const TEString &tag, int64 deltaBytes)
{
    if (g_InstrumentorDestroyed.load())
        return;
    TELockGuard<TEMutex> lock(m_Mutex);
    ProfileMemoryTag &entry = m_MemoryTags[tag];
    entry.Tag = tag;
    entry.ActiveBytes += deltaBytes;
    if (entry.ActiveBytes < 0)
        entry.ActiveBytes = 0;
    if (entry.ActiveBytes > entry.PeakBytes)
        entry.PeakBytes = entry.ActiveBytes;
    if (deltaBytes > 0)
        entry.AllocCount++;
}

void Instrumentor::RecordGameTime(float32 ms)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.GameTimeMs = ms;
}

void Instrumentor::RecordRenderTime(float32 ms)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.RenderTimeMs = ms;
}

void Instrumentor::RecordPhysicsTime(float32 ms)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.PhysicsTimeMs = ms;
}

void Instrumentor::RecordUITime(float32 ms)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.UITimeMs = ms;
}

void Instrumentor::RecordGpuFrameTime(float32 ms)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.GpuTimeMs = ms < 0.0f ? 0.0f : ms;
}

void Instrumentor::RecordGpuScope(const char *name, float32 durationMs, int64 startUs, uint16 depth)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    ProfileGpuScope scope;
    scope.Name = name ? name : "GpuPass";
    scope.DurationMs = durationMs < 0.0f ? 0.0f : durationMs;
    scope.StartUs = startUs < 0 ? 0 : startUs;
    scope.Depth = depth;
    m_PendingGpuScopes.Add(scope);
}

void Instrumentor::SetGpuProfilingAvailable(bool available)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_GpuProfilingAvailable = available;
}

bool Instrumentor::IsGpuProfilingAvailable() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_GpuProfilingAvailable;
}

void Instrumentor::RecordRenderStats(uint32 drawCalls, uint32 triangles, uint32 vertices, uint32 textures,
                                     uint32 shaders)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.DrawCalls += drawCalls;
    m_PendingCounters.Triangles += triangles;
    m_PendingCounters.Vertices += vertices;
    m_PendingCounters.Textures += textures;
    m_PendingCounters.Shaders += shaders;
}

void Instrumentor::RecordEntityCount(uint32 count)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.ActiveEntities = count;
}

void Instrumentor::RecordProcessMemoryMB(float32 privateMB, float32 workingSetMB)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_PendingCounters.ProcessPrivateMB = privateMB;
    m_PendingCounters.WorkingSetMB = workingSetMB;
}

void Instrumentor::RecordNetworkSample(const NetworkTelemetrySample &sample)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_NetworkSamples.Num() >= 256)
        m_NetworkSamples.RemoveAt(0);
    m_NetworkSamples.Add(sample);
    m_TotalNetBytesSent += sample.BytesSent;
    m_TotalNetBytesReceived += sample.BytesReceived;
    m_TotalNetRollbacks += sample.RollbackFrames;
}

void Instrumentor::RecordNetworkRpc(const TEString &rpcName, size_t payloadBytes)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_RpcStats[rpcName] += payloadBytes;
}

NetworkTelemetrySummary Instrumentor::GetNetworkSummaryCopy() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    NetworkTelemetrySummary out;
    out.TotalBytesSent = m_TotalNetBytesSent;
    out.TotalBytesReceived = m_TotalNetBytesReceived;
    out.TotalRollbacks = m_TotalNetRollbacks;
    out.RecentSamples = m_NetworkSamples;
    out.RpcStats = m_RpcStats;
    return out;
}

void Instrumentor::GetFrameHistoryCopy(TEArray<ProfileFrameSnapshot> &outFrames) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outFrames.Clear();
    const size_t cap = m_FrameRing.Num();
    if (m_RingCount == 0 || cap == 0)
        return;
    outFrames.Reserve(m_RingCount);
    for (size_t i = 0; i < m_RingCount; ++i)
        outFrames.Add(m_FrameRing[(m_RingHead + i) % cap]);
}

void Instrumentor::GetFrameSummariesCopy(TEArray<ProfileFrameSummary> &outSummaries) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outSummaries.Clear();
    const size_t cap = m_FrameRing.Num();
    if (m_RingCount == 0 || cap == 0)
        return;
    outSummaries.Reserve(m_RingCount);
    for (size_t i = 0; i < m_RingCount; ++i)
    {
        const ProfileFrameSnapshot &f = m_FrameRing[(m_RingHead + i) % cap];
        ProfileFrameSummary s;
        s.FrameIndex = f.FrameIndex;
        s.Counters = f.Counters;
        s.EventCount = TECast<uint32>(f.Events.Num());
        s.MarkerCount = TECast<uint32>(f.Markers.Num());
        if (!f.Markers.IsEmpty())
            s.FirstMarkerLabel = f.Markers[0].Label;
        outSummaries.Add(TEMove(s));
    }
}

bool Instrumentor::GetFrameSnapshotAt(size_t logicalIndex, ProfileFrameSnapshot &outFrame) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    const size_t cap = m_FrameRing.Num();
    if (m_RingCount == 0 || cap == 0 || logicalIndex >= m_RingCount)
        return false;
    outFrame = m_FrameRing[(m_RingHead + logicalIndex) % cap];
    return true;
}

bool Instrumentor::GetLatestFrame(ProfileFrameSnapshot &outFrame) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    const size_t cap = m_FrameRing.Num();
    if (m_RingCount == 0 || cap == 0)
        return false;
    outFrame = m_FrameRing[(m_RingHead + m_RingCount - 1) % cap];
    return true;
}

void Instrumentor::GetMemoryTagsCopy(TEArray<ProfileMemoryTag> &outTags) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outTags.Clear();
    for (const auto &pair : m_MemoryTags)
        outTags.Add(pair.second);
}

TEString Instrumentor::BuildChromeTraceJson(const TEArray<ProfileFrameSnapshot> &frames,
                                            const TEMap<uint32, TEString> &threadNames, size_t totalNetBytesSent,
                                            size_t totalNetBytesReceived, size_t totalNetRollbacks)
{
    TEString out;
    out.Reserve(frames.Num() * 4096 + 65536);
    out += "{\"otherData\":{\"engine\":\"TimeEngine\"},\"traceEvents\":[";

    bool first = true;
    auto appendComma = [&]()
    {
        if (!first)
            out += ",";
        first = false;
    };

    // Emit thread name metadata events so Perfetto / chrome://tracing label each lane
    bool hasAnyGpuScopes = false;
    for (size_t f = 0; f < frames.Num(); ++f)
    {
        if (!frames[f].GpuScopes.IsEmpty())
        {
            hasAnyGpuScopes = true;
            break;
        }
    }

    static constexpr uint32 kGpuPseudoThreadId = 4294967294u;
    if (hasAnyGpuScopes)
    {
        appendComma();
        out += "{\"name\":\"thread_name\",\"ph\":\"M\",\"pid\":0,\"tid\":";
        out += TEString::FromUInt64(TECast<uint64>(kGpuPseudoThreadId));
        out += ",\"args\":{\"name\":\"GPU\"}}";
    }

    for (const auto &pair : threadNames)
    {
        appendComma();
        out += "{\"name\":\"thread_name\",\"ph\":\"M\",\"pid\":0,\"tid\":";
        out += TEString::FromUInt64(TECast<uint64>(pair.first));
        out += ",\"args\":{\"name\":\"";
        out += EscapeJsonString(pair.second.c_str());
        out += "\"}}";
    }

    for (size_t f = 0; f < frames.Num(); ++f)
    {
        const ProfileFrameSnapshot &snap = frames[f];

        // Emit counter tracks per frame
        if (snap.FrameEndUs > 0)
        {
            appendComma();
            out += "{\"name\":\"FrameMetrics\",\"ph\":\"C\",\"pid\":0,\"ts\":";
            out += TEString::FromInt64(snap.FrameEndUs);
            out += ",\"args\":{\"FrameMs\":";
            out += TEString::FromFloat(snap.Counters.FrameTimeMs, 3);
            out += ",\"GpuMs\":";
            out += TEString::FromFloat(snap.Counters.GpuTimeMs, 3);
            out += ",\"FPS\":";
            out += TEString::FromFloat(snap.Counters.Fps, 1);
            out += ",\"DrawCalls\":";
            out += TEString::FromUInt64(TECast<uint64>(snap.Counters.DrawCalls));
            out += ",\"HeapMB\":";
            out += TEString::FromFloat(snap.Counters.ProcessPrivateMB, 2);
            out += "}}";
        }

        // Emit GPU hardware timestamp scopes on dedicated GPU lane
        for (size_t g = 0; g < snap.GpuScopes.Num(); ++g)
        {
            const ProfileGpuScope &gs = snap.GpuScopes[g];
            int64 durUs = TECast<int64>(gs.DurationMs * 1000.0f);
            if (durUs < 0)
                durUs = 0;
            appendComma();
            out += "{\"cat\":\"GPU\",\"dur\":";
            out += TEString::FromInt64(durUs);
            out += ",\"name\":\"";
            out += EscapeJsonString(gs.Name);
            out += "\",\"ph\":\"X\",\"pid\":0,\"tid\":";
            out += TEString::FromUInt64(TECast<uint64>(kGpuPseudoThreadId));
            out += ",\"ts\":";
            out += TEString::FromInt64(snap.FrameStartUs + gs.StartUs);
            out += "}";
        }

        // Emit instant markers
        for (size_t m = 0; m < snap.Markers.Num(); ++m)
        {
            const ProfileMarker &mk = snap.Markers[m];
            appendComma();
            out += "{\"cat\":\"marker\",\"name\":\"";
            out += EscapeJsonString(mk.Label.c_str());
            out += "\",\"ph\":\"i\",\"s\":\"g\",\"pid\":0,\"tid\":";
            out += TEString::FromUInt64(TECast<uint64>(mk.ThreadId));
            out += ",\"ts\":";
            out += TEString::FromInt64(mk.TimestampUs);
            out += "}";
        }

        // Emit complete scope events
        for (size_t e = 0; e < snap.Events.Num(); ++e)
        {
            const ProfileEvent &ev = snap.Events[e];
            appendComma();
            out += "{\"cat\":\"";
            out += EscapeJsonString(ev.Category);
            out += "\",\"dur\":";
            out += TEString::FromInt64(ev.DurationUs);
            out += ",\"name\":\"";
            out += EscapeJsonString(ev.Name);
            out += "\",\"ph\":\"X\",\"pid\":0,\"tid\":";
            out += TEString::FromUInt64(TECast<uint64>(ev.ThreadId));
            out += ",\"ts\":";
            out += TEString::FromInt64(ev.StartUs);
            out += "}";
        }
    }

    out += "],\"networkSummary\":{";
    out += "\"totalBytesSent\":" + TEString::FromUInt64(TECast<uint64>(totalNetBytesSent)) + ",";
    out += "\"totalBytesReceived\":" + TEString::FromUInt64(TECast<uint64>(totalNetBytesReceived)) + ",";
    out += "\"totalRollbacks\":" + TEString::FromUInt64(TECast<uint64>(totalNetRollbacks));
    out += "}}";
    return out;
}

TEString Instrumentor::BuildSummaryText(const TEArray<ProfileFrameSnapshot> &frames, const TEString &title)
{
    TEString out;
    out += "==================================================================\n";
    out += " TimeEngine Profiler Report: " + title + "\n";
    out += "==================================================================\n";
    out += "Frames Captured : " + TEString::FromUInt64(TECast<uint64>(frames.Num())) + "\n";

    if (frames.IsEmpty())
    {
        out += "No frames recorded.\n";
        return out;
    }

    TEArray<float32> frameTimes;
    frameTimes.Reserve(frames.Num());
    TEArray<float32> gpuTimes;
    float64 sumMs = 0.0;
    float64 sumGpuMs = 0.0;
    uint64 totalEvents = 0;
    uint64 sumDrawCalls = 0;
    float32 peakHeapMB = 0.0f;

    struct ScopeAgg
    {
        TEString Name;
        TEString Category;
        int64 TotalUs = 0;
        int64 MaxUs = 0;
        uint64 Calls = 0;
    };
    TEMap<TEString, ScopeAgg> scopeMap;
    TEMap<TEString, ScopeAgg> gpuScopeMap;

    for (size_t i = 0; i < frames.Num(); ++i)
    {
        const ProfileFrameSnapshot &snap = frames[i];
        frameTimes.Add(snap.Counters.FrameTimeMs);
        sumMs += TECast<float64>(snap.Counters.FrameTimeMs);
        if (snap.Counters.GpuTimeMs > 0.0f)
        {
            gpuTimes.Add(snap.Counters.GpuTimeMs);
            sumGpuMs += TECast<float64>(snap.Counters.GpuTimeMs);
        }
        totalEvents += snap.Events.Num();
        sumDrawCalls += snap.Counters.DrawCalls;
        if (snap.Counters.ProcessPrivateMB > peakHeapMB)
            peakHeapMB = snap.Counters.ProcessPrivateMB;

        for (size_t g = 0; g < snap.GpuScopes.Num(); ++g)
        {
            const ProfileGpuScope &gs = snap.GpuScopes[g];
            TEString key = TEString(gs.Name ? gs.Name : "GpuPass");
            ScopeAgg &agg = gpuScopeMap[key];
            if (agg.Name.IsEmpty())
            {
                agg.Name = key;
                agg.Category = "GPU";
            }
            int64 durUs = TECast<int64>(gs.DurationMs * 1000.0f);
            agg.TotalUs += durUs;
            if (durUs > agg.MaxUs)
                agg.MaxUs = durUs;
            agg.Calls++;
        }

        for (size_t e = 0; e < snap.Events.Num(); ++e)
        {
            const ProfileEvent &ev = snap.Events[e];
            TEString key =
                TEString(ev.Category ? ev.Category : "General") + "::" + TEString(ev.Name ? ev.Name : "Unnamed");
            ScopeAgg &agg = scopeMap[key];
            if (agg.Name.IsEmpty())
            {
                agg.Name = ev.Name ? ev.Name : "Unnamed";
                agg.Category = ev.Category ? ev.Category : "General";
            }
            agg.TotalUs += ev.DurationUs;
            if (ev.DurationUs > agg.MaxUs)
                agg.MaxUs = ev.DurationUs;
            agg.Calls++;
        }
    }

    SortFloatsAscending(frameTimes);
    float32 avgMs = TECast<float32>(sumMs / TECast<float64>(frames.Num()));
    float32 minMs = frameTimes[0];
    float32 maxMs = frameTimes[frameTimes.Num() - 1];
    size_t p95Idx = TECast<size_t>((frameTimes.Num() - 1) * 95 / 100);
    size_t p99Idx = TECast<size_t>((frameTimes.Num() - 1) * 99 / 100);
    float32 p95Ms = frameTimes[p95Idx];
    float32 p99Ms = frameTimes[p99Idx];
    float32 avgFps = avgMs > 0.001f ? (1000.0f / avgMs) : 0.0f;
    float32 onePctLowFps = p99Ms > 0.001f ? (1000.0f / p99Ms) : 0.0f;

    out += "Total Events    : " + TEString::FromUInt64(totalEvents) + "\n";
    out += "Frame Time (ms) : Avg=" + TEString::FromFloat(avgMs, 2) + " | Min=" + TEString::FromFloat(minMs, 2) +
           " | Max=" + TEString::FromFloat(maxMs, 2) + " | P95=" + TEString::FromFloat(p95Ms, 2) +
           " | P99=" + TEString::FromFloat(p99Ms, 2) + "\n";
    out += "FPS             : Avg=" + TEString::FromFloat(avgFps, 1) +
           " | 1% Low=" + TEString::FromFloat(onePctLowFps, 1) + "\n";
    if (!gpuTimes.IsEmpty())
    {
        SortFloatsAscending(gpuTimes);
        float32 avgGpu = TECast<float32>(sumGpuMs / TECast<float64>(gpuTimes.Num()));
        float32 maxGpu = gpuTimes[gpuTimes.Num() - 1];
        size_t gpuP99Idx = TECast<size_t>((gpuTimes.Num() - 1) * 99 / 100);
        float32 p99Gpu = gpuTimes[gpuP99Idx];
        out += "GPU Time (ms)   : Avg=" + TEString::FromFloat(avgGpu, 2) + " | Max=" + TEString::FromFloat(maxGpu, 2) +
               " | P99=" + TEString::FromFloat(p99Gpu, 2) + "\n";
    }
    out += "Avg Draw Calls  : " + TEString::FromUInt64(sumDrawCalls / frames.Num()) +
           " | Peak Heap: " + TEString::FromFloat(peakHeapMB, 1) + " MB\n";

    // Sort top scopes by TotalUs descending
    TEArray<ScopeAgg> sortedScopes;
    for (const auto &pair : scopeMap)
        sortedScopes.Add(pair.second);

    for (size_t i = 1; i < sortedScopes.Num(); ++i)
    {
        ScopeAgg key = sortedScopes[i];
        size_t j = i;
        while (j > 0 && sortedScopes[j - 1].TotalUs < key.TotalUs)
        {
            sortedScopes[j] = sortedScopes[j - 1];
            --j;
        }
        sortedScopes[j] = key;
    }

    if (!sortedScopes.IsEmpty())
    {
        out += "\nTop CPU Scopes (by Total Inclusive Time):\n";
        out += "------------------------------------------------------------------\n";
        size_t limit = sortedScopes.Num() < 20 ? sortedScopes.Num() : 20;
        for (size_t i = 0; i < limit; ++i)
        {
            const ScopeAgg &s = sortedScopes[i];
            float32 totalMs = TECast<float32>(s.TotalUs) / 1000.0f;
            float32 avgScopeMs = s.Calls > 0 ? (totalMs / TECast<float32>(s.Calls)) : 0.0f;
            float32 maxScopeMs = TECast<float32>(s.MaxUs) / 1000.0f;
            out += "  " + TEString::FromUInt64(TECast<uint64>(i + 1)) + ". [" + s.Category + "] " + s.Name +
                   " | Total: " + TEString::FromFloat(totalMs, 2) + " ms" +
                   " | Avg: " + TEString::FromFloat(avgScopeMs, 3) + " ms" +
                   " | Max: " + TEString::FromFloat(maxScopeMs, 3) + " ms" +
                   " | Calls: " + TEString::FromUInt64(s.Calls) + "\n";
        }
    }

    if (!gpuScopeMap.IsEmpty())
    {
        TEArray<ScopeAgg> sortedGpu;
        for (const auto &pair : gpuScopeMap)
            sortedGpu.Add(pair.second);
        for (size_t i = 1; i < sortedGpu.Num(); ++i)
        {
            ScopeAgg key = sortedGpu[i];
            size_t j = i;
            while (j > 0 && sortedGpu[j - 1].TotalUs < key.TotalUs)
            {
                sortedGpu[j] = sortedGpu[j - 1];
                --j;
            }
            sortedGpu[j] = key;
        }
        out += "\nTop GPU Passes (Hardware Timestamps):\n";
        out += "------------------------------------------------------------------\n";
        size_t limit = sortedGpu.Num() < 20 ? sortedGpu.Num() : 20;
        for (size_t i = 0; i < limit; ++i)
        {
            const ScopeAgg &s = sortedGpu[i];
            float32 totalMs = TECast<float32>(s.TotalUs) / 1000.0f;
            float32 avgScopeMs = s.Calls > 0 ? (totalMs / TECast<float32>(s.Calls)) : 0.0f;
            float32 maxScopeMs = TECast<float32>(s.MaxUs) / 1000.0f;
            out += "  " + TEString::FromUInt64(TECast<uint64>(i + 1)) + ". [GPU] " + s.Name +
                   " | Total: " + TEString::FromFloat(totalMs, 2) + " ms" +
                   " | Avg: " + TEString::FromFloat(avgScopeMs, 3) + " ms" +
                   " | Max: " + TEString::FromFloat(maxScopeMs, 3) + " ms" +
                   " | Calls: " + TEString::FromUInt64(s.Calls) + "\n";
        }
    }

    out += "==================================================================\n";
    return out;
}

TEString Instrumentor::BuildCsv(const TEArray<ProfileFrameSnapshot> &frames)
{
    TEString out;
    out.Reserve(frames.Num() * 128 + 256);
    out += "FrameIndex,FrameMs,GpuMs,FPS,GameMs,RenderMs,PhysicsMs,UIMs,DrawCalls,Triangles,Vertices,Entities,HeapMB,"
           "Events\n";
    for (size_t i = 0; i < frames.Num(); ++i)
    {
        const ProfileFrameSnapshot &snap = frames[i];
        const ProfileFrameCounters &c = snap.Counters;
        out += TEString::FromUInt64(snap.FrameIndex) + ",";
        out += TEString::FromFloat(c.FrameTimeMs, 3) + ",";
        out += TEString::FromFloat(c.GpuTimeMs, 3) + ",";
        out += TEString::FromFloat(c.Fps, 2) + ",";
        out += TEString::FromFloat(c.GameTimeMs, 3) + ",";
        out += TEString::FromFloat(c.RenderTimeMs, 3) + ",";
        out += TEString::FromFloat(c.PhysicsTimeMs, 3) + ",";
        out += TEString::FromFloat(c.UITimeMs, 3) + ",";
        out += TEString::FromUInt64(TECast<uint64>(c.DrawCalls)) + ",";
        out += TEString::FromUInt64(TECast<uint64>(c.Triangles)) + ",";
        out += TEString::FromUInt64(TECast<uint64>(c.Vertices)) + ",";
        out += TEString::FromUInt64(TECast<uint64>(c.ActiveEntities)) + ",";
        out += TEString::FromFloat(c.ProcessPrivateMB, 2) + ",";
        out += TEString::FromUInt64(TECast<uint64>(snap.Events.Num())) + "\n";
    }
    return out;
}

bool Instrumentor::WriteExportFiles(const TEArray<ProfileFrameSnapshot> &frames,
                                    const TEMap<uint32, TEString> &threadNames, size_t totalNetBytesSent,
                                    size_t totalNetBytesReceived, size_t totalNetRollbacks, const TEString &sessionName,
                                    const TEString &basePath, EProfileDumpFormat format, TEString *outSummary,
                                    TEString *outPrimaryPath)
{
    TEString parentDir = GetParentDirectory(basePath);
    if (!parentDir.IsEmpty() && !TEFileSystem::Exists(parentDir))
        TEFileSystem::CreateDirectories(parentDir);

    TEString summary = BuildSummaryText(frames, sessionName);
    if (outSummary)
        *outSummary = summary;

    TEString stem = StripExtension(basePath);
    bool ok = true;
    TEString primaryWritten;

    if (format == EProfileDumpFormat::ChromeTraceJson || format == EProfileDumpFormat::All)
    {
        TEString jsonPath =
            (format == EProfileDumpFormat::ChromeTraceJson && basePath.EndsWith(".json")) ? basePath : (stem + ".json");
        TEString json =
            BuildChromeTraceJson(frames, threadNames, totalNetBytesSent, totalNetBytesReceived, totalNetRollbacks);
        if (!TEFileSystem::WriteAllText(jsonPath, json))
            ok = false;
        else if (primaryWritten.IsEmpty())
            primaryWritten = jsonPath;
    }

    if (format == EProfileDumpFormat::SummaryText || format == EProfileDumpFormat::All)
    {
        TEString txtPath =
            (format == EProfileDumpFormat::SummaryText && basePath.EndsWith(".txt")) ? basePath : (stem + ".txt");
        if (!TEFileSystem::WriteAllText(txtPath, summary))
            ok = false;
        else if (primaryWritten.IsEmpty())
            primaryWritten = txtPath;
    }

    if (format == EProfileDumpFormat::Csv || format == EProfileDumpFormat::All)
    {
        TEString csvPath =
            (format == EProfileDumpFormat::Csv && basePath.EndsWith(".csv")) ? basePath : (stem + ".csv");
        TEString csv = BuildCsv(frames);
        if (!TEFileSystem::WriteAllText(csvPath, csv))
            ok = false;
        else if (primaryWritten.IsEmpty())
            primaryWritten = csvPath;
    }

    if (outPrimaryPath)
        *outPrimaryPath = primaryWritten;

    return ok;
}

// InstrumentationTimer
InstrumentationTimer::InstrumentationTimer(const char *name, const char *category)
    : m_Name(name), m_Category(category), m_Depth(0), m_Stopped(false)
{
    ThreadLocalProfileBuffer &buf = GetThreadLocalBuffer();
    m_Depth = buf.CurrentDepth++;
    m_StartTimepoint = TETimePoint::Now();
}

InstrumentationTimer::~InstrumentationTimer()
{
    if (!m_Stopped)
        Stop();
}

void InstrumentationTimer::Stop()
{
    TETimePoint endTimepoint = TETimePoint::Now();
    ThreadLocalProfileBuffer &buf = GetThreadLocalBuffer();
    if (buf.CurrentDepth > 0)
        buf.CurrentDepth--;

    int64 startUs = m_StartTimepoint.TicksNanoseconds / 1000;
    int64 endUs = endTimepoint.TicksNanoseconds / 1000;

    if (g_InstrumentorAlive)
        Instrumentor::Get().WriteScopeEvent(m_Name, m_Category, startUs, endUs - startUs, m_Depth);

    m_Stopped = true;
}
