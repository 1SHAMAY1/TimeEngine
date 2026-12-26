#include "PreRequisites.h"
#include "Layers/ProfilingLayer.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "RendererContext.hpp"
#include "TimeGUI.hpp"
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

StackProfileScope::StackProfileScope(const TEString &name, size_t size) : funcName(name)
{
    ProfilingLayer::PushStackFrame(name, size);
}

StackProfileScope::~StackProfileScope() { ProfilingLayer::PopStackFrame(funcName); }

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

void ProfilingLayer::PushStackFrame(const TEString &functionName, size_t sizeBytes)
{
    auto *inst = GetInstance();
    if (inst)
        inst->m_ActiveStackFrames[functionName] = sizeBytes;
}

void ProfilingLayer::PopStackFrame(const TEString &functionName)
{
    auto *inst = GetInstance();
    if (inst)
        inst->m_ActiveStackFrames.erase(functionName);
}

ProfilingLayer::ProfilingLayer() : IEditorPanel("ProfilingLayer")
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

    size_t totalStackBytes = 0;
    for (const auto &pair : m_ActiveStackFrames)
        totalStackBytes += pair.second;
    PushHistorySample(m_StackHistory, TECast<float32>(totalStackBytes) / 1024.0f);

    // Update smoothed FPS and latched status with hysteresis
    m_SmoothedFPS = m_FPSHistory.IsEmpty() ? m_CurrentMetrics.fps : GetAverageFPS();
    switch (m_FPSStatus)
    {
    case EPerformanceStatus::Critical:
        if (m_SmoothedFPS >= 60.0f)
            m_FPSStatus = EPerformanceStatus::Good;
        else if (m_SmoothedFPS >= 30.0f)
            m_FPSStatus = EPerformanceStatus::Notice;
        break;
    case EPerformanceStatus::Notice:
        if (m_SmoothedFPS < 28.0f)
            m_FPSStatus = EPerformanceStatus::Critical;
        else if (m_SmoothedFPS >= 60.0f)
            m_FPSStatus = EPerformanceStatus::Good;
        break;
    case EPerformanceStatus::Good:
    default:
        if (m_SmoothedFPS < 28.0f)
            m_FPSStatus = EPerformanceStatus::Critical;
        else if (m_SmoothedFPS < 58.0f)
            m_FPSStatus = EPerformanceStatus::Notice;
        break;
    }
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
    if (m_CachedFrames.IsEmpty())
        return s;

    TEArray<float32> times;
    times.Reserve(m_CachedFrames.Num());
    float64 sum = 0.0;
    for (size_t i = 0; i < m_CachedFrames.Num(); ++i)
    {
        float32 ms = m_CachedFrames[i].Counters.FrameTimeMs;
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

uint32_t ProfilingLayer::GetCategoryColorU32(const char *category, uint8 alpha)
{
    TEVector4 c = GetCategoryColorVec4(category);
    return TIMEGUI_COL32(TECast<int>(c.x * 255.0f), TECast<int>(c.y * 255.0f), TECast<int>(c.z * 255.0f), alpha);
}

TEVector4 ProfilingLayer::GetCategoryColorVec4(const char *category)
{
    TEString cat = category ? TEString(category).ToLower() : TEString("general");
    if (cat == "game")
        return TEVector4(0.24f, 0.78f, 0.36f, 1.0f);
    if (cat == "render")
        return TEVector4(0.20f, 0.56f, 0.96f, 1.0f);
    if (cat == "physics")
        return TEVector4(0.95f, 0.48f, 0.22f, 1.0f);
    if (cat == "ui")
        return TEVector4(0.96f, 0.78f, 0.18f, 1.0f);
    if (cat == "ecs")
        return TEVector4(0.62f, 0.42f, 0.94f, 1.0f);
    if (cat == "script")
        return TEVector4(0.88f, 0.34f, 0.68f, 1.0f);
    if (cat == "audio")
        return TEVector4(0.18f, 0.80f, 0.78f, 1.0f);
    if (cat == "core")
        return TEVector4(0.55f, 0.64f, 0.76f, 1.0f);
    return TEVector4(0.42f, 0.52f, 0.64f, 1.0f);
}

void ProfilingLayer::RenderPerformanceWindow()
{
    if (!m_Visible && !m_IsVisible)
        return;

    if (m_CPUName.IsEmpty() || m_CPUName == "Unknown CPU")
        GetSystemInfo();

    // Pull latest snapshot history from Core Instrumentor
    Instrumentor::Get().GetFrameHistoryCopy(m_CachedFrames);
    Instrumentor::Get().GetThreadNamesCopy(m_CachedThreadNames);

    if (m_SelectedFrameIndex >= TECast<int32>(m_CachedFrames.Num()))
        m_SelectedFrameIndex = m_CachedFrames.IsEmpty() ? -1 : TECast<int32>(m_CachedFrames.Num() - 1);

    const ProfileFrameSnapshot *selectedFrame = nullptr;
    if (!m_CachedFrames.IsEmpty())
    {
        if (m_SelectedFrameIndex >= 0 && m_SelectedFrameIndex < TECast<int32>(m_CachedFrames.Num()))
            selectedFrame = &m_CachedFrames[TECast<size_t>(m_SelectedFrameIndex)];
        else
            selectedFrame = &m_CachedFrames[m_CachedFrames.Num() - 1];
    }

    FrameStatsSummary stats = ComputeFrameStats();

    TimeGUI::SetNextWindowPos(m_WindowPos, TimeGUICond_FirstUseEver);
    TimeGUI::SetNextWindowSize(m_WindowSize, TimeGUICond_FirstUseEver);

    TimeGUIWindowFlags windowFlags = TimeGUIWindowFlags_NoCollapse;
    if (!m_WindowResizable)
        windowFlags |= TimeGUIWindowFlags_NoResize;
    if (m_IsFloating)
        windowFlags |= TimeGUIWindowFlags_NoDocking;

    bool windowOpen = true;
    if (TimeGUI::Begin(GetTitle().c_str(), &windowOpen, windowFlags))
    {
        RenderToolbar(stats);
        TimeGUI::Separator();
        RenderFrameScrubber();
        TimeGUI::Separator();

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
    }
    TimeGUI::End();

    if (!windowOpen)
        SetVisible(false);
}

void ProfilingLayer::RenderToolbar(const FrameStatsSummary &stats)
{
    Instrumentor &inst = Instrumentor::Get();
    ProfileSessionStatus st = inst.GetSessionStatus();

    // Record / Stop Session
    if (st.IsRecording)
    {
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.75f, 0.16f, 0.16f, 1.0f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.88f, 0.22f, 0.22f, 1.0f));
        TEString recLabel = "Stop Rec (" + TEString::FromFloat(st.ElapsedSeconds, 1) + "s)";
        if (TimeGUI::Button(recLabel.c_str()))
        {
            TEString writtenPath;
            if (inst.EndSession(nullptr, &writtenPath))
                m_LastActionMessage = "Saved session: " + writtenPath;
            else
                m_LastActionMessage = "Failed to save session.";
        }
        TimeGUI::PopStyleColor(2);
    }
    else
    {
        if (TimeGUI::Button("Record"))
        {
            inst.BeginSession("EditorCapture", "", EProfileDumpFormat::All);
            m_LastActionMessage = "Recording started...";
        }
    }

    TimeGUI::SameLine(0, 6.0f);
    if (TimeGUI::Button("Dump 120f"))
    {
        TEString writtenPath;
        if (inst.DumpLastFrames(120, "", EProfileDumpFormat::All, nullptr, &writtenPath))
            m_LastActionMessage = "Dumped: " + writtenPath;
        else
            m_LastActionMessage = "No buffered frames to dump.";
    }

    TimeGUI::SameLine(0, 6.0f);
    bool paused = st.IsPaused;
    if (paused)
    {
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.20f, 0.45f, 0.72f, 1.0f));
        if (TimeGUI::Button("Resume"))
        {
            inst.SetPaused(false);
            m_SelectedFrameIndex = -1;
        }
        TimeGUI::PopStyleColor(1);
    }
    else
    {
        if (TimeGUI::Button("Pause"))
        {
            inst.SetPaused(true);
            if (!m_CachedFrames.IsEmpty())
                m_SelectedFrameIndex = TECast<int32>(m_CachedFrames.Num() - 1);
        }
    }

    TimeGUI::SameLine(0, 6.0f);
    if (TimeGUI::Button("Jump to Spike") && !m_CachedFrames.IsEmpty())
    {
        size_t worstIdx = 0;
        float32 worstMs = -1.0f;
        for (size_t i = 0; i < m_CachedFrames.Num(); ++i)
        {
            if (m_CachedFrames[i].Counters.FrameTimeMs > worstMs)
            {
                worstMs = m_CachedFrames[i].Counters.FrameTimeMs;
                worstIdx = i;
            }
        }
        inst.SetPaused(true);
        m_SelectedFrameIndex = TECast<int32>(worstIdx);
        m_LastActionMessage = "Selected spike frame #" + TEString::FromUInt64(m_CachedFrames[worstIdx].FrameIndex) +
                              " (" + TEString::FromFloat(worstMs, 2) + " ms)";
    }

    TimeGUI::SameLine(0, 6.0f);
    if (TimeGUI::Button("<") && !m_CachedFrames.IsEmpty())
    {
        inst.SetPaused(true);
        if (m_SelectedFrameIndex < 0)
            m_SelectedFrameIndex = TECast<int32>(m_CachedFrames.Num() - 1);
        else if (m_SelectedFrameIndex > 0)
            m_SelectedFrameIndex--;
    }
    TimeGUI::SameLine(0, 2.0f);
    if (TimeGUI::Button(">") && !m_CachedFrames.IsEmpty())
    {
        inst.SetPaused(true);
        if (m_SelectedFrameIndex < 0)
            m_SelectedFrameIndex = TECast<int32>(m_CachedFrames.Num() - 1);
        else if (m_SelectedFrameIndex + 1 < TECast<int32>(m_CachedFrames.Num()))
            m_SelectedFrameIndex++;
    }

    TimeGUI::SameLine(0, 6.0f);
    if (TimeGUI::Button("Clear"))
    {
        inst.ClearHistory();
        m_SelectedFrameIndex = -1;
        m_LastActionMessage = "Cleared history.";
    }

    TimeGUI::SameLine(0, 14.0f);
    TEVector4 fpsCol = GetColorForValue(stats.AvgMs, 16.67f, 33.33f);
    TimeGUI::TextColored(fpsCol, "%.1f FPS (%.2f ms)", stats.AvgFps, stats.AvgMs);
    TimeGUI::SameLine(0, 8.0f);
    if (inst.IsGpuProfilingAvailable() && !m_CachedFrames.IsEmpty())
    {
        float32 latestGpu = m_CachedFrames[m_CachedFrames.Num() - 1].Counters.GpuTimeMs;
        TimeGUI::TextDisabled("| GPU: %.2f ms | 1%% Low: %.1f FPS | P99: %.2f ms", latestGpu, stats.OnePctLowFps,
                              stats.P99Ms);
    }
    else
    {
        TimeGUI::TextDisabled("| 1%% Low: %.1f FPS | P99: %.2f ms", stats.OnePctLowFps, stats.P99Ms);
    }

    if (!m_LastActionMessage.IsEmpty())
    {
        TimeGUI::TextDisabled("%s", m_LastActionMessage.c_str());
    }
}

void ProfilingLayer::RenderFrameScrubber()
{
    if (m_CachedFrames.IsEmpty())
    {
        TimeGUI::TextDisabled("Waiting for profiled frames... (TE_PROFILE_FRAME_BEGIN/END)");
        return;
    }

    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    float32 availW = TimeGUI::GetContentRegionAvail().x;
    if (availW < 60.0f)
        availW = 60.0f;
    const float32 height = 74.0f;

    TimeGUI::InvisibleButton("##FrameScrubberCanvas", TEVector2(availW, height));
    bool hovered = TimeGUI::IsItemHovered();
    TEVector2 mouse = TimeGUI::GetMousePos();

    TimeGUI::TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();
    drawList.AddRectFilled(pos, TEVector2(pos.x + availW, pos.y + height), TIMEGUI_COL32(16, 18, 22, 255), 4.0f);

    // Determine Y scale (at least 33.3ms, auto-expand if spikes exist)
    float32 maxMs = 33.33f;
    for (size_t i = 0; i < m_CachedFrames.Num(); ++i)
    {
        if (m_CachedFrames[i].Counters.FrameTimeMs > maxMs)
            maxMs = m_CachedFrames[i].Counters.FrameTimeMs;
    }
    if (maxMs > 100.0f)
        maxMs = 100.0f;

    const size_t count = m_CachedFrames.Num();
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

    for (size_t i = 0; i < count; ++i)
    {
        const ProfileFrameSnapshot &f = m_CachedFrames[i];
        float32 x0 = pos.x + TECast<float32>(i) * barW;
        float32 x1 = x0 + (barW > 1.5f ? (barW - 1.0f) : barW);
        float32 totalMs = ClampF(f.Counters.FrameTimeMs, 0.0f, maxMs);
        float32 totalH = (totalMs / maxMs) * (height - 4.0f);

        float32 yCursor = pos.y + height - 2.0f;
        auto drawSlice = [&](float32 sliceMs, uint32_t col)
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
            drawSlice(f.Counters.GameTimeMs, TIMEGUI_COL32(60, 195, 92, 220));
            drawSlice(f.Counters.PhysicsTimeMs, TIMEGUI_COL32(240, 120, 56, 220));
            drawSlice(f.Counters.RenderTimeMs, TIMEGUI_COL32(50, 142, 245, 220));
            drawSlice(f.Counters.UITimeMs, TIMEGUI_COL32(245, 200, 48, 220));
            if (totalMs > accounted)
                drawSlice(totalMs - accounted, TIMEGUI_COL32(100, 115, 138, 180));
        }
        else
        {
            uint32_t barCol = (totalMs > 16.67f) ? TIMEGUI_COL32(235, 85, 65, 220) : TIMEGUI_COL32(75, 175, 110, 220);
            drawList.AddRectFilled(TEVector2(x0, pos.y + height - 2.0f - totalH), TEVector2(x1, pos.y + height - 2.0f),
                                   barCol);
        }

        // Marker indicator tick at top
        if (!f.Markers.IsEmpty())
        {
            drawList.AddLine(TEVector2((x0 + x1) * 0.5f, pos.y + 2.0f), TEVector2((x0 + x1) * 0.5f, pos.y + 12.0f),
                             TIMEGUI_COL32(60, 235, 255, 255), 2.0f);
        }

        // Selection highlight
        if (TECast<int32>(i) == activeIdx)
        {
            drawList.AddRect(TEVector2(x0, pos.y + 1.0f), TEVector2(x1 + 1.0f, pos.y + height - 1.0f),
                             TIMEGUI_COL32(255, 255, 255, 240));
        }
    }

    // Budget target lines (16.67 ms = 60 FPS, 8.33 ms = 120 FPS)
    auto drawBudgetLine = [&](float32 targetMs, uint32_t col, const char *label)
    {
        if (targetMs > maxMs)
            return;
        float32 y = pos.y + height - 2.0f - (targetMs / maxMs) * (height - 4.0f);
        drawList.AddLine(TEVector2(pos.x, y), TEVector2(pos.x + availW, y), col, 1.0f);
        drawList.AddText(TEVector2(pos.x + availW - 76.0f, y - 13.0f), col, label);
    };
    drawBudgetLine(16.67f, TIMEGUI_COL32(255, 110, 90, 175), "16.6ms (60)");
    drawBudgetLine(8.33f, TIMEGUI_COL32(100, 225, 140, 150), "8.3ms (120)");

    drawList.AddRect(pos, TEVector2(pos.x + availW, pos.y + height), TIMEGUI_COL32(62, 68, 82, 220), 4.0f);

    if (hoveredIdx >= 0)
    {
        const ProfileFrameSnapshot &hf = m_CachedFrames[TECast<size_t>(hoveredIdx)];
        TEString tip = "Frame #" + TEString::FromUInt64(hf.FrameIndex) + " | " +
                       TEString::FromFloat(hf.Counters.FrameTimeMs, 2) + " ms (" +
                       TEString::FromFloat(hf.Counters.Fps, 1) + " FPS)\n" +
                       "Game: " + TEString::FromFloat(hf.Counters.GameTimeMs, 2) + " ms | " +
                       "Render: " + TEString::FromFloat(hf.Counters.RenderTimeMs, 2) + " ms | " +
                       "Physics: " + TEString::FromFloat(hf.Counters.PhysicsTimeMs, 2) + " ms | " +
                       "UI: " + TEString::FromFloat(hf.Counters.UITimeMs, 2) + " ms\n" +
                       "Events: " + TEString::FromUInt64(TECast<uint64>(hf.Events.Num())) +
                       " | Click to inspect frame";
        if (!hf.Markers.IsEmpty())
            tip += "\nMarker: " + hf.Markers[0].Label;
        TimeGUI::SetTooltip(tip);

        if (TimeGUI::IsMouseClicked(0, false))
        {
            Instrumentor::Get().SetPaused(true);
            m_SelectedFrameIndex = hoveredIdx;
        }
    }
}

void ProfilingLayer::RenderCpuProfilerTab(const ProfileFrameSnapshot *selectedFrame)
{
    if (!selectedFrame)
    {
        TimeGUI::TextDisabled("No frame selected.");
        return;
    }

    // View mode switcher + filter controls
    auto modeBtn = [&](const char *label, ECpuViewMode mode)
    {
        bool active = (m_CpuViewMode == mode);
        if (active)
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.20f, 0.44f, 0.72f, 1.0f));
        if (TimeGUI::Button(label))
            m_CpuViewMode = mode;
        if (active)
            TimeGUI::PopStyleColor(1);
    };

    modeBtn("Split", ECpuViewMode::Split);
    TimeGUI::SameLine(0, 4.0f);
    modeBtn("Flame Graph", ECpuViewMode::FlameGraph);
    TimeGUI::SameLine(0, 4.0f);
    modeBtn("Call Tree", ECpuViewMode::CallTree);
    TimeGUI::SameLine(0, 4.0f);
    modeBtn("Hotspots", ECpuViewMode::Hotspots);

    TimeGUI::SameLine(0, 12.0f);
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::InputTextWithHint("##ScopeSearch", "Filter scopes...", m_ScopeSearchFilter);

    TimeGUI::SameLine(0, 10.0f);
    TimeGUI::SetNextItemWidth(110.0f);
    TimeGUI::SliderFloat("Zoom", &m_FlameZoom, 1.0f, 10.0f, "%.1fx");

    TimeGUI::SameLine(0, 10.0f);
    TimeGUI::TextDisabled("Frame #%llu (%zu events)", TECast<unsigned long long>(selectedFrame->FrameIndex),
                          selectedFrame->Events.Num());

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
        TimeGUI::TextDisabled("No CPU/GPU scope events recorded in Frame #%llu. Use TE_PROFILE_SCOPE / TE_GPU_PROFILE_SCOPE.",
                              TECast<unsigned long long>(frame.FrameIndex));
        return;
    }

    // Collect distinct threads and compute frame time bounds
    TEArray<uint32> threadIds;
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

        bool found = false;
        for (size_t t = 0; t < threadIds.Num(); ++t)
        {
            if (threadIds[t] == ev.ThreadId)
            {
                found = true;
                break;
            }
        }
        if (!found)
            threadIds.Add(ev.ThreadId);
    }

    int64 spanUs = maxTs - minTs;
    if (spanUs <= 0)
        spanUs = 1;

    TimeGUI::BeginChild("##FlameGraphScroll", TEVector2(0.0f, height), true,
                        TimeGUIWindowFlags_HorizontalScrollbar);

    float32 baseW = TimeGUI::GetContentRegionAvail().x;
    if (baseW < 200.0f)
        baseW = 200.0f;
    float32 canvasW = baseW * m_FlameZoom;
    const float32 rowH = 19.0f;
    const float32 laneHeaderH = 20.0f;
    const float32 lanePad = 6.0f;

    // Compute GPU lane depth if GPU scopes are present
    const bool hasGpuLane = !frame.GpuScopes.IsEmpty();
    uint16 gpuMaxDepth = 0;
    int64 gpuSpanUs = TECast<int64>(frame.Counters.GpuTimeMs * 1000.0f);
    if (hasGpuLane)
    {
        for (size_t g = 0; g < frame.GpuScopes.Num(); ++g)
        {
            if (frame.GpuScopes[g].Depth > gpuMaxDepth)
                gpuMaxDepth = frame.GpuScopes[g].Depth;
            int64 endUs = frame.GpuScopes[g].StartUs + TECast<int64>(frame.GpuScopes[g].DurationMs * 1000.0f);
            if (endUs > gpuSpanUs)
                gpuSpanUs = endUs;
        }
        if (gpuSpanUs <= 0)
            gpuSpanUs = spanUs;
    }

    // Compute total required canvas height
    float32 totalH = 8.0f;
    if (hasGpuLane)
        totalH += laneHeaderH + TECast<float32>(gpuMaxDepth + 1) * (rowH + 2.0f) + lanePad;

    TEArray<uint16> laneMaxDepth;
    laneMaxDepth.Reserve(threadIds.Num());
    for (size_t t = 0; t < threadIds.Num(); ++t)
    {
        uint16 maxD = 0;
        for (size_t i = 0; i < frame.Events.Num(); ++i)
        {
            if (frame.Events[i].ThreadId == threadIds[t] && frame.Events[i].Depth > maxD)
                maxD = frame.Events[i].Depth;
        }
        laneMaxDepth.Add(maxD);
        totalH += laneHeaderH + TECast<float32>(maxD + 1) * (rowH + 2.0f) + lanePad;
    }

    TEVector2 origin = TimeGUI::GetCursorScreenPos();
    TimeGUI::InvisibleButton("##FlameCanvas", TEVector2(canvasW, totalH));
    bool canvasHovered = TimeGUI::IsItemHovered();
    TEVector2 mouse = TimeGUI::GetMousePos();
    TimeGUI::TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();

    drawList.AddRectFilled(origin, TEVector2(origin.x + canvasW, origin.y + totalH), TIMEGUI_COL32(15, 17, 21, 255));

    float32 yCursor = origin.y + 4.0f;
    const ProfileEvent *hoveredEv = nullptr;
    const ProfileGpuScope *hoveredGpu = nullptr;
    TEString hoveredThreadName;

    // Dedicated GPU Hardware Timeline Lane
    if (hasGpuLane)
    {
        TEString gpuHeader = "GPU Hardware Timestamps (" + TEString::FromFloat(frame.Counters.GpuTimeMs, 2) + " ms)";
        drawList.AddRectFilled(TEVector2(origin.x, yCursor), TEVector2(origin.x + canvasW, yCursor + laneHeaderH),
                               TIMEGUI_COL32(18, 44, 54, 255));
        drawList.AddText(TEVector2(origin.x + 6.0f, yCursor + 3.0f), TIMEGUI_COL32(110, 235, 245, 255), gpuHeader);
        yCursor += laneHeaderH + 2.0f;

        int64 gpuScaleUs = (gpuSpanUs > spanUs) ? gpuSpanUs : spanUs;
        if (gpuScaleUs <= 0)
            gpuScaleUs = 1;

        for (size_t g = 0; g < frame.GpuScopes.Num(); ++g)
        {
            const ProfileGpuScope &gs = frame.GpuScopes[g];
            if (!m_ScopeSearchFilter.IsEmpty())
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

            uint32_t fillCol = (gs.Depth == 0) ? TIMEGUI_COL32(34, 196, 214, 230) : TIMEGUI_COL32(58, 168, 224, 225);
            drawList.AddRectFilled(TEVector2(x0, y0), TEVector2(x0 + w, y1), fillCol, 2.0f);
            drawList.AddRect(TEVector2(x0, y0), TEVector2(x0 + w, y1), TIMEGUI_COL32(10, 24, 30, 220), 2.0f);

            if (w >= 46.0f && gs.Name)
            {
                TEString label = TEString(gs.Name);
                size_t maxChars = TECast<size_t>((w - 8.0f) / 7.0f);
                if (maxChars > 3 && label.Length() > maxChars)
                    label = label.Substr(0, maxChars - 2) + "..";
                drawList.AddText(TEVector2(x0 + 4.0f, y0 + 2.0f), TIMEGUI_COL32(12, 16, 20, 255), label);
            }

            if (canvasHovered && mouse.x >= x0 && mouse.x <= x0 + w && mouse.y >= y0 && mouse.y <= y1)
                hoveredGpu = &gs;
        }

        yCursor += TECast<float32>(gpuMaxDepth + 1) * (rowH + 2.0f) + lanePad;
    }

    for (size_t t = 0; t < threadIds.Num(); ++t)
    {
        uint32 tid = threadIds[t];
        const TEString *foundName = m_CachedThreadNames.Find(tid);
        TEString threadLabel =
            (foundName && !foundName->IsEmpty()) ? *foundName : ("Thread " + TEString::FromUInt64(TECast<uint64>(tid)));

        // Thread lane header
        drawList.AddRectFilled(TEVector2(origin.x, yCursor), TEVector2(origin.x + canvasW, yCursor + laneHeaderH),
                               TIMEGUI_COL32(28, 33, 42, 255));
        drawList.AddText(TEVector2(origin.x + 6.0f, yCursor + 3.0f), TIMEGUI_COL32(215, 224, 240, 255), threadLabel);
        yCursor += laneHeaderH + 2.0f;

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

            float32 normStart = TECast<float32>(ev.StartUs - minTs) / TECast<float32>(spanUs);
            float32 normDur = TECast<float32>(ev.DurationUs) / TECast<float32>(spanUs);
            float32 x0 = origin.x + normStart * canvasW;
            float32 w = normDur * canvasW;
            if (w < 2.0f)
                w = 2.0f;
            float32 y0 = yCursor + TECast<float32>(ev.Depth) * (rowH + 2.0f);
            float32 y1 = y0 + rowH;

            uint32_t fillCol = GetCategoryColorU32(ev.Category, 225);
            drawList.AddRectFilled(TEVector2(x0, y0), TEVector2(x0 + w, y1), fillCol, 2.0f);
            drawList.AddRect(TEVector2(x0, y0), TEVector2(x0 + w, y1), TIMEGUI_COL32(12, 14, 18, 200), 2.0f);

            if (w >= 46.0f && ev.Name)
            {
                TEString label = TEString(ev.Name);
                size_t maxChars = TECast<size_t>((w - 8.0f) / 7.0f);
                if (maxChars > 3 && label.Length() > maxChars)
                    label = label.Substr(0, maxChars - 2) + "..";
                drawList.AddText(TEVector2(x0 + 4.0f, y0 + 2.0f), TIMEGUI_COL32(15, 16, 20, 255), label);
            }

            if (canvasHovered && mouse.x >= x0 && mouse.x <= x0 + w && mouse.y >= y0 && mouse.y <= y1)
            {
                hoveredEv = &ev;
                hoveredThreadName = threadLabel;
            }
        }

        yCursor += TECast<float32>(laneMaxDepth[t] + 1) * (rowH + 2.0f) + lanePad;
    }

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

    TimeGUI::EndChild();
}

void ProfilingLayer::RenderCallTreeTable(const ProfileFrameSnapshot &frame)
{
    if (frame.Events.IsEmpty())
    {
        TimeGUI::TextDisabled("No CPU scope events in selected frame.");
        return;
    }

    float32 frameMs = frame.Counters.FrameTimeMs > 0.001f ? frame.Counters.FrameTimeMs : 1.0f;

    if (TimeGUI::BeginTable("CpuCallTreeTable", 5, 1))
    {
        TimeGUI::TableSetupColumn("Thread / Scope");
        TimeGUI::TableSetupColumn("Category");
        TimeGUI::TableSetupColumn("Inclusive (ms)");
        TimeGUI::TableSetupColumn("Self (ms)");
        TimeGUI::TableSetupColumn("% Frame");
        TimeGUI::TableHeadersRow();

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

        for (size_t t = 0; t < threadIds.Num(); ++t)
        {
            uint32 tid = threadIds[t];
            const TEString *foundName = m_CachedThreadNames.Find(tid);
            TEString tName =
                (foundName && !foundName->IsEmpty()) ? *foundName : ("Thread " + TEString::FromUInt64(TECast<uint64>(tid)));

            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            bool open = TimeGUI::TreeNodeEx(tName.c_str(), TimeGUITreeNodeFlags_DefaultOpen);
            TimeGUI::TableNextColumn();
            TimeGUI::TextDisabled("Thread");
            TimeGUI::TableNextColumn();
            TimeGUI::TextDisabled("-");
            TimeGUI::TableNextColumn();
            TimeGUI::TextDisabled("-");
            TimeGUI::TableNextColumn();
            TimeGUI::TextDisabled("-");

            if (open)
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

                    // Compute direct child time on same thread for Self ms
                    int64 childUs = 0;
                    int64 evEnd = ev.StartUs + ev.DurationUs;
                    for (size_t j = 0; j < frame.Events.Num(); ++j)
                    {
                        const ProfileEvent &c = frame.Events[j];
                        if (c.ThreadId == tid && c.Depth == ev.Depth + 1 && c.StartUs >= ev.StartUs &&
                            c.StartUs + c.DurationUs <= evEnd)
                        {
                            childUs += c.DurationUs;
                        }
                    }
                    int64 selfUs = ev.DurationUs > childUs ? (ev.DurationUs - childUs) : 0;

                    float32 incMs = TECast<float32>(ev.DurationUs) / 1000.0f;
                    float32 selfMs = TECast<float32>(selfUs) / 1000.0f;
                    float32 pct = (incMs / frameMs) * 100.0f;

                    TEString indent;
                    for (uint16 d = 0; d < ev.Depth; ++d)
                        indent += "  ";

                    TimeGUI::TableNextRow();
                    TimeGUI::TableNextColumn();
                    TimeGUI::Text("%s%s", indent.c_str(), ev.Name ? ev.Name : "Unnamed");
                    TimeGUI::TableNextColumn();
                    TimeGUI::TextColored(GetCategoryColorVec4(ev.Category), "%s",
                                         ev.Category ? ev.Category : "General");
                    TimeGUI::TableNextColumn();
                    TimeGUI::Text("%.3f", incMs);
                    TimeGUI::TableNextColumn();
                    TimeGUI::Text("%.3f", selfMs);
                    TimeGUI::TableNextColumn();
                    TimeGUI::Text("%.1f%%", pct);
                }
                TimeGUI::TreePop();
            }
        }
        TimeGUI::EndTable();
    }
}

void ProfilingLayer::RenderHotspotsTable(const ProfileFrameSnapshot &frame)
{
    if (frame.Events.IsEmpty())
    {
        TimeGUI::TextDisabled("No CPU scope events in selected frame.");
        return;
    }

    if (TimeGUI::Button(m_SortHotspotsBySelf ? "Sort: Self Time (desc)" : "Sort: Inclusive Time (desc)"))
        m_SortHotspotsBySelf = !m_SortHotspotsBySelf;

    struct HotspotRow
    {
        TEString Name;
        TEString Category;
        int64 InclusiveUs = 0;
        int64 SelfUs = 0;
        uint32 Calls = 0;
    };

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

        int64 childUs = 0;
        int64 evEnd = ev.StartUs + ev.DurationUs;
        for (size_t j = 0; j < frame.Events.Num(); ++j)
        {
            const ProfileEvent &c = frame.Events[j];
            if (c.ThreadId == ev.ThreadId && c.Depth == ev.Depth + 1 && c.StartUs >= ev.StartUs &&
                c.StartUs + c.DurationUs <= evEnd)
            {
                childUs += c.DurationUs;
            }
        }
        int64 selfUs = ev.DurationUs > childUs ? (ev.DurationUs - childUs) : 0;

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

    TEArray<HotspotRow> rows;
    for (const auto &pair : map)
        rows.Add(pair.second);

    for (size_t i = 1; i < rows.Num(); ++i)
    {
        HotspotRow key = rows[i];
        int64 keyVal = m_SortHotspotsBySelf ? key.SelfUs : key.InclusiveUs;
        size_t j = i;
        while (j > 0 && ((m_SortHotspotsBySelf ? rows[j - 1].SelfUs : rows[j - 1].InclusiveUs) < keyVal))
        {
            rows[j] = rows[j - 1];
            --j;
        }
        rows[j] = key;
    }

    float32 frameMs = frame.Counters.FrameTimeMs > 0.001f ? frame.Counters.FrameTimeMs : 1.0f;

    if (TimeGUI::BeginTable("CpuHotspotsTable", 6, 1))
    {
        TimeGUI::TableSetupColumn("Scope");
        TimeGUI::TableSetupColumn("Category");
        TimeGUI::TableSetupColumn("Inclusive (ms)");
        TimeGUI::TableSetupColumn("Self (ms)");
        TimeGUI::TableSetupColumn("% Frame");
        TimeGUI::TableSetupColumn("Calls");
        TimeGUI::TableHeadersRow();

        for (size_t i = 0; i < rows.Num(); ++i)
        {
            const HotspotRow &r = rows[i];
            float32 incMs = TECast<float32>(r.InclusiveUs) / 1000.0f;
            float32 selfMs = TECast<float32>(r.SelfUs) / 1000.0f;
            float32 pct = (incMs / frameMs) * 100.0f;

            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", r.Name.c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::TextColored(GetCategoryColorVec4(r.Category.c_str()), "%s", r.Category.c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%.3f", incMs);
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%.3f", selfMs);
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%.1f%%", pct);
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%u", r.Calls);
        }
        TimeGUI::EndTable();
    }
}

void ProfilingLayer::RenderSystemInfo(const FrameStatsSummary &stats, const ProfileFrameSnapshot *selectedFrame)
{
    const float32 gameMs = selectedFrame ? selectedFrame->Counters.GameTimeMs : m_CurrentMetrics.gameTime;
    const float32 renderMs = selectedFrame ? selectedFrame->Counters.RenderTimeMs : m_CurrentMetrics.renderTime;
    const float32 physicsMs = selectedFrame ? selectedFrame->Counters.PhysicsTimeMs : m_CurrentMetrics.physicsTime;
    const float32 uiMs = selectedFrame ? selectedFrame->Counters.UITimeMs : m_CurrentMetrics.uiTime;

    TimeGUI::Text("FPS: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%.1f", stats.AvgFps);
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(1%% Low: %.1f)", stats.OnePctLowFps);

    TimeGUI::Text("Frame Time: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(GetColorForValue(stats.AvgMs, 16.67f, 33.33f), "%.2f ms", stats.AvgMs);
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Min: %.2f | Max: %.2f | P95: %.2f | P99: %.2f)", stats.MinMs, stats.MaxMs, stats.P95Ms,
                         stats.P99Ms);

    TimeGUI::Separator();

    TimeGUI::Text("CPU Usage: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(GetColorForValue(m_CurrentMetrics.cpuUsage, 70.0f, 90.0f), "%.1f%%", m_CurrentMetrics.cpuUsage);
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%.1f%% avg)", GetAverageCPUUsage());

    TimeGUI::Text("System RAM: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(GetColorForValue(m_CurrentMetrics.ramUsage, 70.0f, 90.0f), "%.1f%%", m_CurrentMetrics.ramUsage);

    TimeGUI::Separator();

    float32 sumTime = gameMs + renderMs + physicsMs + uiMs;
    float32 gamePct = sumTime > 0.001f ? gameMs / sumTime : 0.0f;
    float32 renderPct = sumTime > 0.001f ? renderMs / sumTime : 0.0f;
    float32 physicsPct = sumTime > 0.001f ? physicsMs / sumTime : 0.0f;
    float32 uiPct = sumTime > 0.001f ? uiMs / sumTime : 0.0f;

    TimeGUI::Text("Frame Timing Breakdown");
    TEVector2 barPos = TimeGUI::GetCursorScreenPos();
    float32 width = TimeGUI::GetContentRegionAvail().x;
    const float32 height = 22.0f;
    TimeGUI::TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();

    drawList.AddRectFilled(barPos, TEVector2(barPos.x + width, barPos.y + height), TIMEGUI_COL32(30, 30, 30, 255));
    float32 cx = barPos.x;
    if (sumTime > 0.001f)
    {
        auto seg = [&](float32 pct, uint32_t col)
        {
            float32 w = width * pct;
            if (w > 0.0f)
            {
                drawList.AddRectFilled(TEVector2(cx, barPos.y), TEVector2(cx + w, barPos.y + height), col);
                cx += w;
            }
        };
        seg(gamePct, TIMEGUI_COL32(50, 205, 50, 255));
        seg(renderPct, TIMEGUI_COL32(30, 144, 255, 255));
        seg(physicsPct, TIMEGUI_COL32(255, 127, 80, 255));
        seg(uiPct, TIMEGUI_COL32(255, 215, 0, 255));
    }
    drawList.AddRect(barPos, TEVector2(barPos.x + width, barPos.y + height), TIMEGUI_COL32(100, 100, 100, 255));
    TimeGUI::SetCursorScreenPos(TEVector2(barPos.x, barPos.y + height + 8.0f));

    TimeGUI::TextColored(TEVector4(0.2f, 0.8f, 0.2f, 1.0f), "Game Update:  ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", gameMs, gamePct * 100.0f);

    TimeGUI::TextColored(TEVector4(0.12f, 0.56f, 1.0f, 1.0f), "Render Flush: ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", renderMs, renderPct * 100.0f);

    TimeGUI::TextColored(TEVector4(1.0f, 0.5f, 0.31f, 1.0f), "Physics Step: ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", physicsMs, physicsPct * 100.0f);

    TimeGUI::TextColored(TEVector4(1.0f, 0.84f, 0.0f, 1.0f), "UI Render:    ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", uiMs, uiPct * 100.0f);

    if (Instrumentor::Get().IsGpuProfilingAvailable())
    {
        const float32 gpuMs = selectedFrame ? selectedFrame->Counters.GpuTimeMs : 0.0f;
        TimeGUI::TextColored(TEVector4(0.18f, 0.84f, 0.92f, 1.0f), "GPU Hardware: ");
        TimeGUI::SameLine();
        TimeGUI::Text("%.2f ms", gpuMs);
    }

    TimeGUI::Separator();
    if (m_ShowSystemInfo)
    {
        TimeGUI::Text("CPU: %s (%u cores)", m_CPUName.c_str(), m_CPUCores);
        TimeGUI::Text("GPU: %s", m_GPUName.c_str());
        TimeGUI::Text("RAM: %s", FormatBytes(TECast<uint64_t>(m_RAMTotal) * 1024ull * 1024ull).c_str());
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

    TimeGUI::Text("GPU Hardware Frame Time: ");
    TimeGUI::SameLine();
    if (gpuAvailable)
    {
        TimeGUI::TextColored(GetColorForValue(gpuMs, 12.0f, 16.67f), "%.2f ms", gpuMs);
        TimeGUI::SameLine(0, 12.0f);
        if (gpuMs > 0.5f && gpuMs >= cpuMs * 0.88f)
            TimeGUI::TextColored(TEVector4(1.0f, 0.55f, 0.22f, 1.0f), "[GPU Bound]");
        else if (cpuMs > 0.5f && cpuMs > gpuMs * 1.15f)
            TimeGUI::TextColored(TEVector4(0.32f, 0.68f, 1.0f, 1.0f), "[CPU Bound]");
        else
            TimeGUI::TextColored(TEVector4(0.28f, 0.86f, 0.45f, 1.0f), "[Balanced]");
    }
    else
    {
        TimeGUI::TextDisabled("Unavailable on current backend / headless context");
    }

    TimeGUI::Separator();

    TimeGUI::Text("Draw Calls: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%u", drawCalls);

    TimeGUI::Text("Triangles: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%u", triangles);

    TimeGUI::Text("Vertices: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%u", vertices);

    TimeGUI::Separator();

    TimeGUI::Text("Textures: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_CPUColor, "%u", textures);

    TimeGUI::Text("Shaders: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_CPUColor, "%u", shaders);

    if (selectedFrame && !selectedFrame->GpuScopes.IsEmpty())
    {
        TimeGUI::Separator();
        TimeGUI::Text("GPU Passes (Hardware Timestamps)");
        float32 denomMs = gpuMs > 0.001f ? gpuMs : 1.0f;
        if (TimeGUI::BeginTable("GpuPassesTable", 4, 1))
        {
            TimeGUI::TableSetupColumn("GPU Pass");
            TimeGUI::TableSetupColumn("Duration (ms)");
            TimeGUI::TableSetupColumn("% GPU Frame");
            TimeGUI::TableSetupColumn("Depth");
            TimeGUI::TableHeadersRow();

            for (size_t g = 0; g < selectedFrame->GpuScopes.Num(); ++g)
            {
                const ProfileGpuScope &gs = selectedFrame->GpuScopes[g];
                float32 pct = (gs.DurationMs / denomMs) * 100.0f;
                TimeGUI::TableNextRow();
                TimeGUI::TableNextColumn();
                TimeGUI::TextColored(TEVector4(0.22f, 0.85f, 0.94f, 1.0f), "%s", gs.Name ? gs.Name : "GpuPass");
                TimeGUI::TableNextColumn();
                TimeGUI::Text("%.3f", gs.DurationMs);
                TimeGUI::TableNextColumn();
                TimeGUI::Text("%.1f%%", pct);
                TimeGUI::TableNextColumn();
                TimeGUI::Text("%u", TECast<uint32>(gs.Depth));
            }
            TimeGUI::EndTable();
        }
    }

    TimeGUI::Separator();
    if (m_ShowGraphs)
    {
        if (gpuAvailable && !m_CachedFrames.IsEmpty())
        {
            TEArray<float> gpuHistory;
            gpuHistory.Reserve(m_CachedFrames.Num());
            for (size_t i = 0; i < m_CachedFrames.Num(); ++i)
                gpuHistory.Add(m_CachedFrames[i].Counters.GpuTimeMs);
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
        if (!m_StackHistory.IsEmpty())
            RenderGraph("Tracked Stack Frames (KB)", m_StackHistory, m_CPUColor, 0.0f, 64.0f);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Tagged Memory Allocations (TE_PROFILE_MEMORY)");
    TEArray<ProfileMemoryTag> memTags;
    Instrumentor::Get().GetMemoryTagsCopy(memTags);

    if (memTags.IsEmpty())
    {
        TimeGUI::TextDisabled("No TE_PROFILE_MEMORY tags recorded yet.");
    }
    else if (TimeGUI::BeginTable("TaggedMemoryTable", 4, 1))
    {
        TimeGUI::TableSetupColumn("Tag");
        TimeGUI::TableSetupColumn("Active");
        TimeGUI::TableSetupColumn("Peak");
        TimeGUI::TableSetupColumn("Allocs");
        TimeGUI::TableHeadersRow();

        for (size_t i = 0; i < memTags.Num(); ++i)
        {
            const ProfileMemoryTag &t = memTags[i];
            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", t.Tag.c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", FormatBytes(TECast<uint64_t>(t.ActiveBytes > 0 ? t.ActiveBytes : 0)).c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", FormatBytes(TECast<uint64_t>(t.PeakBytes > 0 ? t.PeakBytes : 0)).c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%u", t.AllocCount);
        }
        TimeGUI::EndTable();
    }

    TimeGUI::Separator();
    TimeGUI::Text("Process & Tracked Class Allocations");
    if (TimeGUI::BeginTable("ClassAllocationsTable", 3, 1))
    {
        TimeGUI::TableSetupColumn("Metric / Class");
        TimeGUI::TableSetupColumn("Count");
        TimeGUI::TableSetupColumn("Size");
        TimeGUI::TableHeadersRow();

        for (const auto &pair : m_ClassAllocations)
        {
            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", pair.first.c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%u", TECast<uint32_t>(pair.second.count));
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", FormatBytes(TECast<uint64_t>(pair.second.sizeBytes)).c_str());
        }
        TimeGUI::EndTable();
    }
}

void ProfilingLayer::RenderSubsystemsTab(const ProfileFrameSnapshot *selectedFrame)
{
    TimeGUI::Text("ECS & Scene");
    TimeGUI::Text("  Active Entities: %u", selectedFrame ? selectedFrame->Counters.ActiveEntities : 0u);

    TimeGUI::Separator();
    TimeGUI::Text("Timeline Markers (profile mark <label>)");
    bool anyMarkers = false;
    for (size_t i = 0; i < m_CachedFrames.Num(); ++i)
    {
        const ProfileFrameSnapshot &f = m_CachedFrames[i];
        for (size_t m = 0; m < f.Markers.Num(); ++m)
        {
            anyMarkers = true;
            TimeGUI::TextColored(TEVector4(0.25f, 0.90f, 1.0f, 1.0f), "  [Frame #%llu] %s",
                                 TECast<unsigned long long>(f.FrameIndex), f.Markers[m].Label.c_str());
        }
    }
    if (!anyMarkers)
        TimeGUI::TextDisabled("  No markers in ring buffer. Run 'profile mark <label>' in Terminal Shell.");

    TimeGUI::Separator();
    TimeGUI::Text("Network & Rollback Telemetry");
    NetworkTelemetrySummary net = Instrumentor::Get().GetNetworkSummaryCopy();
    TimeGUI::Text("  Total Bytes Sent     : %s", FormatBytes(TECast<uint64_t>(net.TotalBytesSent)).c_str());
    TimeGUI::Text("  Total Bytes Received : %s", FormatBytes(TECast<uint64_t>(net.TotalBytesReceived)).c_str());
    TimeGUI::Text("  Total Rollbacks      : %llu", TECast<unsigned long long>(net.TotalRollbacks));

    if (!net.RpcStats.IsEmpty() && TimeGUI::BeginTable("RpcTelemetryTable", 2, 1))
    {
        TimeGUI::TableSetupColumn("RPC Name");
        TimeGUI::TableSetupColumn("Payload Bytes");
        TimeGUI::TableHeadersRow();
        for (const auto &pair : net.RpcStats)
        {
            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", pair.first.c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", FormatBytes(TECast<uint64_t>(pair.second)).c_str());
        }
        TimeGUI::EndTable();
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

void ProfilingLayer::RenderGraph(const TEString &title, const TEArray<float> &data, const TEVector4 &color,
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

    TimeGUI::TextColored(color, "%s: ", title.c_str());
    TimeGUI::SameLine();
    TimeGUI::TextColored(TEColor(0.95f, 0.96f, 0.98f, 1.0f), "%.1f", currentVal);
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Avg: %.1f | Min: %.1f | Max: %.1f)", avgVal, minVal, maxVal);

    TEVector2 graphPos = TimeGUI::GetCursorScreenPos();
    TEVector2 graphSize = TEVector2(TimeGUI::GetContentRegionAvail().x, 56.0f);
    TimeGUI::TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();
    DrawLineGraph(drawList, graphPos, graphSize, data, color, minValue, maxValue, title);

    TimeGUI::SetCursorScreenPos(TEVector2(graphPos.x, graphPos.y + graphSize.y + 6.0f));
    TimeGUI::Spacing();
}

void ProfilingLayer::DrawLineGraph(TimeGUI::TimeGUIDrawList drawList, const TEVector2 &pos, const TEVector2 &size,
                                   const TEArray<float> &data, const TEVector4 &color, float minValue, float maxValue,
                                   const TEString &label)
{
    (void)label;
    if (data.IsEmpty())
        return;

    drawList.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), TIMEGUI_COL32(18, 20, 24, 255), 4.0f);

    for (int i = 0; i <= 4; i++)
    {
        float y = pos.y + (size.y * i / 4.0f);
        drawList.AddLine(TEVector2(pos.x, y), TEVector2(pos.x + size.x, y), TIMEGUI_COL32(40, 44, 52, 200));
    }

    if (data.Num() > 1)
    {
        float range = maxValue - minValue;
        if (range <= 0.0f)
            range = 1.0f;

        uint32_t fillCol = TIMEGUI_COL32(TECast<int>(color.x * 255), TECast<int>(color.y * 255),
                                         TECast<int>(color.z * 255), TECast<int>(color.w * 45));
        uint32_t lineCol = TIMEGUI_COL32(TECast<int>(color.x * 255), TECast<int>(color.y * 255),
                                         TECast<int>(color.z * 255), TECast<int>(color.w * 255));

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
            drawList.AddQuadFilled(p1, p2, p3, p4, fillCol);
            drawList.AddLine(p1, p2, lineCol, 2.0f);
        }
    }

    drawList.AddRect(pos, TEVector2(pos.x + size.x, pos.y + size.y), TIMEGUI_COL32(60, 66, 78, 200), 4.0f);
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

TEVector4 ProfilingLayer::GetColorForValue(float value, float warningThreshold, float criticalThreshold)
{
    if (value >= criticalThreshold)
        return m_CriticalColor;
    if (value >= warningThreshold)
        return m_WarningColor;
    return m_FPSColor;
}

TE_REGISTER_EDITOR_PANEL(ProfilingLayer);
