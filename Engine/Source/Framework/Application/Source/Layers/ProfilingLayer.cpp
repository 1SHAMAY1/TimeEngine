#include "PreRequisites.h"
#include "Layers/ProfilingLayer.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "RenderCommand.hpp"
#include "RendererContext.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "Utils/TEFileSystem.hpp"

#ifdef _WIN32
#include <psapi.h>
#include <windows.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <mach/processor_info.h>
#include <mach/vm_map.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <unistd.h>
#elif defined(__linux__)
#include <cstdio>
#include <sys/sysinfo.h>
#include <sys/types.h>
#include <unistd.h>
#endif

ProfilingLayer *ProfilingLayer::s_Instance = nullptr;
static TimeGUISignalID s_ProfilerSignal = 0;

static float32 ClampF(float32 v, float32 lo, float32 hi) { return v < lo ? lo : (v > hi ? hi : v); }

static float32 AverageArray(const TEArray<float> &arr)
{
    if (arr.IsEmpty())
        return 0.0f;
    float64 sum = 0.0;
    for (size_t i = 0; i < arr.Num(); ++i)
        sum += TECast<float64>(arr[i]);
    return TECast<float32>(sum / TECast<float64>(arr.Num()));
}

static void SortFloatsAsc(TEArray<float32> &arr)
{
    for (size_t i = 1; i < arr.Num(); ++i)
    {
        float32 key = arr[i];
        size_t j = i;
        while (j > 0 && arr[j - 1] > key)
        {
            arr[j] = arr[j - 1];
            --j;
        }
        arr[j] = key;
    }
}

void ProfilingLayer::TrackClassAllocation(const TEString &className, size_t sizeBytes, bool isHeap)
{
    auto *inst = GetInstance();
    if (inst)
    {
        auto &alloc = inst->m_ClassAllocations[className];
        alloc.className = className;
        alloc.count++;
        alloc.sizeBytes += sizeBytes;
        alloc.isHeap = isHeap;
    }
}

void ProfilingLayer::TrackClassDeallocation(const TEString &className, size_t sizeBytes, bool isHeap)
{
    (void)isHeap;
    auto *inst = GetInstance();
    if (inst)
    {
        auto it = inst->m_ClassAllocations.find(className);
        if (it != inst->m_ClassAllocations.end())
        {
            if (it->second.count > 0)
                it->second.count--;
            if (it->second.sizeBytes >= sizeBytes)
                it->second.sizeBytes -= sizeBytes;
            else
                it->second.sizeBytes = 0;
        }
    }
}

ProfilingLayer::ProfilingLayer()
{
    s_Instance = this;
    m_Visible = false;
    m_IsVisible = false;
    m_LastFrameTime = TETimePoint::Now();
    m_LastUpdateTime = m_LastFrameTime;
    m_ScopeSearchFilter.Reserve(128);
}

ProfilingLayer::~ProfilingLayer()
{
    if (s_Instance == this)
        s_Instance = nullptr;
}

void ProfilingLayer::OnAttach()
{
    TE_CORE_INFO("ProfilingLayer: OnAttach called.");
    GetSystemInfo();
    m_LastFrameTime = TETimePoint::Now();
    m_LastUpdateTime = m_LastFrameTime;
    m_FrameCount = 0;
    m_AccumulatedTime = 0.0f;
}

void ProfilingLayer::OnDetach() { TE_CORE_INFO("ProfilingLayer: OnDetach called."); }

void ProfilingLayer::OnUpdate(Timestep ts)
{
    (void)ts;
    BeginFrame();
}

void ProfilingLayer::OnTimeGUIRender() { RenderPerformanceWindow(); }

void ProfilingLayer::OnEvent(Event &event) { (void)event; }

void ProfilingLayer::PushHistorySample(TEArray<float> &history, float value)
{
    if (history.Num() >= m_MaxHistorySize && m_MaxHistorySize > 0)
        history.RemoveAt(0);
    history.Add(value);
}

void ProfilingLayer::BeginFrame()
{
    TETimePoint currentTime = TETimePoint::Now();
    float frameSec = (currentTime - m_LastFrameTime).AsSecondsF();
    m_CurrentMetrics.frameTime = frameSec;
    m_LastFrameTime = currentTime;

    if (m_CurrentMetrics.frameTime > 0.0f)
        m_CurrentMetrics.fps = 1.0f / m_CurrentMetrics.frameTime;

    m_AccumulatedTime += m_CurrentMetrics.frameTime;
    m_FrameCount++;

    float updateSec = (currentTime - m_LastUpdateTime).AsSecondsF();
    if (updateSec >= m_UpdateInterval)
    {
        UpdateMetrics();
        m_LastUpdateTime = currentTime;
    }
}

void ProfilingLayer::EndFrame()
{
    m_CurrentMetrics.drawCalls = 0;
    m_CurrentMetrics.triangles = 0;
    m_CurrentMetrics.vertices = 0;
    m_CurrentMetrics.textures = 0;
    m_CurrentMetrics.shaders = 0;
}

void ProfilingLayer::ResetCountersIfNewFrame()
{
    if (m_FrameCount != m_LastResetFrame)
    {
        EndFrame();
        m_LastResetFrame = m_FrameCount;
    }
}

void ProfilingLayer::RecordDrawCall()
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.drawCalls++;
    Instrumentor::Get().RecordRenderStats(1, 0, 0);
}

void ProfilingLayer::RecordTriangle(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.triangles += count;
    Instrumentor::Get().RecordRenderStats(0, count, 0);
}

void ProfilingLayer::RecordVertex(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.vertices += count;
    Instrumentor::Get().RecordRenderStats(0, 0, count);
}

void ProfilingLayer::RecordTexture(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.textures += count;
    Instrumentor::Get().RecordRenderStats(0, 0, 0, count, 0);
}

void ProfilingLayer::RecordShader(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.shaders += count;
    Instrumentor::Get().RecordRenderStats(0, 0, 0, 0, count);
}

void ProfilingLayer::UpdateMetrics()
{
    UpdateSystemMetrics();
    UpdateGPUMetrics();

    // Sync latest frame counters from Instrumentor so Rendering/Overview stay authoritative
    ProfileFrameSnapshot latest;
    if (Instrumentor::Get().GetLatestFrame(latest))
    {
        m_CurrentMetrics.drawCalls = latest.Counters.DrawCalls;
        m_CurrentMetrics.triangles = latest.Counters.Triangles;
        m_CurrentMetrics.vertices = latest.Counters.Vertices;
        m_CurrentMetrics.textures = latest.Counters.Textures;
        m_CurrentMetrics.shaders = latest.Counters.Shaders;
        m_CurrentMetrics.gameTime = latest.Counters.GameTimeMs;
        m_CurrentMetrics.renderTime = latest.Counters.RenderTimeMs;
        m_CurrentMetrics.physicsTime = latest.Counters.PhysicsTimeMs;
        m_CurrentMetrics.uiTime = latest.Counters.UITimeMs;
    }

    PushHistorySample(m_FPSHistory, m_CurrentMetrics.fps);
    PushHistorySample(m_FrameTimeHistory, m_CurrentMetrics.frameTime * 1000.0f);
    PushHistorySample(m_CPUHistory, m_CurrentMetrics.cpuUsage);
    PushHistorySample(m_RAMHistory, m_CurrentMetrics.ramUsage);
    PushHistorySample(m_GPUHistory, m_CurrentMetrics.gpuUsage);
    PushHistorySample(m_GameTimeHistory, m_CurrentMetrics.gameTime);
    PushHistorySample(m_RenderTimeHistory, m_CurrentMetrics.renderTime);
    PushHistorySample(m_PhysicsTimeHistory, m_CurrentMetrics.physicsTime);
    PushHistorySample(m_UITimeHistory, m_CurrentMetrics.uiTime);
    PushHistorySample(m_DrawCallHistory, TECast<float>(m_CurrentMetrics.drawCalls));

    // Real OS Process Memory
    float32 privateMB = 0.0f;
    float32 workingSetMB = 0.0f;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc)))
    {
        privateMB = TECast<float32>(pmc.PrivateUsage) / (1024.0f * 1024.0f);
        workingSetMB = TECast<float32>(pmc.WorkingSetSize) / (1024.0f * 1024.0f);
        m_ClassAllocations["Process Private Heap"] = {"Process Private Heap", 1, pmc.PrivateUsage, true};
        m_ClassAllocations["Working Set (Physical RAM)"] = {"Working Set (Physical RAM)", 1, pmc.WorkingSetSize, true};
    }
#elif defined(__APPLE__)
    mach_task_basic_info_data_t taskInfo;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&taskInfo, &count) == KERN_SUCCESS)
    {
        privateMB = TECast<float32>(taskInfo.resident_size) / (1024.0f * 1024.0f);
        workingSetMB = privateMB;
        m_ClassAllocations["Resident Memory"] = {"Resident Memory", 1, taskInfo.resident_size, true};
    }
#elif defined(__linux__)
    TEString statmContent = TEFileSystem::ReadAllText("/proc/self/statm");
    if (!statmContent.IsEmpty())
    {
        auto parts = statmContent.Split(" ");
        if (parts.Num() > 1)
        {
            long rssPages = parts[1].ToInt();
            long pageSize = sysconf(_SC_PAGESIZE);
            size_t rssBytes = TECast<size_t>(rssPages) * (pageSize > 0 ? TECast<size_t>(pageSize) : 4096u);
            privateMB = TECast<float32>(rssBytes) / (1024.0f * 1024.0f);
            workingSetMB = privateMB;
            m_ClassAllocations["Resident Memory"] = {"Resident Memory", 1, rssBytes, true};
        }
    }
#endif
    Instrumentor::Get().RecordProcessMemoryMB(privateMB, workingSetMB);
    PushHistorySample(m_HeapHistory, privateMB);

    // Update smoothed FPS and latched status with refresh-rate + EVSyncMode-aware hysteresis
    m_SmoothedFPS = m_FPSHistory.IsEmpty() ? m_CurrentMetrics.fps : GetAverageFPS();
    const float32 refreshIntervalMs = Max(2.0f, RenderCommand::GetRefreshIntervalMs());
    const float32 monitorHz = 1000.0f / refreshIntervalMs;
    const EVSyncMode vsyncMode = GeneralEngineSettings::Get().GetVSyncMode();
    float32 targetFps = monitorHz;
    if (vsyncMode == EVSyncMode::Half)
        targetFps = monitorHz * 0.5f;
    const float32 goodThresh = targetFps * 0.94f;
    const float32 noticeThresh = targetFps * 0.50f;
    const float32 critThresh = targetFps * 0.46f;
    switch (m_FPSStatus)
    {
    case EPerformanceStatus::Critical:
        if (m_SmoothedFPS >= goodThresh)
            m_FPSStatus = EPerformanceStatus::Good;
        else if (m_SmoothedFPS >= noticeThresh)
            m_FPSStatus = EPerformanceStatus::Notice;
        break;
    case EPerformanceStatus::Notice:
        if (m_SmoothedFPS < critThresh)
            m_FPSStatus = EPerformanceStatus::Critical;
        else if (m_SmoothedFPS >= goodThresh)
            m_FPSStatus = EPerformanceStatus::Good;
        break;
    case EPerformanceStatus::Good:
    default:
        if (m_SmoothedFPS < critThresh)
            m_FPSStatus = EPerformanceStatus::Critical;
        else if (m_SmoothedFPS < targetFps * 0.90f)
            m_FPSStatus = EPerformanceStatus::Notice;
        break;
    }
    if (s_ProfilerSignal != 0)
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
}

void ProfilingLayer::UpdateSystemMetrics()
{
    m_CurrentMetrics.cpuUsage = GetSystemCPUUsage();
    m_CurrentMetrics.ramUsage = GetSystemRAMUsage();
}

void ProfilingLayer::UpdateGPUMetrics()
{
    m_CurrentMetrics.gpuUsage = GetSystemGPUUsage();
    m_CurrentMetrics.gpuMemory = 0.0f;
    m_CurrentMetrics.vramUsage = 0.0f;
}

float ProfilingLayer::GetAverageFPS() const { return AverageArray(m_FPSHistory); }
float ProfilingLayer::GetAverageFrameTime() const { return AverageArray(m_FrameTimeHistory); }
float ProfilingLayer::GetAverageCPUUsage() const { return AverageArray(m_CPUHistory); }
float ProfilingLayer::GetAverageRAMUsage() const { return AverageArray(m_RAMHistory); }
float ProfilingLayer::GetAverageGPUUsage() const { return AverageArray(m_GPUHistory); }

ProfilingLayer::FrameStatsSummary ProfilingLayer::ComputeFrameStats() const
{
    FrameStatsSummary s;
    if (m_CachedSummaries.IsEmpty())
        return s;

    TEArray<float32> times;
    times.Reserve(m_CachedSummaries.Num());
    float64 sum = 0.0;
    for (size_t i = 0; i < m_CachedSummaries.Num(); ++i)
    {
        float32 ms = m_CachedSummaries[i].Counters.FrameTimeMs;
        times.Add(ms);
        sum += TECast<float64>(ms);
    }

    SortFloatsAsc(times);
    s.AvgMs = TECast<float32>(sum / TECast<float64>(times.Num()));
    s.MinMs = times[0];
    s.MaxMs = times[times.Num() - 1];
    s.P95Ms = times[TECast<size_t>((times.Num() - 1) * 95 / 100)];
    s.P99Ms = times[TECast<size_t>((times.Num() - 1) * 99 / 100)];
    s.AvgFps = s.AvgMs > 0.001f ? (1000.0f / s.AvgMs) : 0.0f;
    s.OnePctLowFps = s.P99Ms > 0.001f ? (1000.0f / s.P99Ms) : 0.0f;
    return s;
}

float ProfilingLayer::GetSystemCPUUsage()
{
#ifdef _WIN32
    static FILETIME prevIdleTime = {};
    static FILETIME prevKernelTime = {};
    static FILETIME prevUserTime = {};

    FILETIME idleTime, kernelTime, userTime;
    if (!GetSystemTimes(&idleTime, &kernelTime, &userTime))
        return 0.0f;

    auto FileTimeToUInt64 = [](const FILETIME &ft) -> uint64_t
    { return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | static_cast<uint64_t>(ft.dwLowDateTime); };

    uint64_t idle = FileTimeToUInt64(idleTime);
    uint64_t kernel = FileTimeToUInt64(kernelTime);
    uint64_t user = FileTimeToUInt64(userTime);
    uint64_t prevIdle = FileTimeToUInt64(prevIdleTime);
    uint64_t prevKernel = FileTimeToUInt64(prevKernelTime);
    uint64_t prevUser = FileTimeToUInt64(prevUserTime);

    prevIdleTime = idleTime;
    prevKernelTime = kernelTime;
    prevUserTime = userTime;

    if (prevKernel == 0 && prevUser == 0)
        return 0.0f;

    uint64_t totalSys = (kernel - prevKernel) + (user - prevUser);
    uint64_t totalIdle = idle - prevIdle;
    if (totalSys == 0)
        return 0.0f;

    return ClampF((1.0f - TECast<float32>(totalIdle) / TECast<float32>(totalSys)) * 100.0f, 0.0f, 100.0f);
#elif defined(__APPLE__)
    static host_cpu_load_info_data_t prevCpuLoad = {};
    static bool hasPrev = false;

    host_cpu_load_info_data_t cpuLoad;
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, (host_info_t)&cpuLoad, &count) != KERN_SUCCESS)
        return 0.0f;

    if (!hasPrev)
    {
        prevCpuLoad = cpuLoad;
        hasPrev = true;
        return 0.0f;
    }

    uint64_t user = cpuLoad.cpu_ticks[CPU_STATE_USER] - prevCpuLoad.cpu_ticks[CPU_STATE_USER];
    uint64_t sys = cpuLoad.cpu_ticks[CPU_STATE_SYSTEM] - prevCpuLoad.cpu_ticks[CPU_STATE_SYSTEM];
    uint64_t nice = cpuLoad.cpu_ticks[CPU_STATE_NICE] - prevCpuLoad.cpu_ticks[CPU_STATE_NICE];
    uint64_t idle = cpuLoad.cpu_ticks[CPU_STATE_IDLE] - prevCpuLoad.cpu_ticks[CPU_STATE_IDLE];
    prevCpuLoad = cpuLoad;

    uint64_t total = user + sys + nice + idle;
    if (total == 0)
        return 0.0f;

    return ClampF(TECast<float32>(user + sys + nice) / TECast<float32>(total) * 100.0f, 0.0f, 100.0f);
#elif defined(__linux__)
    static uint64_t prevUser = 0, prevNice = 0, prevSystem = 0, prevIdle = 0;
    static uint64_t prevIowait = 0, prevIrq = 0, prevSoftirq = 0, prevSteal = 0;
    static bool hasPrev = false;

    TEString statContent = TEFileSystem::ReadAllText("/proc/stat");
    if (statContent.IsEmpty())
        return 0.0f;

    uint64_t user = 0, nice = 0, system = 0, idle = 0;
    uint64_t iowait = 0, irq = 0, softirq = 0, steal = 0;
    auto statLines = statContent.Split("\n");
    if (statLines.Num() > 0)
    {
        auto tokens = statLines[0].Split(" ");
        TEArray<TEString> parts;
        for (size_t i = 0; i < tokens.Num(); ++i)
        {
            if (!tokens[i].IsEmpty())
                parts.Add(tokens[i]);
        }
        if (parts.Num() >= 5 && parts[0] == "cpu")
        {
            user = parts[1].ToUInt64();
            nice = parts[2].ToUInt64();
            system = parts[3].ToUInt64();
            idle = parts[4].ToUInt64();
            if (parts.Num() > 5)
                iowait = parts[5].ToUInt64();
            if (parts.Num() > 6)
                irq = parts[6].ToUInt64();
            if (parts.Num() > 7)
                softirq = parts[7].ToUInt64();
            if (parts.Num() > 8)
                steal = parts[8].ToUInt64();
        }
    }

    if (!hasPrev)
    {
        prevUser = user;
        prevNice = nice;
        prevSystem = system;
        prevIdle = idle;
        prevIowait = iowait;
        prevIrq = irq;
        prevSoftirq = softirq;
        prevSteal = steal;
        hasPrev = true;
        return 0.0f;
    }

    uint64_t prevTotalIdle = prevIdle + prevIowait;
    uint64_t totalIdle = idle + iowait;
    uint64_t prevNonIdle = prevUser + prevNice + prevSystem + prevIrq + prevSoftirq + prevSteal;
    uint64_t nonIdle = user + nice + system + irq + softirq + steal;
    uint64_t totalDelta = (totalIdle + nonIdle) - (prevTotalIdle + prevNonIdle);
    uint64_t idleDelta = totalIdle - prevTotalIdle;

    prevUser = user;
    prevNice = nice;
    prevSystem = system;
    prevIdle = idle;
    prevIowait = iowait;
    prevIrq = irq;
    prevSoftirq = softirq;
    prevSteal = steal;

    if (totalDelta == 0)
        return 0.0f;
    return ClampF(TECast<float32>(totalDelta - idleDelta) / TECast<float32>(totalDelta) * 100.0f, 0.0f, 100.0f);
#else
    return 0.0f;
#endif
}

float ProfilingLayer::GetSystemRAMUsage()
{
#ifdef _WIN32
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    return TECast<float>(100.0 - memInfo.ullAvailPhys * 100.0 / memInfo.ullTotalPhys);
#elif defined(__APPLE__)
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_statistics64_data_t vmStat;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vmStat, &count) == KERN_SUCCESS)
    {
        int64_t totalPages = vmStat.active_count + vmStat.inactive_count + vmStat.wire_count + vmStat.free_count;
        int64_t usedPages = vmStat.active_count + vmStat.inactive_count + vmStat.wire_count;
        if (totalPages > 0)
            return TECast<float>(usedPages) / TECast<float>(totalPages) * 100.0f;
    }
    return 0.0f;
#elif defined(__linux__)
    struct sysinfo info;
    if (sysinfo(&info) == 0 && info.totalram > 0)
        return TECast<float>(info.totalram - info.freeram) / TECast<float>(info.totalram) * 100.0f;
    return 0.0f;
#else
    return 0.0f;
#endif
}

float ProfilingLayer::GetSystemGPUUsage() { return 0.0f; }

void ProfilingLayer::GetSystemInfo()
{
#ifdef _WIN32
    TEString cpuName;
    cpuName.Reserve(256);
    DWORD size = 256;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString",
                     RRF_RT_ANY, NULL, cpuName.Data(), &size) == ERROR_SUCCESS)
    {
        m_CPUName = cpuName.c_str();
    }
    else
    {
        m_CPUName = "Unknown CPU";
    }

    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    m_RAMTotal = TECast<uint32_t>(memInfo.ullTotalPhys / (1024 * 1024));

    SYSTEM_INFO sysInfo;
    ::GetSystemInfo(&sysInfo);
    m_CPUCores = sysInfo.dwNumberOfProcessors;

    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
    m_VRAMTotal = 0;
#elif defined(__APPLE__)
    TEString cpuModel;
    cpuModel.Reserve(256);
    size_t len = 256;
    if (sysctlbyname("machdep.cpu.brand_string", cpuModel.Data(), &len, NULL, 0) == 0)
        m_CPUName = cpuModel.c_str();
    else
        m_CPUName = "Apple Silicon / Intel Mac";

    int ncpu = 1;
    len = sizeof(ncpu);
    m_CPUCores = (sysctlbyname("hw.ncpu", &ncpu, &len, NULL, 0) == 0) ? TECast<uint32_t>(ncpu) : 1;

    int64_t memSize = 0;
    len = sizeof(memSize);
    m_RAMTotal = (sysctlbyname("hw.memsize", &memSize, &len, NULL, 0) == 0) ? TECast<uint32_t>(memSize / (1024 * 1024))
                                                                            : 0;
    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
#elif defined(__linux__)
    TEFileSystem::ForEachLine("/proc/cpuinfo",
                              [this](const TEString &line)
                              {
                                  if (line.StartsWith("model name"))
                                  {
                                      auto parts = line.Split(":");
                                      if (parts.Num() > 1)
                                      {
                                          m_CPUName = parts[1].Trim();
                                          return false;
                                      }
                                  }
                                  return true;
                              });
    if (m_CPUName.IsEmpty())
        m_CPUName = "Linux Processor";

    long nprocs = sysconf(_SC_NPROCESSORS_ONLN);
    m_CPUCores = (nprocs > 0) ? TECast<uint32_t>(nprocs) : 1;

    struct sysinfo info;
    m_RAMTotal = (sysinfo(&info) == 0) ? TECast<uint32_t>((info.totalram * info.mem_unit) / (1024 * 1024)) : 0;
    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
#else
    m_CPUName = "Unknown CPU";
    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
    m_CPUCores = 1;
#endif
}

static TEColor Vec4ToColor(const TEVector4 &v, float alphaOverride = -1.0f)
{
    return TEColor(v.x, v.y, v.z, alphaOverride >= 0.0f ? alphaOverride : v.w);
}

static TEVector4 GetCategoryColorVec4(const char *category);

static TEColor GetCategoryTEColor(const char *category, float alpha = 1.0f)
{
    TEVector4 c = GetCategoryColorVec4(category);
    return TEColor(c.x, c.y, c.z, alpha);
}

static bool AsciiEqualsIgnoreCase(const char *a, const char *b)
{
    if (!a || !b)
        return false;
    while (*a && *b)
    {
        char ca = (*a >= 'A' && *a <= 'Z') ? static_cast<char>(*a + ('a' - 'A')) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? static_cast<char>(*b + ('a' - 'A')) : *b;
        if (ca != cb)
            return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static TEVector4 GetCategoryColorVec4(const char *category)
{
    if (!category || category[0] == '\0')
        return TEVector4(0.42f, 0.52f, 0.64f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "game"))
        return TEVector4(0.24f, 0.78f, 0.36f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "render") || AsciiEqualsIgnoreCase(category, "renderer"))
        return TEVector4(0.20f, 0.56f, 0.96f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "physics"))
        return TEVector4(0.95f, 0.48f, 0.22f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "ui"))
        return TEVector4(0.96f, 0.78f, 0.18f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "ecs"))
        return TEVector4(0.62f, 0.42f, 0.94f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "script"))
        return TEVector4(0.88f, 0.34f, 0.68f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "audio"))
        return TEVector4(0.18f, 0.80f, 0.78f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "asset"))
        return TEVector4(0.92f, 0.58f, 0.82f, 1.0f);
    if (AsciiEqualsIgnoreCase(category, "core"))
        return TEVector4(0.55f, 0.64f, 0.76f, 1.0f);
    return TEVector4(0.42f, 0.52f, 0.64f, 1.0f);
}

void ProfilingLayer::RenderPerformanceWindow()
{
    if (!m_Visible && !m_IsVisible)
        return;

    if (m_CPUName.IsEmpty() || m_CPUName == "Unknown CPU")
        GetSystemInfo();

    // Pull lightweight POD frame summaries + ONLY the single selected frame snapshot at ~30 Hz (or on click/selection)
    if (s_ProfilerSignal == 0)
        s_ProfilerSignal = TimeGUI::RegisterSignal("ProfilerTabBody");

    Instrumentor &inst = Instrumentor::Get();
    const TETimePoint nowPull = TETimePoint::Now();
    const bool selectionChanged = (m_SelectedFrameIndex != m_LastPulledSelectedIndex);
    const bool liveCadenceDue =
        !m_HasSelectedFrameSnap || m_CachedSummaries.IsEmpty() ||
        (nowPull - m_LastSnapshotPullTime).AsMillisecondsF() >= 50.0f;
    if (selectionChanged || liveCadenceDue)
    {
        inst.GetFrameSummariesCopy(m_CachedSummaries);
        inst.GetThreadNamesCopy(m_CachedThreadNames);

        if (m_SelectedFrameIndex >= TECast<int32>(m_CachedSummaries.Num()))
            m_SelectedFrameIndex = m_CachedSummaries.IsEmpty() ? -1 : TECast<int32>(m_CachedSummaries.Num() - 1);

        if (!m_CachedSummaries.IsEmpty())
        {
            const size_t targetIdx = (m_SelectedFrameIndex >= 0 &&
                                      m_SelectedFrameIndex < TECast<int32>(m_CachedSummaries.Num()))
                                         ? TECast<size_t>(m_SelectedFrameIndex)
                                         : (m_CachedSummaries.Num() - 1);
            m_HasSelectedFrameSnap = inst.GetFrameSnapshotAt(targetIdx, m_SelectedFrameSnap);
        }
        else
        {
            m_HasSelectedFrameSnap = false;
        }
        m_CachedStats = ComputeFrameStats();
        const float32 liveRefreshMs = Max(2.0f, RenderCommand::GetRefreshIntervalMs());
        const EVSyncMode liveVsync = GeneralEngineSettings::Get().GetVSyncMode();
        const float32 goodBudgetMs =
            (liveVsync == EVSyncMode::Half ? liveRefreshMs * 2.0f : liveRefreshMs) * 1.06f;
        const float32 critBudgetMs = goodBudgetMs * 1.5f;
        m_CachedToolbarFpsColor = Vec4ToColor(GetColorForValue(m_CachedStats.AvgMs, goodBudgetMs, critBudgetMs));
        m_CachedToolbarFpsText = TEString::FromFloat(m_CachedStats.AvgFps, 1) + " FPS (" +
                                 TEString::FromFloat(m_CachedStats.AvgMs, 2) + " ms)";
        if (inst.IsGpuProfilingAvailable() && !m_CachedSummaries.IsEmpty())
        {
            const float32 latestGpu = m_CachedSummaries[m_CachedSummaries.Num() - 1].Counters.GpuTimeMs;
            m_CachedToolbarMetaText = "| GPU: " + TEString::FromFloat(latestGpu, 2) + " ms | 1% Low: " +
                                      TEString::FromFloat(m_CachedStats.OnePctLowFps, 1) + " FPS | P99: " +
                                      TEString::FromFloat(m_CachedStats.P99Ms, 2) + " ms";
        }
        else
        {
            m_CachedToolbarMetaText = "| 1% Low: " + TEString::FromFloat(m_CachedStats.OnePctLowFps, 1) +
                                      " FPS | P99: " + TEString::FromFloat(m_CachedStats.P99Ms, 2) + " ms";
        }
        m_LastPulledSelectedIndex = m_SelectedFrameIndex;
        m_LastSnapshotPullTime = nowPull;
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
    }

    const ProfileFrameSnapshot *selectedFrame = m_HasSelectedFrameSnap ? &m_SelectedFrameSnap : nullptr;
    const FrameStatsSummary &stats = m_CachedStats;

    bool windowOpen = true;
    if (TimeGUI::BeginWindow(GetTitle(), &windowOpen, false, m_WindowPos, m_WindowSize))
    {
        RenderToolbar(stats);
        TimeGUI::Separator();
        if (TimeGUI::BeginRetainedPanel("##ProfilerScrubber", TimeGUIDimension::Grow(), TimeGUIDimension::Px(76.0f),
                                        &s_ProfilerSignal, 1))
        {
            RenderFrameScrubber();
            TimeGUI::EndRetainedPanel();
        }
        TimeGUI::Separator();

        if (TimeGUI::BeginRetainedPanel("ProfilerTabBody", TimeGUIDimension::Grow(), TimeGUIDimension::Grow(),
                                        &s_ProfilerSignal, 1))
        {
            if (TimeGUI::BeginTabBar("PerformanceTabs"))
            {
                if (TimeGUI::BeginTabItem("CPU Profiler"))
                {
                    RenderCpuProfilerTab(selectedFrame);
                    TimeGUI::EndTabItem();
                }
                if (TimeGUI::BeginTabItem("Overview"))
                {
                    RenderSystemInfo(stats, selectedFrame);
                    TimeGUI::EndTabItem();
                }
                if (TimeGUI::BeginTabItem("Rendering"))
                {
                    RenderRenderingInfo(selectedFrame);
                    TimeGUI::EndTabItem();
                }
                if (TimeGUI::BeginTabItem("Memory"))
                {
                    RenderMemoryInfo();
                    TimeGUI::EndTabItem();
                }
                if (TimeGUI::BeginTabItem("Subsystems"))
                {
                    RenderSubsystemsTab(selectedFrame);
                    TimeGUI::EndTabItem();
                }
                if (TimeGUI::BeginTabItem("Graphs"))
                {
                    RenderPerformanceGraphs();
                    TimeGUI::EndTabItem();
                }
                TimeGUI::EndTabBar();
            }
            TimeGUI::EndRetainedPanel();
        }
    }
    TimeGUI::EndWindow();

    if (!windowOpen)
        SetVisible(false);
}

void ProfilingLayer::RenderToolbar(const FrameStatsSummary &stats)
{
    Instrumentor &inst = Instrumentor::Get();
    ProfileSessionStatus st = inst.GetSessionStatus();

    TimeGUI::BeginRow(6.0f);

    // Record / Stop Session
    if (st.IsRecording)
    {
        TEString recLabel = "Stop Rec (" + TEString::FromFloat(st.ElapsedSeconds, 1) + "s)###StopRecBtn";
        if (TimeGUI::Button(recLabel))
        {
            TEString writtenPath;
            if (inst.EndSession(nullptr, &writtenPath))
                m_LastActionMessage = "Saved session: " + writtenPath;
            else
                m_LastActionMessage = "Failed to save session.";
            TimeGUI::MarkSignalDirty(s_ProfilerSignal);
        }
    }
    else
    {
        if (TimeGUI::Button("Record"))
        {
            inst.BeginSession("EditorCapture", "", EProfileDumpFormat::All);
            m_LastActionMessage = "Recording started...";
            TimeGUI::MarkSignalDirty(s_ProfilerSignal);
        }
    }

    if (TimeGUI::Button("Dump 120f"))
    {
        TEString writtenPath;
        if (inst.DumpLastFrames(120, "", EProfileDumpFormat::All, nullptr, &writtenPath))
            m_LastActionMessage = "Dumped: " + writtenPath;
        else
            m_LastActionMessage = "No buffered frames to dump.";
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
    }

    bool paused = st.IsPaused;
    if (paused)
    {
        if (TimeGUI::Button("Resume"))
        {
            inst.SetPaused(false);
            m_SelectedFrameIndex = -1;
            TimeGUI::MarkSignalDirty(s_ProfilerSignal);
        }
    }
    else
    {
        if (TimeGUI::Button("Pause"))
        {
            inst.SetPaused(true);
            if (!m_CachedSummaries.IsEmpty())
                m_SelectedFrameIndex = TECast<int32>(m_CachedSummaries.Num() - 1);
            TimeGUI::MarkSignalDirty(s_ProfilerSignal);
        }
    }

    if (TimeGUI::Button("Jump to Spike") && !m_CachedSummaries.IsEmpty())
    {
        size_t worstIdx = 0;
        float32 worstMs = -1.0f;
        for (size_t i = 0; i < m_CachedSummaries.Num(); ++i)
        {
            if (m_CachedSummaries[i].Counters.FrameTimeMs > worstMs)
            {
                worstMs = m_CachedSummaries[i].Counters.FrameTimeMs;
                worstIdx = i;
            }
        }
        inst.SetPaused(true);
        m_SelectedFrameIndex = TECast<int32>(worstIdx);
        m_LastActionMessage = "Selected spike frame #" + TEString::FromUInt64(m_CachedSummaries[worstIdx].FrameIndex) +
                              " (" + TEString::FromFloat(worstMs, 2) + " ms)";
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
    }

    if (TimeGUI::Button("<") && !m_CachedSummaries.IsEmpty())
    {
        inst.SetPaused(true);
        if (m_SelectedFrameIndex < 0)
            m_SelectedFrameIndex = TECast<int32>(m_CachedSummaries.Num() - 1);
        else if (m_SelectedFrameIndex > 0)
            m_SelectedFrameIndex--;
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
    }

    if (TimeGUI::Button(">") && !m_CachedSummaries.IsEmpty())
    {
        inst.SetPaused(true);
        if (m_SelectedFrameIndex < 0)
            m_SelectedFrameIndex = TECast<int32>(m_CachedSummaries.Num() - 1);
        else if (m_SelectedFrameIndex + 1 < TECast<int32>(m_CachedSummaries.Num()))
            m_SelectedFrameIndex++;
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
    }

    if (TimeGUI::Button("Clear"))
    {
        inst.ClearHistory();
        m_CachedSummaries.Clear();
        m_HasSelectedFrameSnap = false;
        m_SelectedFrameIndex = -1;
        m_LastPulledSelectedIndex = -2;
        m_LastActionMessage = "Cleared history.";
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
    }

    TimeGUI::EndRow();

    TimeGUI::BeginRow(8.0f);
    TimeGUI::TextColored(m_CachedToolbarFpsColor, m_CachedToolbarFpsText);
    TimeGUI::TextMuted(m_CachedToolbarMetaText);
    TimeGUI::EndRow();

    if (!m_LastActionMessage.IsEmpty())
    {
        TimeGUI::TextMuted(m_LastActionMessage);
    }
}

void ProfilingLayer::RenderFrameScrubber()
{
    if (m_CachedSummaries.IsEmpty())
    {
        TimeGUI::TextMuted("Waiting for profiled frames... (TE_PROFILE_FRAME_BEGIN/END)");
        return;
    }

    float32 availW = TimeGUI::GetAvailableRegion().x;
    if (availW < 60.0f)
        availW = 60.0f;
    const float32 height = 74.0f;

    TimeGUI::InvisibleButton("##FrameScrubberCanvas", TEVector2(availW, height));
    TEVector4 rect = TimeGUI::GetItemRect();
    TEVector2 pos(rect.x, rect.y);
    bool hovered = TimeGUI::IsItemHovered();
    TEVector2 mouse = TimeGUI::GetMousePos();

    TimeGUIDrawList drawList = TimeGUI::GetDrawList();
    drawList.AddRectFilled(pos, TEVector2(pos.x + availW, pos.y + height), TEColor(0.06f, 0.07f, 0.09f, 1.0f), 4.0f);

    // Determine Y scale (at least 33.3ms, auto-expand if spikes exist)
    float32 maxMs = 33.33f;
    for (size_t i = 0; i < m_CachedSummaries.Num(); ++i)
    {
        if (m_CachedSummaries[i].Counters.FrameTimeMs > maxMs)
            maxMs = m_CachedSummaries[i].Counters.FrameTimeMs;
    }
    if (maxMs > 100.0f)
        maxMs = 100.0f;

    const size_t count = m_CachedSummaries.Num();
    const float32 barW = availW / TECast<float32>(count > 0 ? count : 1);
    const int32 activeIdx =
        (m_SelectedFrameIndex >= 0 && m_SelectedFrameIndex < TECast<int32>(count))
            ? m_SelectedFrameIndex
            : TECast<int32>(count - 1);

    int32 hoveredIdx = -1;
    if (hovered)
    {
        float32 relX = mouse.x - pos.x;
        int32 idx = TECast<int32>(relX / barW);
        if (idx >= 0 && idx < TECast<int32>(count))
            hoveredIdx = idx;
    }

    // Pass 1: All filled rectangles (background, stacked frame bars, legend pill) — single batched shape command
    static TEArray<float32> s_MarkerXsScratch;
    s_MarkerXsScratch.Clear();
    for (size_t i = 0; i < count; ++i)
    {
        const ProfileFrameSummary &f = m_CachedSummaries[i];
        float32 x0 = pos.x + TECast<float32>(i) * barW;
        float32 x1 = x0 + (barW > 1.5f ? (barW - 1.0f) : barW);
        float32 totalMs = ClampF(f.Counters.FrameTimeMs, 0.0f, maxMs);
        float32 totalH = (totalMs / maxMs) * (height - 4.0f);

        float32 yCursor = pos.y + height - 2.0f;
        auto drawSlice = [&](float32 sliceMs, const TEColor &col)
        {
            if (sliceMs <= 0.0f)
                return;
            float32 h = (ClampF(sliceMs, 0.0f, maxMs) / maxMs) * (height - 4.0f);
            float32 yTop = yCursor - h;
            if (yTop < pos.y + 2.0f)
                yTop = pos.y + 2.0f;
            drawList.AddRectFilled(TEVector2(x0, yTop), TEVector2(x1, yCursor), col);
            yCursor = yTop;
        };

        float32 accounted =
            f.Counters.GameTimeMs + f.Counters.RenderTimeMs + f.Counters.PhysicsTimeMs + f.Counters.UITimeMs;
        if (accounted > 0.01f)
        {
            drawSlice(f.Counters.GameTimeMs, TEColor(0.24f, 0.76f, 0.36f, 0.86f));
            drawSlice(f.Counters.PhysicsTimeMs, TEColor(0.94f, 0.47f, 0.22f, 0.86f));
            drawSlice(f.Counters.RenderTimeMs, TEColor(0.20f, 0.56f, 0.96f, 0.86f));
            drawSlice(f.Counters.UITimeMs, TEColor(0.96f, 0.78f, 0.19f, 0.86f));
            if (totalMs > accounted)
                drawSlice(totalMs - accounted, TEColor(0.39f, 0.45f, 0.54f, 0.71f));
        }
        else
        {
            TEColor barCol =
                (totalMs > 16.67f) ? TEColor(0.92f, 0.33f, 0.25f, 0.86f) : TEColor(0.29f, 0.69f, 0.43f, 0.86f);
            drawList.AddRectFilled(TEVector2(x0, pos.y + height - 2.0f - totalH), TEVector2(x1, pos.y + height - 2.0f),
                                   barCol);
        }

        if (f.MarkerCount > 0u)
            s_MarkerXsScratch.Add((x0 + x1) * 0.5f);
    }

    const float32 pillW = 166.0f;
    const float32 pillH = 16.0f;
    const TEVector2 pMin(pos.x + availW - pillW - 6.0f, pos.y + 4.0f);
    const TEVector2 pMax(pMin.x + pillW, pMin.y + pillH);
    drawList.AddRectFilled(pMin, pMax, TEColor(0.05f, 0.06f, 0.08f, 0.86f), 3.0f);

    // Selection highlight & outer border (batched with shape commands)
    if (activeIdx >= 0 && activeIdx < TECast<int32>(count))
    {
        const float32 x0 = pos.x + TECast<float32>(activeIdx) * barW;
        const float32 x1 = x0 + (barW > 1.5f ? (barW - 1.0f) : barW);
        drawList.AddRect(TEVector2(x0, pos.y + 1.0f), TEVector2(x1 + 1.0f, pos.y + height - 1.0f),
                         TEColor(1.0f, 1.0f, 1.0f, 0.94f));
    }
    drawList.AddRect(pos, TEVector2(pos.x + availW, pos.y + height), TEColor(0.24f, 0.27f, 0.32f, 0.86f), 4.0f);

    // Pass 2: All lines (markers + 60/120 FPS budget lines)
    for (size_t m = 0; m < s_MarkerXsScratch.Num(); ++m)
    {
        const float32 mx = s_MarkerXsScratch[m];
        drawList.AddLine(TEVector2(mx, pos.y + 2.0f), TEVector2(mx, pos.y + 12.0f), TEColor(0.24f, 0.92f, 1.0f, 1.0f),
                         2.0f);
    }
    auto drawBudgetLine = [&](float32 targetMs, const TEColor &col)
    {
        if (targetMs > maxMs)
            return;
        float32 y = pos.y + height - 2.0f - (targetMs / maxMs) * (height - 4.0f);
        drawList.AddLine(TEVector2(pos.x, y), TEVector2(pos.x + availW, y), col, 1.0f);
    };
    const TEColor col60(1.0f, 0.43f, 0.35f, 0.78f);
    const TEColor col120(0.39f, 0.88f, 0.55f, 0.78f);
    drawBudgetLine(16.67f, col60);
    drawBudgetLine(8.33f, col120);

    // Pass 3: All text labels
    drawList.AddText(TEVector2(pMin.x + 6.0f, pMin.y + 1.0f), "16.6ms (60)", col60);
    drawList.AddText(TEVector2(pMin.x + 88.0f, pMin.y + 1.0f), "8.3ms (120)", col120);

    if (hoveredIdx >= 0)
    {
        const ProfileFrameSummary &hf = m_CachedSummaries[TECast<size_t>(hoveredIdx)];
        TEString tip = "Frame #" + TEString::FromUInt64(hf.FrameIndex) + " | " +
                       TEString::FromFloat(hf.Counters.FrameTimeMs, 2) + " ms (" +
                       TEString::FromFloat(hf.Counters.Fps, 1) + " FPS)\n" +
                       "Game: " + TEString::FromFloat(hf.Counters.GameTimeMs, 2) + " ms | " +
                       "Render: " + TEString::FromFloat(hf.Counters.RenderTimeMs, 2) + " ms | " +
                       "Physics: " + TEString::FromFloat(hf.Counters.PhysicsTimeMs, 2) + " ms | " +
                       "UI: " + TEString::FromFloat(hf.Counters.UITimeMs, 2) + " ms\n" +
                       "Events: " + TEString::FromUInt64(TECast<uint64>(hf.EventCount)) +
                       " | Click to inspect frame";
        if (hf.MarkerCount > 0u && !hf.FirstMarkerLabel.IsEmpty())
            tip += "\nMarker: " + hf.FirstMarkerLabel;
        TimeGUI::SetTooltip(tip);

        if (TimeGUI::IsCurrentWindowInputAllowed() && TimeGUI::IsMouseClicked(0))
        {
            Instrumentor::Get().SetPaused(true);
            m_SelectedFrameIndex = hoveredIdx;
            TimeGUI::MarkSignalDirty(s_ProfilerSignal);
        }
    }
}

void ProfilingLayer::RenderCpuProfilerTab(const ProfileFrameSnapshot *selectedFrame)
{
    if (!selectedFrame)
    {
        TimeGUI::TextMuted("No frame selected.");
        return;
    }

    // View mode switcher + filter controls
    TimeGUI::BeginRow(6.0f);
    auto modeBtn = [&](const char *label, ECpuViewMode mode)
    {
        bool active = (m_CpuViewMode == mode);
        TEString btnText = active ? (TEString("[") + label + "]") : TEString(label);
        if (TimeGUI::Button(btnText))
        {
            m_CpuViewMode = mode;
            TimeGUI::MarkSignalDirty(s_ProfilerSignal);
        }
    };

    modeBtn("Split", ECpuViewMode::Split);
    modeBtn("Flame Graph", ECpuViewMode::FlameGraph);
    modeBtn("Call Tree", ECpuViewMode::CallTree);
    modeBtn("Hotspots", ECpuViewMode::Hotspots);
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::InputText("##ScopeSearch", m_ScopeSearchFilter, "Filter scopes..."))
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);

    if (TimeGUI::SliderFloat("Zoom", &m_FlameZoom, 1.0f, 10.0f))
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);

    TimeGUI::TextMuted("Frame #" + TEString::FromUInt64(selectedFrame->FrameIndex) + " (" +
                       TEString::FromUInt64(TECast<uint64>(selectedFrame->Events.Num())) + " events)");
    TimeGUI::EndRow();

    TimeGUI::Separator();

    if (m_CpuViewMode == ECpuViewMode::Split)
    {
        RenderFlameGraph(*selectedFrame, 210.0f);
        TimeGUI::Separator();
        RenderHotspotsTable(*selectedFrame);
    }
    else if (m_CpuViewMode == ECpuViewMode::FlameGraph)
    {
        RenderFlameGraph(*selectedFrame, 360.0f);
    }
    else if (m_CpuViewMode == ECpuViewMode::CallTree)
    {
        RenderCallTreeTable(*selectedFrame);
    }
    else
    {
        RenderHotspotsTable(*selectedFrame);
    }
}

void ProfilingLayer::RenderFlameGraph(const ProfileFrameSnapshot &frame, float32 height)
{
    if (frame.Events.IsEmpty() && frame.GpuScopes.IsEmpty())
    {
        TimeGUI::TextMuted("No CPU/GPU scope events recorded in Frame #" + TEString::FromUInt64(frame.FrameIndex) +
                           ". Use TE_PROFILE_SCOPE / TE_GPU_PROFILE_SCOPE.");
        return;
    }

    // Rebuild per-thread flame lanes only when the selected frame snapshot changes (20 Hz live pull)
    if (m_CachedFlameFrameIdx != frame.FrameIndex)
    {
        m_CachedFlameFrameIdx = frame.FrameIndex;
        m_CachedFlameLanes.Clear();

        int64 minTs = frame.FrameStartUs;
        int64 maxTs = frame.FrameEndUs;
        if ((minTs == 0 || maxTs <= minTs) && !frame.Events.IsEmpty())
        {
            minTs = frame.Events[0].StartUs;
            maxTs = frame.Events[0].StartUs + frame.Events[0].DurationUs;
        }

        for (size_t i = 0; i < frame.Events.Num(); ++i)
        {
            const ProfileEvent &ev = frame.Events[i];
            if (ev.StartUs < minTs)
                minTs = ev.StartUs;
            if (ev.StartUs + ev.DurationUs > maxTs)
                maxTs = ev.StartUs + ev.DurationUs;

            FlameThreadLane *lane = nullptr;
            for (size_t t = 0; t < m_CachedFlameLanes.Num(); ++t)
            {
                if (m_CachedFlameLanes[t].ThreadId == ev.ThreadId)
                {
                    lane = &m_CachedFlameLanes[t];
                    break;
                }
            }
            if (!lane)
            {
                FlameThreadLane newLane;
                newLane.ThreadId = ev.ThreadId;
                const TEString *foundName = m_CachedThreadNames.Find(ev.ThreadId);
                newLane.Label = (foundName && !foundName->IsEmpty())
                                    ? *foundName
                                    : ("Thread " + TEString::FromUInt64(TECast<uint64>(ev.ThreadId)));
                m_CachedFlameLanes.Add(TEMove(newLane));
                lane = &m_CachedFlameLanes[m_CachedFlameLanes.Num() - 1];
            }
            if (ev.Depth > lane->MaxDepth)
                lane->MaxDepth = ev.Depth;
            lane->EventIndices.Add(i);
        }

        m_CachedFlameMinTs = minTs;
        m_CachedFlameSpanUs = (maxTs > minTs) ? (maxTs - minTs) : 1;

        m_CachedFlameGpuMaxDepth = 0;
        m_CachedFlameGpuSpanUs = TECast<int64>(frame.Counters.GpuTimeMs * 1000.0f);
        if (!frame.GpuScopes.IsEmpty())
        {
            for (size_t g = 0; g < frame.GpuScopes.Num(); ++g)
            {
                if (frame.GpuScopes[g].Depth > m_CachedFlameGpuMaxDepth)
                    m_CachedFlameGpuMaxDepth = frame.GpuScopes[g].Depth;
                int64 endUs = frame.GpuScopes[g].StartUs + TECast<int64>(frame.GpuScopes[g].DurationMs * 1000.0f);
                if (endUs > m_CachedFlameGpuSpanUs)
                    m_CachedFlameGpuSpanUs = endUs;
            }
            if (m_CachedFlameGpuSpanUs <= 0)
                m_CachedFlameGpuSpanUs = m_CachedFlameSpanUs;
            m_CachedFlameGpuHeader =
                "GPU Hardware Timestamps (" + TEString::FromFloat(frame.Counters.GpuTimeMs, 2) + " ms)";
        }
        else
        {
            m_CachedFlameGpuHeader.Clear();
        }
    }

    const int64 minTs = m_CachedFlameMinTs;
    const int64 spanUs = m_CachedFlameSpanUs;

    TimeGUI::BeginPanel("##FlameGraphScroll", TEVector2(0.0f, height), true);

    float32 baseW = TimeGUI::GetAvailableRegion().x;
    if (baseW < 200.0f)
        baseW = 200.0f;
    float32 canvasW = baseW * m_FlameZoom;
    const float32 rowH = 19.0f;
    const float32 laneHeaderH = 20.0f;
    const float32 lanePad = 6.0f;

    const bool hasGpuLane = !frame.GpuScopes.IsEmpty();
    const uint16 gpuMaxDepth = m_CachedFlameGpuMaxDepth;
    const int64 gpuSpanUs = m_CachedFlameGpuSpanUs;

    // Compute total required canvas height from pre-cached lane depths
    float32 totalH = 8.0f;
    if (hasGpuLane)
        totalH += laneHeaderH + TECast<float32>(gpuMaxDepth + 1) * (rowH + 2.0f) + lanePad;

    for (size_t t = 0; t < m_CachedFlameLanes.Num(); ++t)
    {
        totalH += laneHeaderH + TECast<float32>(m_CachedFlameLanes[t].MaxDepth + 1) * (rowH + 2.0f) + lanePad;
    }

    TimeGUI::InvisibleButton("##FlameCanvas", TEVector2(canvasW, totalH));
    TEVector4 canvasRect = TimeGUI::GetItemRect();
    TEVector2 origin(canvasRect.x, canvasRect.y);
    bool canvasHovered = TimeGUI::IsItemHovered();
    TEVector2 mouse = TimeGUI::GetMousePos();
    TimeGUIDrawList drawList = TimeGUI::GetDrawList();

    drawList.AddRectFilled(origin, TEVector2(origin.x + canvasW, origin.y + totalH), TEColor(0.06f, 0.07f, 0.08f, 1.0f));

    float32 yCursor = origin.y + 4.0f;
    const ProfileEvent *hoveredEv = nullptr;
    const ProfileGpuScope *hoveredGpu = nullptr;
    TEString hoveredThreadName;
    const bool hasFilter = !m_ScopeSearchFilter.IsEmpty();

    struct DeferredFlameText
    {
        TEVector2 Pos;
        TEString Text;
        TEColor Color;
    };
    static TEArray<DeferredFlameText> s_FlameTextsScratch;
    s_FlameTextsScratch.Clear();

    // Pass 1: All rectangles (lane headers + GPU/CPU bars) — minimizes draw-command switches & enables ForgeDrawCache
    if (hasGpuLane)
    {
        drawList.AddRectFilled(TEVector2(origin.x, yCursor), TEVector2(origin.x + canvasW, yCursor + laneHeaderH),
                               TEColor(0.07f, 0.17f, 0.21f, 1.0f));
        s_FlameTextsScratch.Add(
            {TEVector2(origin.x + 6.0f, yCursor + 3.0f), m_CachedFlameGpuHeader, TEColor(0.43f, 0.92f, 0.96f, 1.0f)});
        yCursor += laneHeaderH + 2.0f;

        int64 gpuScaleUs = (gpuSpanUs > spanUs) ? gpuSpanUs : spanUs;
        if (gpuScaleUs <= 0)
            gpuScaleUs = 1;

        for (size_t g = 0; g < frame.GpuScopes.Num(); ++g)
        {
            const ProfileGpuScope &gs = frame.GpuScopes[g];
            if (hasFilter)
            {
                TEString gName = gs.Name ? gs.Name : "";
                if (!gName.Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase) &&
                    !TEString("gpu").Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase))
                    continue;
            }

            float32 normStart = TECast<float32>(gs.StartUs) / TECast<float32>(gpuScaleUs);
            float32 normDur = (gs.DurationMs * 1000.0f) / TECast<float32>(gpuScaleUs);
            float32 x0 = origin.x + normStart * canvasW;
            float32 w = normDur * canvasW;
            if (w < 3.0f)
                w = 3.0f;
            float32 y0 = yCursor + TECast<float32>(gs.Depth) * (rowH + 2.0f);
            float32 y1 = y0 + rowH;

            TEColor fillCol =
                (gs.Depth == 0) ? TEColor(0.13f, 0.77f, 0.84f, 0.90f) : TEColor(0.23f, 0.66f, 0.88f, 0.88f);
            drawList.AddRectFilled(TEVector2(x0, y0), TEVector2(x0 + w, y1), fillCol, 2.0f);
            drawList.AddRect(TEVector2(x0, y0), TEVector2(x0 + w, y1), TEColor(0.04f, 0.09f, 0.12f, 0.86f), 2.0f);

            if (w >= 46.0f && gs.Name)
            {
                const size_t maxChars = TECast<size_t>((w - 8.0f) / 7.0f);
                const size_t rawLen = strlen(gs.Name);
                TEString label = (maxChars > 3 && rawLen > maxChars) ? (TEString(gs.Name).Substr(0, maxChars - 2) + "..")
                                                                     : TEString(gs.Name);
                s_FlameTextsScratch.Add(
                    {TEVector2(x0 + 4.0f, y0 + 2.0f), TEMove(label), TEColor(0.05f, 0.06f, 0.08f, 1.0f)});
            }

            if (canvasHovered && mouse.x >= x0 && mouse.x <= x0 + w && mouse.y >= y0 && mouse.y <= y1)
                hoveredGpu = &gs;
        }

        yCursor += TECast<float32>(gpuMaxDepth + 1) * (rowH + 2.0f) + lanePad;
    }

    const float32 invSpanUs = 1.0f / TECast<float32>(spanUs);
    for (size_t t = 0; t < m_CachedFlameLanes.Num(); ++t)
    {
        const FlameThreadLane &lane = m_CachedFlameLanes[t];

        // Thread lane header
        drawList.AddRectFilled(TEVector2(origin.x, yCursor), TEVector2(origin.x + canvasW, yCursor + laneHeaderH),
                               TEColor(0.11f, 0.13f, 0.16f, 1.0f));
        s_FlameTextsScratch.Add(
            {TEVector2(origin.x + 6.0f, yCursor + 3.0f), lane.Label, TEColor(0.84f, 0.88f, 0.94f, 1.0f)});
        yCursor += laneHeaderH + 2.0f;

        for (size_t k = 0; k < lane.EventIndices.Num(); ++k)
        {
            const size_t evIdx = lane.EventIndices[k];
            if (evIdx >= frame.Events.Num())
                continue;
            const ProfileEvent &ev = frame.Events[evIdx];

            if (hasFilter)
            {
                TEString evName = ev.Name ? ev.Name : "";
                TEString evCat = ev.Category ? ev.Category : "";
                if (!evName.Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase) &&
                    !evCat.Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase))
                    continue;
            }

            float32 normStart = TECast<float32>(ev.StartUs - minTs) * invSpanUs;
            float32 normDur = TECast<float32>(ev.DurationUs) * invSpanUs;
            float32 rawW = normDur * canvasW;
            if (rawW < 0.75f && !canvasHovered)
                continue;
            float32 x0 = origin.x + normStart * canvasW;
            float32 w = rawW < 2.0f ? 2.0f : rawW;
            float32 y0 = yCursor + TECast<float32>(ev.Depth) * (rowH + 2.0f);
            float32 y1 = y0 + rowH;

            TEColor fillCol = GetCategoryTEColor(ev.Category, 0.88f);
            drawList.AddRectFilled(TEVector2(x0, y0), TEVector2(x0 + w, y1), fillCol, 2.0f);
            drawList.AddRect(TEVector2(x0, y0), TEVector2(x0 + w, y1), TEColor(0.05f, 0.05f, 0.07f, 0.78f), 2.0f);

            if (w >= 46.0f && ev.Name)
            {
                const size_t maxChars = TECast<size_t>((w - 8.0f) / 7.0f);
                const size_t rawLen = strlen(ev.Name);
                TEString label = (maxChars > 3 && rawLen > maxChars) ? (TEString(ev.Name).Substr(0, maxChars - 2) + "..")
                                                                     : TEString(ev.Name);
                s_FlameTextsScratch.Add(
                    {TEVector2(x0 + 4.0f, y0 + 2.0f), TEMove(label), TEColor(0.06f, 0.06f, 0.08f, 1.0f)});
            }

            if (canvasHovered && mouse.x >= x0 && mouse.x <= x0 + w && mouse.y >= y0 && mouse.y <= y1)
            {
                hoveredEv = &ev;
                hoveredThreadName = lane.Label;
            }
        }

        yCursor += TECast<float32>(lane.MaxDepth + 1) * (rowH + 2.0f) + lanePad;
    }

    // Pass 2: All deferred text labels in one batched text command
    for (size_t i = 0; i < s_FlameTextsScratch.Num(); ++i)
        drawList.AddText(s_FlameTextsScratch[i].Pos, s_FlameTextsScratch[i].Text, s_FlameTextsScratch[i].Color);

    if (hoveredGpu)
    {
        float32 gpuTotalMs = frame.Counters.GpuTimeMs > 0.001f ? frame.Counters.GpuTimeMs : 1.0f;
        float32 pct = (hoveredGpu->DurationMs / gpuTotalMs) * 100.0f;
        float32 offsetMs = TECast<float32>(hoveredGpu->StartUs) / 1000.0f;
        TEString tip = TEString("[GPU Pass] ") + (hoveredGpu->Name ? hoveredGpu->Name : "GpuPass") +
                       "\nDuration: " + TEString::FromFloat(hoveredGpu->DurationMs, 3) + " ms (" +
                       TEString::FromFloat(pct, 1) + "% of GPU frame)\nOffset: +" + TEString::FromFloat(offsetMs, 3) +
                       " ms | Depth: " + TEString::FromUInt64(TECast<uint64>(hoveredGpu->Depth));
        TimeGUI::SetTooltip(tip);
    }
    else if (hoveredEv)
    {
        float32 durMs = TECast<float32>(hoveredEv->DurationUs) / 1000.0f;
        float32 framePct = (TECast<float32>(hoveredEv->DurationUs) / TECast<float32>(spanUs)) * 100.0f;
        float32 offsetMs = TECast<float32>(hoveredEv->StartUs - minTs) / 1000.0f;
        TEString tip = TEString("[") + (hoveredEv->Category ? hoveredEv->Category : "General") + "] " +
                       (hoveredEv->Name ? hoveredEv->Name : "Unnamed") + "\nThread: " + hoveredThreadName +
                       "\nDuration: " + TEString::FromFloat(durMs, 3) + " ms (" + TEString::FromFloat(framePct, 1) +
                       "%)\nOffset: +" + TEString::FromFloat(offsetMs, 3) + " ms | Depth: " +
                       TEString::FromUInt64(TECast<uint64>(hoveredEv->Depth));
        TimeGUI::SetTooltip(tip);
    }

    TimeGUI::EndPanel();
}

static void ComputeEventSelfTimesUs(const TEArray<ProfileEvent> &events, TEArray<int64> &outSelfUs)
{
    const size_t n = events.Num();
    outSelfUs.Clear();
    outSelfUs.Resize(n);
    for (size_t i = 0; i < n; ++i)
        outSelfUs[i] = events[i].DurationUs;

    // Group indices per thread and compute direct child durations in O(N) using a depth stack.
    TEMap<uint32, TEArray<size_t>> byThread;
    for (size_t i = 0; i < n; ++i)
        byThread[events[i].ThreadId].Add(i);

    for (auto &pair : byThread)
    {
        TEArray<size_t> &indices = pair.second;
        // Events within a thread are already nearly ordered by StartUs; insertion sort is O(N) on sorted input.
        for (size_t i = 1; i < indices.Num(); ++i)
        {
            size_t keyIdx = indices[i];
            int64 keyStart = events[keyIdx].StartUs;
            size_t j = i;
            while (j > 0 && events[indices[j - 1]].StartUs > keyStart)
            {
                indices[j] = indices[j - 1];
                --j;
            }
            indices[j] = keyIdx;
        }

        TEArray<size_t> stack;
        for (size_t k = 0; k < indices.Num(); ++k)
        {
            const size_t idx = indices[k];
            const ProfileEvent &ev = events[idx];
            while (!stack.IsEmpty())
            {
                const size_t topIdx = stack.Back();
                const ProfileEvent &top = events[topIdx];
                if (ev.StartUs >= top.StartUs + top.DurationUs || ev.Depth <= top.Depth)
                    stack.PopBack();
                else
                    break;
            }
            if (!stack.IsEmpty())
            {
                const size_t parentIdx = stack.Back();
                outSelfUs[parentIdx] =
                    outSelfUs[parentIdx] > ev.DurationUs ? (outSelfUs[parentIdx] - ev.DurationUs) : 0;
            }
            stack.Add(idx);
        }
    }
}

void ProfilingLayer::RenderCallTreeTable(const ProfileFrameSnapshot &frame)
{
    if (frame.Events.IsEmpty())
    {
        TimeGUI::TextMuted("No CPU scope events in selected frame.");
        return;
    }

    float32 frameMs = frame.Counters.FrameTimeMs > 0.001f ? frame.Counters.FrameTimeMs : 1.0f;

    TEArray<int64> selfTimesUs;
    ComputeEventSelfTimesUs(frame.Events, selfTimesUs);

    TimeGUI::BeginRow(12.0f);
    TimeGUI::TextMuted("Thread / Scope | Category | Inclusive (ms) | Self (ms) | % Frame");
    TimeGUI::EndRow();
    TimeGUI::Separator();

    // Group by ThreadId
    TEArray<uint32> threadIds;
    for (size_t i = 0; i < frame.Events.Num(); ++i)
    {
        uint32 tid = frame.Events[i].ThreadId;
        bool exists = false;
        for (size_t t = 0; t < threadIds.Num(); ++t)
        {
            if (threadIds[t] == tid)
            {
                exists = true;
                break;
            }
        }
        if (!exists)
            threadIds.Add(tid);
    }

    if (ScopedPanel tableScroll("##CallTreeScroll", TEVector2(0.0f, 260.0f), false); tableScroll)
    {
        for (size_t t = 0; t < threadIds.Num(); ++t)
        {
            uint32 tid = threadIds[t];
            const TEString *foundName = m_CachedThreadNames.Find(tid);
            TEString tName = (foundName && !foundName->IsEmpty())
                                 ? *foundName
                                 : ("Thread " + TEString::FromUInt64(TECast<uint64>(tid)));

            if (TimeGUI::TreeNode(tName, true))
            {
                for (size_t i = 0; i < frame.Events.Num(); ++i)
                {
                    const ProfileEvent &ev = frame.Events[i];
                    if (ev.ThreadId != tid)
                        continue;

                    if (!m_ScopeSearchFilter.IsEmpty())
                    {
                        TEString evName = ev.Name ? ev.Name : "";
                        TEString evCat = ev.Category ? ev.Category : "";
                        if (!evName.Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase) &&
                            !evCat.Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase))
                            continue;
                    }

                    const int64 selfUs = selfTimesUs[i];
                    float32 incMs = TECast<float32>(ev.DurationUs) / 1000.0f;
                    float32 selfMs = TECast<float32>(selfUs) / 1000.0f;
                    float32 pct = (incMs / frameMs) * 100.0f;

                    TEString indent;
                    for (uint16 d = 0; d < ev.Depth; ++d)
                        indent += "  ";

                    TimeGUI::BeginRow(10.0f);
                    TimeGUI::Text(indent + (ev.Name ? ev.Name : "Unnamed"));
                    TimeGUI::TextColored(GetCategoryTEColor(ev.Category), ev.Category ? ev.Category : "General");
                    TimeGUI::Text(TEString::FromFloat(incMs, 3) + " ms");
                    TimeGUI::Text(TEString::FromFloat(selfMs, 3) + " ms");
                    TimeGUI::Text(TEString::FromFloat(pct, 1) + "%");
                    TimeGUI::EndRow();
                }
                TimeGUI::TreePop();
            }
        }
    }
}

void ProfilingLayer::RenderHotspotsTable(const ProfileFrameSnapshot &frame)
{
    if (frame.Events.IsEmpty())
    {
        TimeGUI::TextMuted("No CPU scope events in selected frame.");
        return;
    }

    if (TimeGUI::Button(m_SortHotspotsBySelf ? "Sort: Self Time (desc)" : "Sort: Inclusive Time (desc)"))
    {
        m_SortHotspotsBySelf = !m_SortHotspotsBySelf;
        TimeGUI::MarkSignalDirty(s_ProfilerSignal);
    }

    const bool hotspotsDirty = (m_CachedHotspotsFrameIdx != frame.FrameIndex) ||
                               (m_CachedHotspotsBySelf != m_SortHotspotsBySelf) ||
                               (m_CachedHotspotsFilter != m_ScopeSearchFilter);
    if (hotspotsDirty)
    {
        TEArray<int64> selfTimesUs;
        ComputeEventSelfTimesUs(frame.Events, selfTimesUs);

        TEMap<TEString, HotspotRow> map;
        for (size_t i = 0; i < frame.Events.Num(); ++i)
        {
            const ProfileEvent &ev = frame.Events[i];
            TEString nameStr = ev.Name ? ev.Name : "Unnamed";
            TEString catStr = ev.Category ? ev.Category : "General";

            if (!m_ScopeSearchFilter.IsEmpty())
            {
                if (!nameStr.Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase) &&
                    !catStr.Contains(m_ScopeSearchFilter, ESearchCase::IgnoreCase))
                    continue;
            }

            const int64 selfUs = selfTimesUs[i];
            TEString key = catStr + "::" + nameStr;
            HotspotRow &row = map[key];
            if (row.Name.IsEmpty())
            {
                row.Name = nameStr;
                row.Category = catStr;
            }
            row.InclusiveUs += ev.DurationUs;
            row.SelfUs += selfUs;
            row.Calls++;
        }

        m_CachedHotspots.Clear();
        m_CachedHotspots.Reserve(map.Size());
        for (const auto &pair : map)
            m_CachedHotspots.Add(pair.second);

        for (size_t i = 1; i < m_CachedHotspots.Num(); ++i)
        {
            HotspotRow key = m_CachedHotspots[i];
            int64 keyVal = m_SortHotspotsBySelf ? key.SelfUs : key.InclusiveUs;
            size_t j = i;
            while (j > 0 &&
                   ((m_SortHotspotsBySelf ? m_CachedHotspots[j - 1].SelfUs : m_CachedHotspots[j - 1].InclusiveUs) <
                    keyVal))
            {
                m_CachedHotspots[j] = m_CachedHotspots[j - 1];
                --j;
            }
            m_CachedHotspots[j] = key;
        }

        const float32 frameMs = frame.Counters.FrameTimeMs > 0.001f ? frame.Counters.FrameTimeMs : 1.0f;
        for (size_t i = 0; i < m_CachedHotspots.Num(); ++i)
        {
            HotspotRow &r = m_CachedHotspots[i];
            const float32 incMs = TECast<float32>(r.InclusiveUs) / 1000.0f;
            const float32 selfMs = TECast<float32>(r.SelfUs) / 1000.0f;
            const float32 pct = (incMs / frameMs) * 100.0f;
            r.IncText = TEString::FromFloat(incMs, 3) + " ms";
            r.SelfText = TEString::FromFloat(selfMs, 3) + " ms";
            r.PctText = TEString::FromFloat(pct, 1) + "%";
            r.CallsText = TEString::FromUInt64(TECast<uint64>(r.Calls));
            r.CatColor = GetCategoryTEColor(r.Category.c_str());
        }

        m_CachedHotspotsFrameIdx = frame.FrameIndex;
        m_CachedHotspotsBySelf = m_SortHotspotsBySelf;
        m_CachedHotspotsFilter = m_ScopeSearchFilter;
    }

    const TEArray<HotspotRow> &rows = m_CachedHotspots;

    TimeGUI::TextMuted("Scope | Category | Inclusive | Self | % Frame | Calls");
    TimeGUI::Separator();
    const TEVector4 tableTopRect = TimeGUI::GetItemRect();
    const float32 tableClipMinY = tableTopRect.y - 24.0f;
    const float32 tableClipMaxY = tableTopRect.y + 260.0f + 24.0f;

    if (ScopedPanel hotspotsScroll("##HotspotsScroll", TEVector2(0.0f, 260.0f), false); hotspotsScroll)
    {
        float32 availW = TimeGUI::GetAvailableRegion().x;
        if (availW < 360.0f)
            availW = 360.0f;
        const float32 rowH = 20.0f;
        const float32 totalH = Max(rowH, TECast<float32>(rows.Num()) * rowH);
        TimeGUI::InvisibleButton("##HotspotsCanvas", TEVector2(availW, totalH));
        const TEVector4 rect = TimeGUI::GetItemRect();
        const float32 clipMinY = tableClipMinY;
        const float32 clipMaxY = tableClipMaxY;

        TimeGUIDrawList dl = TimeGUI::GetDrawList();
        const float32 colName = rect.x + 4.0f;
        const float32 colCat = rect.x + availW * 0.44f;
        const float32 colInc = rect.x + availW * 0.58f;
        const float32 colSelf = rect.x + availW * 0.72f;
        const float32 colPct = rect.x + availW * 0.85f;
        const float32 colCalls = rect.x + availW * 0.93f;
        const TEColor stripeCol(0.10f, 0.11f, 0.14f, 0.55f);
        const TEColor textCol(0.88f, 0.90f, 0.94f, 1.0f);
        const TEColor dimCol(0.68f, 0.72f, 0.78f, 1.0f);

        // Pass 1: Alternating row backgrounds (visible rows only)
        for (size_t i = 0; i < rows.Num(); ++i)
        {
            const float32 y0 = rect.y + TECast<float32>(i) * rowH;
            if (y0 + rowH < clipMinY)
                continue;
            if (y0 > clipMaxY)
                break;
            if ((i & 1u) != 0u)
                dl.AddRectFilled(TEVector2(rect.x, y0), TEVector2(rect.x + availW, y0 + rowH), stripeCol);
        }

        // Pass 2: Pre-formatted column text (single batched text command, visible rows only)
        for (size_t i = 0; i < rows.Num(); ++i)
        {
            const float32 y0 = rect.y + TECast<float32>(i) * rowH;
            if (y0 + rowH < clipMinY)
                continue;
            if (y0 > clipMaxY)
                break;
            const HotspotRow &r = rows[i];
            const float32 ty = y0 + 2.0f;
            dl.AddText(TEVector2(colName, ty), r.Name, textCol);
            dl.AddText(TEVector2(colCat, ty), r.Category, r.CatColor);
            dl.AddText(TEVector2(colInc, ty), r.IncText, textCol);
            dl.AddText(TEVector2(colSelf, ty), r.SelfText, dimCol);
            dl.AddText(TEVector2(colPct, ty), r.PctText, dimCol);
            dl.AddText(TEVector2(colCalls, ty), r.CallsText, dimCol);
        }
    }
}

void ProfilingLayer::RenderSystemInfo(const FrameStatsSummary &stats, const ProfileFrameSnapshot *selectedFrame)
{
    const float32 gameMs = selectedFrame ? selectedFrame->Counters.GameTimeMs : m_CurrentMetrics.gameTime;
    const float32 renderMs = selectedFrame ? selectedFrame->Counters.RenderTimeMs : m_CurrentMetrics.renderTime;
    const float32 physicsMs = selectedFrame ? selectedFrame->Counters.PhysicsTimeMs : m_CurrentMetrics.physicsTime;
    const float32 uiMs = selectedFrame ? selectedFrame->Counters.UITimeMs : m_CurrentMetrics.uiTime;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("FPS:");
    TimeGUI::TextColored(Vec4ToColor(m_FPSColor), TEString::FromFloat(stats.AvgFps, 1));
    TimeGUI::TextMuted("(1% Low: " + TEString::FromFloat(stats.OnePctLowFps, 1) + ")");
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Frame Time:");
    TimeGUI::TextColored(Vec4ToColor(GetColorForValue(stats.AvgMs, 16.67f, 33.33f)),
                         TEString::FromFloat(stats.AvgMs, 2) + " ms");
    TimeGUI::TextMuted("(Min: " + TEString::FromFloat(stats.MinMs, 2) + " | Max: " + TEString::FromFloat(stats.MaxMs, 2) +
                       " | P95: " + TEString::FromFloat(stats.P95Ms, 2) + " | P99: " +
                       TEString::FromFloat(stats.P99Ms, 2) + ")");
    TimeGUI::EndRow();

    TimeGUI::Separator();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("CPU Usage:");
    TimeGUI::TextColored(Vec4ToColor(GetColorForValue(m_CurrentMetrics.cpuUsage, 70.0f, 90.0f)),
                         TEString::FromFloat(m_CurrentMetrics.cpuUsage, 1) + "%");
    TimeGUI::TextMuted("(" + TEString::FromFloat(GetAverageCPUUsage(), 1) + "% avg)");
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("System RAM:");
    TimeGUI::TextColored(Vec4ToColor(GetColorForValue(m_CurrentMetrics.ramUsage, 70.0f, 90.0f)),
                         TEString::FromFloat(m_CurrentMetrics.ramUsage, 1) + "%");
    TimeGUI::EndRow();

    TimeGUI::Separator();

    float32 sumTime = gameMs + renderMs + physicsMs + uiMs;
    float32 gamePct = sumTime > 0.001f ? gameMs / sumTime : 0.0f;
    float32 renderPct = sumTime > 0.001f ? renderMs / sumTime : 0.0f;
    float32 physicsPct = sumTime > 0.001f ? physicsMs / sumTime : 0.0f;
    float32 uiPct = sumTime > 0.001f ? uiMs / sumTime : 0.0f;

    TimeGUI::Text("Frame Timing Breakdown");
    float32 width = TimeGUI::GetAvailableRegion().x;
    if (width < 40.0f)
        width = 40.0f;
    const float32 height = 22.0f;
    TimeGUI::InvisibleButton("##TimingBreakdownBar", TEVector2(width, height));
    TEVector4 barRect = TimeGUI::GetItemRect();
    TEVector2 barPos(barRect.x, barRect.y);
    TimeGUIDrawList drawList = TimeGUI::GetDrawList();

    drawList.AddRectFilled(barPos, TEVector2(barPos.x + width, barPos.y + height), TEColor(0.12f, 0.12f, 0.12f, 1.0f));
    float32 cx = barPos.x;
    if (sumTime > 0.001f)
    {
        auto seg = [&](float32 pct, const TEColor &col)
        {
            float32 w = width * pct;
            if (w > 0.0f)
            {
                drawList.AddRectFilled(TEVector2(cx, barPos.y), TEVector2(cx + w, barPos.y + height), col);
                cx += w;
            }
        };
        seg(gamePct, TEColor(0.20f, 0.80f, 0.20f, 1.0f));
        seg(renderPct, TEColor(0.12f, 0.56f, 1.0f, 1.0f));
        seg(physicsPct, TEColor(1.0f, 0.50f, 0.31f, 1.0f));
        seg(uiPct, TEColor(1.0f, 0.84f, 0.0f, 1.0f));
    }
    drawList.AddRect(barPos, TEVector2(barPos.x + width, barPos.y + height), TEColor(0.39f, 0.39f, 0.39f, 1.0f));
    TimeGUI::Spacer(4.0f);

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 0.2f, 1.0f), "Game Update:  ");
    TimeGUI::Text(TEString::FromFloat(gameMs, 2) + " ms (" + TEString::FromFloat(gamePct * 100.0f, 1) + "%)");
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.12f, 0.56f, 1.0f, 1.0f), "Render Flush: ");
    TimeGUI::Text(TEString::FromFloat(renderMs, 2) + " ms (" + TEString::FromFloat(renderPct * 100.0f, 1) + "%)");
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(1.0f, 0.5f, 0.31f, 1.0f), "Physics Step: ");
    TimeGUI::Text(TEString::FromFloat(physicsMs, 2) + " ms (" + TEString::FromFloat(physicsPct * 100.0f, 1) + "%)");
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(1.0f, 0.84f, 0.0f, 1.0f), "UI Render:    ");
    TimeGUI::Text(TEString::FromFloat(uiMs, 2) + " ms (" + TEString::FromFloat(uiPct * 100.0f, 1) + "%)");
    TimeGUI::EndRow();

    if (Instrumentor::Get().IsGpuProfilingAvailable())
    {
        const float32 gpuMs = selectedFrame ? selectedFrame->Counters.GpuTimeMs : 0.0f;
        TimeGUI::BeginRow(6.0f);
        TimeGUI::TextColored(TEColor(0.18f, 0.84f, 0.92f, 1.0f), "GPU Hardware: ");
        TimeGUI::Text(TEString::FromFloat(gpuMs, 2) + " ms");
        TimeGUI::EndRow();
    }

    TimeGUI::Separator();
    if (m_ShowSystemInfo)
    {
        TimeGUI::Text("CPU: " + m_CPUName + " (" + TEString::FromUInt64(TECast<uint64>(m_CPUCores)) + " cores)");
        TimeGUI::Text("GPU: " + m_GPUName);
        TimeGUI::Text("RAM: " + FormatBytes(TECast<uint64_t>(m_RAMTotal) * 1024ull * 1024ull));
    }
}

void ProfilingLayer::RenderRenderingInfo(const ProfileFrameSnapshot *selectedFrame)
{
    const uint32 drawCalls = selectedFrame ? selectedFrame->Counters.DrawCalls : m_CurrentMetrics.drawCalls;
    const uint32 triangles = selectedFrame ? selectedFrame->Counters.Triangles : m_CurrentMetrics.triangles;
    const uint32 vertices = selectedFrame ? selectedFrame->Counters.Vertices : m_CurrentMetrics.vertices;
    const uint32 textures = selectedFrame ? selectedFrame->Counters.Textures : m_CurrentMetrics.textures;
    const uint32 shaders = selectedFrame ? selectedFrame->Counters.Shaders : m_CurrentMetrics.shaders;
    const float32 gpuMs = selectedFrame ? selectedFrame->Counters.GpuTimeMs : 0.0f;
    const float32 cpuMs = selectedFrame ? selectedFrame->Counters.FrameTimeMs : m_CurrentMetrics.frameTime;
    const bool gpuAvailable = Instrumentor::Get().IsGpuProfilingAvailable();

    TimeGUI::BeginRow(8.0f);
    TimeGUI::Text("GPU Hardware Frame Time:");
    if (gpuAvailable)
    {
        TimeGUI::TextColored(Vec4ToColor(GetColorForValue(gpuMs, 12.0f, 16.67f)), TEString::FromFloat(gpuMs, 2) + " ms");
        if (gpuMs > 0.5f && gpuMs >= cpuMs * 0.88f)
            TimeGUI::TextColored(TEColor(1.0f, 0.55f, 0.22f, 1.0f), "[GPU Bound]");
        else if (cpuMs > 0.5f && cpuMs > gpuMs * 1.15f)
            TimeGUI::TextColored(TEColor(0.32f, 0.68f, 1.0f, 1.0f), "[CPU Bound]");
        else
            TimeGUI::TextColored(TEColor(0.28f, 0.86f, 0.45f, 1.0f), "[Balanced]");
    }
    else
    {
        TimeGUI::TextMuted("Unavailable on current backend / headless context");
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Draw Calls:");
    TimeGUI::TextColored(Vec4ToColor(m_FPSColor), TEString::FromUInt64(TECast<uint64>(drawCalls)));
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Triangles:");
    TimeGUI::TextColored(Vec4ToColor(m_FPSColor), TEString::FromUInt64(TECast<uint64>(triangles)));
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Vertices:");
    TimeGUI::TextColored(Vec4ToColor(m_FPSColor), TEString::FromUInt64(TECast<uint64>(vertices)));
    TimeGUI::EndRow();

    TimeGUI::Separator();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Textures:");
    TimeGUI::TextColored(Vec4ToColor(m_CPUColor), TEString::FromUInt64(TECast<uint64>(textures)));
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Shaders:");
    TimeGUI::TextColored(Vec4ToColor(m_CPUColor), TEString::FromUInt64(TECast<uint64>(shaders)));
    TimeGUI::EndRow();

    if (selectedFrame && !selectedFrame->GpuScopes.IsEmpty())
    {
        TimeGUI::Separator();
        TimeGUI::Text("GPU Passes (Hardware Timestamps)");
        float32 denomMs = gpuMs > 0.001f ? gpuMs : 1.0f;
        TimeGUI::TextMuted("GPU Pass | Duration (ms) | % GPU Frame | Depth");
        TimeGUI::Separator();

        for (size_t g = 0; g < selectedFrame->GpuScopes.Num(); ++g)
        {
            const ProfileGpuScope &gs = selectedFrame->GpuScopes[g];
            float32 pct = (gs.DurationMs / denomMs) * 100.0f;
            TimeGUI::BeginRow(10.0f);
            TimeGUI::TextColored(TEColor(0.22f, 0.85f, 0.94f, 1.0f), gs.Name ? gs.Name : "GpuPass");
            TimeGUI::Text(TEString::FromFloat(gs.DurationMs, 3) + " ms");
            TimeGUI::Text(TEString::FromFloat(pct, 1) + "%");
            TimeGUI::Text(TEString::FromUInt64(TECast<uint64>(gs.Depth)));
            TimeGUI::EndRow();
        }
    }

    TimeGUI::Separator();
    if (m_ShowGraphs)
    {
        if (gpuAvailable && !m_CachedSummaries.IsEmpty())
        {
            TEArray<float> gpuHistory;
            gpuHistory.Reserve(m_CachedSummaries.Num());
            for (size_t i = 0; i < m_CachedSummaries.Num(); ++i)
                gpuHistory.Add(m_CachedSummaries[i].Counters.GpuTimeMs);
            RenderGraph("GPU Frame Time (ms)", gpuHistory, TEVector4(0.18f, 0.84f, 0.92f, 1.0f), 0.0f, 33.33f);
        }
        if (!m_DrawCallHistory.IsEmpty())
            RenderGraph("Draw Calls", m_DrawCallHistory, m_CPUColor, 0.0f, 500.0f);
    }
}

void ProfilingLayer::RenderMemoryInfo()
{
    if (m_ShowGraphs)
    {
        RenderGraph("Process Private Heap (MB)", m_HeapHistory, m_RAMColor, 0.0f, 1024.0f);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Tagged Memory Allocations (TE_PROFILE_MEMORY)");
    TEArray<ProfileMemoryTag> memTags;
    Instrumentor::Get().GetMemoryTagsCopy(memTags);

    if (memTags.IsEmpty())
    {
        TimeGUI::TextMuted("No TE_PROFILE_MEMORY tags recorded yet.");
    }
    else
    {
        TimeGUI::TextMuted("Tag | Active | Peak | Allocs");
        TimeGUI::Separator();
        for (size_t i = 0; i < memTags.Num(); ++i)
        {
            const ProfileMemoryTag &t = memTags[i];
            TimeGUI::BeginRow(10.0f);
            TimeGUI::Text(t.Tag);
            TimeGUI::Text(FormatBytes(TECast<uint64_t>(t.ActiveBytes > 0 ? t.ActiveBytes : 0)));
            TimeGUI::Text(FormatBytes(TECast<uint64_t>(t.PeakBytes > 0 ? t.PeakBytes : 0)));
            TimeGUI::Text(TEString::FromUInt64(TECast<uint64>(t.AllocCount)));
            TimeGUI::EndRow();
        }
    }

    TimeGUI::Separator();
    TimeGUI::Text("Process & Tracked Class Allocations");
    TimeGUI::TextMuted("Metric / Class | Count | Size");
    TimeGUI::Separator();
    for (const auto &pair : m_ClassAllocations)
    {
        TimeGUI::BeginRow(10.0f);
        TimeGUI::Text(pair.first);
        TimeGUI::Text(TEString::FromUInt64(TECast<uint64>(pair.second.count)));
        TimeGUI::Text(FormatBytes(TECast<uint64_t>(pair.second.sizeBytes)));
        TimeGUI::EndRow();
    }
}

void ProfilingLayer::RenderSubsystemsTab(const ProfileFrameSnapshot *selectedFrame)
{
    TimeGUI::Text("ECS & Scene");
    TimeGUI::Text("  Active Entities: " +
                  TEString::FromUInt64(TECast<uint64>(selectedFrame ? selectedFrame->Counters.ActiveEntities : 0u)));

    TimeGUI::Separator();
    TimeGUI::Text("Timeline Markers (profile mark <label>)");
    bool anyMarkers = false;
    for (size_t i = 0; i < m_CachedSummaries.Num(); ++i)
    {
        const ProfileFrameSummary &f = m_CachedSummaries[i];
        if (f.MarkerCount > 0u && !f.FirstMarkerLabel.IsEmpty())
        {
            anyMarkers = true;
            TimeGUI::TextColored(TEColor(0.25f, 0.90f, 1.0f, 1.0f),
                                 "  [Frame #" + TEString::FromUInt64(f.FrameIndex) + "] " + f.FirstMarkerLabel);
        }
    }
    if (!anyMarkers)
        TimeGUI::TextMuted("  No markers in ring buffer. Run 'profile mark <label>' in Terminal Shell.");

    TimeGUI::Separator();
    TimeGUI::Text("Network & Rollback Telemetry");
    NetworkTelemetrySummary net = Instrumentor::Get().GetNetworkSummaryCopy();
    TimeGUI::Text("  Total Bytes Sent     : " + FormatBytes(TECast<uint64_t>(net.TotalBytesSent)));
    TimeGUI::Text("  Total Bytes Received : " + FormatBytes(TECast<uint64_t>(net.TotalBytesReceived)));
    TimeGUI::Text("  Total Rollbacks      : " + TEString::FromUInt64(net.TotalRollbacks));

    if (!net.RpcStats.IsEmpty())
    {
        TimeGUI::TextMuted("RPC Name | Payload Bytes");
        TimeGUI::Separator();
        for (const auto &pair : net.RpcStats)
        {
            TimeGUI::BeginRow(10.0f);
            TimeGUI::Text(pair.first);
            TimeGUI::Text(FormatBytes(TECast<uint64_t>(pair.second)));
            TimeGUI::EndRow();
        }
    }
}

void ProfilingLayer::RenderPerformanceGraphs()
{
    RenderGraph("FPS", m_FPSHistory, m_FPSColor, 0.0f, 144.0f);
    RenderGraph("Frame Time (ms)", m_FrameTimeHistory, m_FPSColor, 0.0f, 33.3f);
    RenderGraph("Game Update Time (ms)", m_GameTimeHistory, TEVector4(0.2f, 0.8f, 0.2f, 1.0f), 0.0f, 16.7f);
    RenderGraph("Render Flush Time (ms)", m_RenderTimeHistory, TEVector4(0.12f, 0.56f, 1.0f, 1.0f), 0.0f, 16.7f);
    RenderGraph("Physics Step Time (ms)", m_PhysicsTimeHistory, TEVector4(1.0f, 0.5f, 0.31f, 1.0f), 0.0f, 16.7f);
    RenderGraph("UI Render Time (ms)", m_UITimeHistory, TEVector4(1.0f, 0.84f, 0.0f, 1.0f), 0.0f, 16.7f);
    RenderGraph("CPU Usage (%)", m_CPUHistory, m_CPUColor, 0.0f, 100.0f);
    RenderGraph("RAM Usage (%)", m_RAMHistory, m_RAMColor, 0.0f, 100.0f);
}

void ProfilingLayer::RenderGraph(const TEString &title, const TEArray<float> &data, const TEColor &color,
                                 float minValue, float maxValue)
{
    if (data.IsEmpty())
        return;

    float32 currentVal = data[data.Num() - 1];
    float32 minVal = data[0];
    float32 maxVal = data[0];
    float64 sumVal = 0.0;
    for (size_t i = 0; i < data.Num(); ++i)
    {
        if (data[i] < minVal)
            minVal = data[i];
        if (data[i] > maxVal)
            maxVal = data[i];
        sumVal += TECast<float64>(data[i]);
    }
    float32 avgVal = TECast<float32>(sumVal / TECast<float64>(data.Num()));

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(color, title + ":");
    TimeGUI::TextColored(TEColor(0.95f, 0.96f, 0.98f, 1.0f), TEString::FromFloat(currentVal, 1));
    TimeGUI::TextMuted("(Avg: " + TEString::FromFloat(avgVal, 1) + " | Min: " + TEString::FromFloat(minVal, 1) +
                       " | Max: " + TEString::FromFloat(maxVal, 1) + ")");
    TimeGUI::EndRow();

    float32 availW = TimeGUI::GetAvailableRegion().x;
    if (availW < 40.0f)
        availW = 40.0f;
    TEVector2 graphSize(availW, 56.0f);
    TimeGUI::InvisibleButton("##Graph_" + title, graphSize);
    TEVector4 rect = TimeGUI::GetItemRect();
    TEVector2 graphPos(rect.x, rect.y);
    TimeGUIDrawList drawList = TimeGUI::GetDrawList();
    DrawLineGraph(drawList, graphPos, graphSize, data, color, minValue, maxValue, title);
    TimeGUI::Spacer(4.0f);
}

void ProfilingLayer::DrawLineGraph(const TimeGUIDrawList &drawList, const TEVector2 &pos, const TEVector2 &size,
                                   const TEArray<float> &data, const TEColor &color, float minValue, float maxValue,
                                   const TEString &label)
{
    (void)label;
    if (data.IsEmpty())
        return;

    drawList.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), TEColor(0.07f, 0.08f, 0.09f, 1.0f), 4.0f);

    for (int i = 0; i <= 4; i++)
    {
        float y = pos.y + (size.y * i / 4.0f);
        drawList.AddLine(TEVector2(pos.x, y), TEVector2(pos.x + size.x, y), TEColor(0.16f, 0.17f, 0.20f, 0.78f));
    }

    if (data.Num() > 1)
    {
        float range = maxValue - minValue;
        if (range <= 0.0f)
            range = 1.0f;

        TEColor fillCol(color.r, color.g, color.b, color.a * 0.18f);
        TEColor lineCol(color.r, color.g, color.b, color.a);

        for (size_t i = 1; i < data.Num(); i++)
        {
            float x1 = pos.x + (size.x * TECast<float>(i - 1) / TECast<float>(data.Num() - 1));
            float val1 = ClampF(data[i - 1], minValue, maxValue);
            float y1 = pos.y + size.y - (size.y * (val1 - minValue) / range);

            float x2 = pos.x + (size.x * TECast<float>(i) / TECast<float>(data.Num() - 1));
            float val2 = ClampF(data[i], minValue, maxValue);
            float y2 = pos.y + size.y - (size.y * (val2 - minValue) / range);

            TEVector2 p1(x1, y1);
            TEVector2 p2(x2, y2);
            TEVector2 p3(x2, pos.y + size.y);
            TEVector2 p4(x1, pos.y + size.y);
            drawList.AddTriangleFilled(p1, p2, p3, fillCol);
            drawList.AddTriangleFilled(p1, p3, p4, fillCol);
            drawList.AddLine(p1, p2, lineCol, 2.0f);
        }
    }

    drawList.AddRect(pos, TEVector2(pos.x + size.x, pos.y + size.y), TEColor(0.24f, 0.26f, 0.31f, 0.78f), 4.0f);
}

TEString ProfilingLayer::FormatBytes(uint64_t bytes)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int unitIndex = 0;
    double size = TECast<double>(bytes);
    while (size >= 1024.0 && unitIndex < 4)
    {
        size /= 1024.0;
        unitIndex++;
    }
    return TEString::FromDouble(size, 1) + " " + units[unitIndex];
}

TEColor ProfilingLayer::GetColorForValue(float value, float warningThreshold, float criticalThreshold)
{
    if (value >= criticalThreshold)
        return m_CriticalColor;
    if (value >= warningThreshold)
        return m_WarningColor;
    return m_FPSColor;
}

static EditorPanelComponent BuildProfilingPanelDesc()
{
    auto panel = CreateRef<ProfilingLayer>();
    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = 100;
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = panel->IsWindowMenuExposed();
    desc.ManagesOwnWindow = true;
    desc.OnAttachFn = [panel]() { panel->OnAttach(); };
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.EnumerateSubStatesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> tabs;
        tabs.Add("CPUProfiler");
        tabs.Add("Overview");
        tabs.Add("Rendering");
        tabs.Add("Memory");
        tabs.Add("Subsystems");
        tabs.Add("Graphs");
        return tabs;
    };
    desc.SetSubStateFn = [](const TEString &subState) -> bool
    {
        const char *kNames[6] = {"CPUProfiler", "Overview", "Rendering", "Memory", "Subsystems", "Graphs"};
        for (int32_t i = 0; i < 6; ++i)
        {
            if (subState.Equals(kNames[i], ESearchCase::IgnoreCase))
            {
                TimeGUI::SetTabBarActiveIndex("PerformanceTabs", i);
                if (s_ProfilerSignal != 0)
                    TimeGUI::MarkSignalDirty(s_ProfilerSignal);
                return true;
            }
        }
        return false;
    };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(ProfilingLayer, BuildProfilingPanelDesc);
