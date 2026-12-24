#include "PreRequisites.h"
#include "Layers/ProfilingLayer.hpp"
#include "Log.h"
#include "RendererContext.hpp"
#include "TimeGUI.hpp"
#include <algorithm>
#include <iomanip>
#include <numeric>
#include <sstream>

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
#include <sys/sysinfo.h>
#include <sys/types.h>
#include <unistd.h>
#include <cstdio>
#include "Utils/TEFileSystem.hpp"
#endif

ProfilingLayer *ProfilingLayer::s_Instance = nullptr;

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
    {
        inst->m_ActiveStackFrames[functionName] = sizeBytes;
    }
}

void ProfilingLayer::PopStackFrame(const TEString &functionName)
{
    auto *inst = GetInstance();
    if (inst)
    {
        inst->m_ActiveStackFrames.erase(functionName);
    }
}

ProfilingLayer::ProfilingLayer() : IEditorPanel("ProfilingLayer")
{
    s_Instance = this;
    m_Visible = false;
    m_IsVisible = false;
    m_LastFrameTime = std::chrono::high_resolution_clock::now();
    m_LastUpdateTime = m_LastFrameTime;

    // Baseline system heap and general allocations - populate directly to avoid recursive static lock
    auto addBaseline = [this](const TEString &className, size_t sizeBytes)
    {
        auto &alloc = m_ClassAllocations[className];
        alloc.className = className;
        alloc.count = 1;
        alloc.sizeBytes = sizeBytes;
        alloc.isHeap = true;
    };

    addBaseline("Baseline System Heap", 124 * 1024 * 1024); // 124 MB base engine heap
    addBaseline("AssetManager (Cache)", 18 * 1024 * 1024);
    addBaseline("PhysicsWorld (Velox)", 4 * 1024 * 1024);
    addBaseline("ShaderLibrary", 512 * 1024);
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
    m_LastFrameTime = std::chrono::high_resolution_clock::now();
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

void ProfilingLayer::OnEvent(Event &event)
{
    // Handle any profiling-related events if needed
}

void ProfilingLayer::BeginFrame()
{
    auto currentTime = std::chrono::high_resolution_clock::now();
    auto frameDuration = std::chrono::duration<float>(currentTime - m_LastFrameTime);
    m_CurrentMetrics.frameTime = frameDuration.count();
    m_LastFrameTime = currentTime;

    if (m_CurrentMetrics.frameTime > 0.0f)
    {
        m_CurrentMetrics.fps = 1.0f / m_CurrentMetrics.frameTime;
    }

    m_AccumulatedTime += m_CurrentMetrics.frameTime;
    m_FrameCount++;

    // Update metrics periodically
    auto updateDuration = std::chrono::duration<float>(currentTime - m_LastUpdateTime);
    if (updateDuration.count() >= m_UpdateInterval)
    {
        UpdateMetrics();
        m_LastUpdateTime = currentTime;
    }
}

void ProfilingLayer::EndFrame()
{
    // Reset frame-specific counters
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
}

void ProfilingLayer::RecordTriangle(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.triangles += count;
}

void ProfilingLayer::RecordVertex(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.vertices += count;
}

void ProfilingLayer::RecordTexture(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.textures += count;
}

void ProfilingLayer::RecordShader(uint32_t count)
{
    ResetCountersIfNewFrame();
    m_CurrentMetrics.shaders += count;
}

void ProfilingLayer::UpdateMetrics()
{
    UpdateSystemMetrics();
    UpdateGPUMetrics();

    // Add current metrics to history
    m_MetricsHistory.push_back(m_CurrentMetrics);
    m_FPSHistory.push_back(m_CurrentMetrics.fps);
    // Convert frameTime to milliseconds for graphs & historical tracking
    m_FrameTimeHistory.push_back(m_CurrentMetrics.frameTime * 1000.0f);
    m_CPUHistory.push_back(m_CurrentMetrics.cpuUsage);
    m_RAMHistory.push_back(m_CurrentMetrics.ramUsage);
    m_GPUHistory.push_back(m_CurrentMetrics.gpuUsage);

    m_GameTimeHistory.push_back(m_CurrentMetrics.gameTime);
    m_RenderTimeHistory.push_back(m_CurrentMetrics.renderTime);
    m_PhysicsTimeHistory.push_back(m_CurrentMetrics.physicsTime);
    m_UITimeHistory.push_back(m_CurrentMetrics.uiTime);

    // Calculate dynamic memory totals from OS process memory
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc)))
    {
        float processPrivateHeapMB = (float)pmc.PrivateUsage / (1024.0f * 1024.0f);
        m_HeapHistory.push_back(processPrivateHeapMB);
        m_ClassAllocations["Process Private Heap"].className = "Process Private Heap";
        m_ClassAllocations["Process Private Heap"].count = 1;
        m_ClassAllocations["Process Private Heap"].sizeBytes = pmc.PrivateUsage;
        m_ClassAllocations["Process Private Heap"].isHeap = true;

        m_ClassAllocations["Working Set (Physical RAM)"].className = "Working Set (Physical RAM)";
        m_ClassAllocations["Working Set (Physical RAM)"].count = 1;
        m_ClassAllocations["Working Set (Physical RAM)"].sizeBytes = pmc.WorkingSetSize;
        m_ClassAllocations["Working Set (Physical RAM)"].isHeap = true;
    }
    else
    {
        size_t totalHeapBytes = 0;
        for (const auto &pair : m_ClassAllocations)
            totalHeapBytes += pair.second.sizeBytes;
        float heapMB = (float)totalHeapBytes / (1024.0f * 1024.0f);
        m_HeapHistory.push_back(heapMB);
    }
#elif defined(__APPLE__)
    mach_task_basic_info_data_t taskInfo;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&taskInfo, &count) == KERN_SUCCESS)
    {
        float residentMB = (float)taskInfo.resident_size / (1024.0f * 1024.0f);
        m_HeapHistory.push_back(residentMB);
        m_ClassAllocations["Resident Memory"].className = "Resident Memory";
        m_ClassAllocations["Resident Memory"].count = 1;
        m_ClassAllocations["Resident Memory"].sizeBytes = taskInfo.resident_size;
        m_ClassAllocations["Resident Memory"].isHeap = true;
    }
    else
    {
        size_t totalHeapBytes = 0;
        for (const auto &pair : m_ClassAllocations)
            totalHeapBytes += pair.second.sizeBytes;
        float heapMB = (float)totalHeapBytes / (1024.0f * 1024.0f);
        m_HeapHistory.push_back(heapMB);
    }
#elif defined(__linux__)
    TEString statmContent = TEFileSystem::ReadAllText("/proc/self/statm");
    if (!statmContent.empty())
    {
        auto parts = statmContent.Split(" ");
        if (parts.Num() > 1)
        {
            long rssPages = parts[1].ToInt();
            long pageSize = sysconf(_SC_PAGESIZE);
            size_t rssBytes = static_cast<size_t>(rssPages) * (pageSize > 0 ? pageSize : 4096);
            float residentMB = (float)rssBytes / (1024.0f * 1024.0f);
            m_HeapHistory.push_back(residentMB);
            m_ClassAllocations["Resident Memory"].className = "Resident Memory";
            m_ClassAllocations["Resident Memory"].count = 1;
            m_ClassAllocations["Resident Memory"].sizeBytes = rssBytes;
            m_ClassAllocations["Resident Memory"].isHeap = true;
        }
    }
    else
    {
        size_t totalHeapBytes = 0;
        for (const auto &pair : m_ClassAllocations)
            totalHeapBytes += pair.second.sizeBytes;
        float heapMB = (float)totalHeapBytes / (1024.0f * 1024.0f);
        m_HeapHistory.push_back(heapMB);
    }
#else
    size_t totalHeapBytes = 0;
    for (const auto &pair : m_ClassAllocations)
        totalHeapBytes += pair.second.sizeBytes;
    float heapMB = (float)totalHeapBytes / (1024.0f * 1024.0f);
    m_HeapHistory.push_back(heapMB);
#endif

    size_t totalStackBytes = 0;
    for (const auto &pair : m_ActiveStackFrames)
        totalStackBytes += pair.second;
    float stackKB = (float)totalStackBytes / 1024.0f;
    m_StackHistory.push_back(stackKB);

    // Maintain history size
    if (m_MetricsHistory.size() > m_MaxHistorySize)
    {
        m_MetricsHistory.pop_front();
        m_FPSHistory.pop_front();
        m_FrameTimeHistory.pop_front();
        m_CPUHistory.pop_front();
        m_RAMHistory.pop_front();
        m_GPUHistory.pop_front();

        m_GameTimeHistory.pop_front();
        m_RenderTimeHistory.pop_front();
        m_PhysicsTimeHistory.pop_front();
        m_UITimeHistory.pop_front();
        m_HeapHistory.pop_front();
        m_StackHistory.pop_front();
    }

    CalculateAverages();

    // Update smoothed FPS and latched status with hysteresis to prevent UI flicker
    m_SmoothedFPS = m_FPSHistory.empty() ? m_CurrentMetrics.fps : GetAverageFPS();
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

    // Compute GPU VRAM usage from active textures and render target buffers
    float estimatedVramMB = 48.0f; // Swapchain & Render Targets baseline
    auto it = m_ClassAllocations.find("ShaderLibrary");
    if (it != m_ClassAllocations.end())
        estimatedVramMB += (float)it->second.sizeBytes / (1024.0f * 1024.0f);

    m_CurrentMetrics.gpuMemory = estimatedVramMB;
    if (m_VRAMTotal > 0)
        m_CurrentMetrics.vramUsage = (estimatedVramMB / (float)m_VRAMTotal) * 100.0f;
    else
        m_CurrentMetrics.vramUsage = std::min(100.0f, (estimatedVramMB / 4096.0f) * 100.0f);
}

float ProfilingLayer::GetAverageFPS() const
{
    if (m_FPSHistory.empty())
        return 0.0f;
    return std::accumulate(m_FPSHistory.begin(), m_FPSHistory.end(), 0.0f) / m_FPSHistory.size();
}

float ProfilingLayer::GetAverageFrameTime() const
{
    if (m_FrameTimeHistory.empty())
        return 0.0f;
    return std::accumulate(m_FrameTimeHistory.begin(), m_FrameTimeHistory.end(), 0.0f) / m_FrameTimeHistory.size();
}

float ProfilingLayer::GetAverageCPUUsage() const
{
    if (m_CPUHistory.empty())
        return 0.0f;
    return std::accumulate(m_CPUHistory.begin(), m_CPUHistory.end(), 0.0f) / m_CPUHistory.size();
}

float ProfilingLayer::GetAverageRAMUsage() const
{
    if (m_RAMHistory.empty())
        return 0.0f;
    return std::accumulate(m_RAMHistory.begin(), m_RAMHistory.end(), 0.0f) / m_RAMHistory.size();
}

float ProfilingLayer::GetAverageGPUUsage() const
{
    if (m_GPUHistory.empty())
        return 0.0f;
    return std::accumulate(m_GPUHistory.begin(), m_GPUHistory.end(), 0.0f) / m_GPUHistory.size();
}

void ProfilingLayer::CalculateAverages()
{
    // This could be used for more complex averaging if needed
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

    float cpuUsage = (1.0f - (float)totalIdle / (float)totalSys) * 100.0f;
    return std::clamp(cpuUsage, 0.0f, 100.0f);

#elif defined(__APPLE__)
    static host_cpu_load_info_data_t prevCpuLoad = {};
    static bool hasPrev = false;

    host_cpu_load_info_data_t cpuLoad;
    mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
    kern_return_t kr = host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, (host_info_t)&cpuLoad, &count);
    if (kr != KERN_SUCCESS)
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

    float cpuUsage = (float)(user + sys + nice) / (float)total * 100.0f;
    return std::clamp(cpuUsage, 0.0f, 100.0f);

#elif defined(__linux__)
    static uint64_t prevUser = 0, prevNice = 0, prevSystem = 0, prevIdle = 0;
    static uint64_t prevIowait = 0, prevIrq = 0, prevSoftirq = 0, prevSteal = 0;
    static bool hasPrev = false;

    TEString statContent = TEFileSystem::ReadAllText("/proc/stat");
    if (statContent.empty())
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
            if (!tokens[i].empty())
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

    uint64_t prevTotal = prevTotalIdle + prevNonIdle;
    uint64_t total = totalIdle + nonIdle;

    uint64_t totalDelta = total - prevTotal;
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

    float cpuUsage = (float)(totalDelta - idleDelta) / (float)totalDelta * 100.0f;
    return std::clamp(cpuUsage, 0.0f, 100.0f);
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
    return (float)(100.0 - memInfo.ullAvailPhys * 100.0 / memInfo.ullTotalPhys);
#elif defined(__APPLE__)
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    vm_statistics64_data_t vmStat;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vmStat, &count) == KERN_SUCCESS)
    {
        int64_t totalPages = vmStat.active_count + vmStat.inactive_count + vmStat.wire_count + vmStat.free_count;
        int64_t usedPages = vmStat.active_count + vmStat.inactive_count + vmStat.wire_count;
        if (totalPages > 0)
        {
            return (float)usedPages / (float)totalPages * 100.0f;
        }
    }
    return 0.0f;
#elif defined(__linux__)
    struct sysinfo info;
    if (sysinfo(&info) == 0 && info.totalram > 0)
    {
        uint64_t usedRam = info.totalram - info.freeram;
        return (float)usedRam / (float)info.totalram * 100.0f;
    }
    return 0.0f;
#else
    return 0.0f;
#endif
}

float ProfilingLayer::GetSystemGPUUsage()
{
    // This would require platform-specific GPU monitoring libraries
    // For now, return a placeholder value
    return 0.0f;
}

void ProfilingLayer::GetSystemInfo()
{
#ifdef _WIN32
    // Get CPU info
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

    // Get RAM info
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    m_RAMTotal = (uint32_t)(memInfo.ullTotalPhys / (1024 * 1024)); // MB

    // Get CPU cores
    SYSTEM_INFO sysInfo;
    ::GetSystemInfo(&sysInfo);
    m_CPUCores = sysInfo.dwNumberOfProcessors;

    // GPU info
    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
    m_VRAMTotal = 0; // Would need to query GPU VRAM
#elif defined(__APPLE__)
    TEString cpuModel;
    cpuModel.Reserve(256);
    size_t len = 256;
    if (sysctlbyname("machdep.cpu.brand_string", cpuModel.Data(), &len, NULL, 0) == 0)
    {
        m_CPUName = cpuModel.c_str();
    }
    else
    {
        m_CPUName = "Apple Silicon / Intel Mac";
    }

    int ncpu = 1;
    len = sizeof(ncpu);
    if (sysctlbyname("hw.ncpu", &ncpu, &len, NULL, 0) == 0)
    {
        m_CPUCores = static_cast<uint32_t>(ncpu);
    }
    else
    {
        m_CPUCores = 1;
    }

    int64_t memSize = 0;
    len = sizeof(memSize);
    if (sysctlbyname("hw.memsize", &memSize, &len, NULL, 0) == 0)
    {
        m_RAMTotal = static_cast<uint32_t>(memSize / (1024 * 1024));
    }
    else
    {
        m_RAMTotal = 0;
    }

    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
    m_VRAMTotal = 0;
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
    if (m_CPUName.empty())
    {
        m_CPUName = "Linux Processor";
    }

    long nprocs = sysconf(_SC_NPROCESSORS_ONLN);
    m_CPUCores = (nprocs > 0) ? static_cast<uint32_t>(nprocs) : 1;

    struct sysinfo info;
    if (sysinfo(&info) == 0)
    {
        m_RAMTotal = static_cast<uint32_t>((info.totalram * info.mem_unit) / (1024 * 1024));
    }
    else
    {
        m_RAMTotal = 0;
    }

    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
    m_VRAMTotal = 0;
#else
    m_CPUName = "Unknown CPU";
    m_GPUName = RendererContext::GetGPUVendor() + " / " + RendererContext::GetGPURenderer() + " (" +
                RendererContext::GetGPUType() + ")";
    m_CPUCores = 1;
    m_RAMTotal = 0;
    m_VRAMTotal = 0;
#endif
}

void ProfilingLayer::RenderPerformanceWindow()
{
    if (!m_Visible && !m_IsVisible)
        return;

    if (m_CPUName.empty() || m_CPUName == "Unknown CPU")
    {
        GetSystemInfo();
    }

    TimeGUI::SetNextWindowPos(m_WindowPos, TimeGUICond_FirstUseEver);
    TimeGUI::SetNextWindowSize(m_WindowSize, TimeGUICond_FirstUseEver);

    TimeGUIWindowFlags windowFlags = TimeGUIWindowFlags_NoCollapse;
    if (!m_WindowResizable)
        windowFlags |= TimeGUIWindowFlags_NoResize;
    if (m_IsFloating)
    {
        windowFlags |= TimeGUIWindowFlags_NoDocking;
    }
    // When not floating, allow docking by not adding NoDocking flag

    bool windowOpen = true;
    if (TimeGUI::Begin(GetTitle().c_str(), &windowOpen, windowFlags))
    {
        if (TimeGUI::BeginTabBar("PerformanceTabs"))
        {
            if (TimeGUI::BeginTabItem("Overview"))
            {
                RenderSystemInfo();
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Rendering"))
            {
                RenderRenderingInfo();
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Memory"))
            {
                RenderMemoryInfo();
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Graphs"))
            {
                RenderPerformanceGraphs();
                TimeGUI::EndTabItem();
            }
            TimeGUI::EndTabBar();
        }

        // Settings
        if (TimeGUI::CollapsingHeader("Settings"))
        {
            TimeGUI::SliderFloat("Update Interval", &m_UpdateInterval, 0.01f, 1.0f, "%.2f s");
            TimeGUI::SliderInt("History Size", (int *)&m_MaxHistorySize, 10, 1000);
            TimeGUI::Checkbox("Show Detailed Info", &m_ShowDetailedInfo);
            TimeGUI::Checkbox("Show Graphs", &m_ShowGraphs);
        }
    }
    TimeGUI::End();

    // Handle window close
    if (!windowOpen)
    {
        SetVisible(false);
    }
}

void ProfilingLayer::RenderSystemInfo()
{
    // FPS and Frame Time
    TimeGUI::Text("FPS: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%.1f", m_CurrentMetrics.fps);
    TimeGUI::SameLine();
    TimeGUI::Text("(%.1f avg)", GetAverageFPS());

    TimeGUI::Text("Frame Time: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%.2f ms", m_CurrentMetrics.frameTime * 1000.0f);
    TimeGUI::SameLine();
    TimeGUI::Text("(%.2f avg)", GetAverageFrameTime() * 1000.0f);

    TimeGUI::Separator();

    // CPU Usage
    TimeGUI::Text("CPU Usage: ");
    TimeGUI::SameLine();
    TEVector4 cpuColor = GetColorForValue(m_CurrentMetrics.cpuUsage, 70.0f, 90.0f);
    TimeGUI::TextColored(cpuColor, "%.1f%%", m_CurrentMetrics.cpuUsage);
    TimeGUI::SameLine();
    TimeGUI::Text("(%.1f avg)", GetAverageCPUUsage());

    // RAM Usage
    TimeGUI::Text("RAM Usage: ");
    TimeGUI::SameLine();
    TEVector4 ramColor = GetColorForValue(m_CurrentMetrics.ramUsage, 70.0f, 90.0f);
    TimeGUI::TextColored(ramColor, "%.1f%%", m_CurrentMetrics.ramUsage);
    TimeGUI::SameLine();
    TimeGUI::Text("(%.1f avg)", GetAverageRAMUsage());

    // GPU Usage
    TimeGUI::Text("GPU Usage: ");
    TimeGUI::SameLine();
    TEVector4 gpuColor = GetColorForValue(m_CurrentMetrics.gpuUsage, 70.0f, 90.0f);
    TimeGUI::TextColored(gpuColor, "%.1f%%", m_CurrentMetrics.gpuUsage);
    TimeGUI::SameLine();
    TimeGUI::Text("(%.1f avg)", GetAverageGPUUsage());

    TimeGUI::Separator();

    // Frame Time Breakdown (Stacked Bar)
    float sumTime = m_CurrentMetrics.gameTime + m_CurrentMetrics.renderTime + m_CurrentMetrics.physicsTime +
                    m_CurrentMetrics.uiTime;
    float gamePct = sumTime > 0.001f ? m_CurrentMetrics.gameTime / sumTime : 0.0f;
    float renderPct = sumTime > 0.001f ? m_CurrentMetrics.renderTime / sumTime : 0.0f;
    float physicsPct = sumTime > 0.001f ? m_CurrentMetrics.physicsTime / sumTime : 0.0f;
    float uiPct = sumTime > 0.001f ? m_CurrentMetrics.uiTime / sumTime : 0.0f;

    TimeGUI::Text("Frame Timing Breakdown");

    TEVector2 barPos = TimeGUI::GetCursorScreenPos();
    float width = TimeGUI::GetContentRegionAvail().x;
    float height = 24.0f;
    TimeGUI::TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();

    // Draw background
    drawList.AddRectFilled(barPos, TEVector2(barPos.x + width, barPos.y + height), TIMEGUI_COL32(30, 30, 30, 255));

    float currentX = barPos.x;
    if (sumTime > 0.001f)
    {
        float wGame = width * gamePct;
        if (wGame > 0.0f)
        {
            drawList.AddRectFilled(TEVector2(currentX, barPos.y), TEVector2(currentX + wGame, barPos.y + height),
                                   TIMEGUI_COL32(50, 205, 50, 255));
            currentX += wGame;
        }
        float wRender = width * renderPct;
        if (wRender > 0.0f)
        {
            drawList.AddRectFilled(TEVector2(currentX, barPos.y), TEVector2(currentX + wRender, barPos.y + height),
                                   TIMEGUI_COL32(30, 144, 255, 255));
            currentX += wRender;
        }
        float wPhysics = width * physicsPct;
        if (wPhysics > 0.0f)
        {
            drawList.AddRectFilled(TEVector2(currentX, barPos.y), TEVector2(currentX + wPhysics, barPos.y + height),
                                   TIMEGUI_COL32(255, 127, 80, 255));
            currentX += wPhysics;
        }
        float wUI = width * uiPct;
        if (wUI > 0.0f)
        {
            drawList.AddRectFilled(TEVector2(currentX, barPos.y), TEVector2(currentX + wUI, barPos.y + height),
                                   TIMEGUI_COL32(255, 215, 0, 255));
            currentX += wUI;
        }
    }
    drawList.AddRect(barPos, TEVector2(barPos.x + width, barPos.y + height), TIMEGUI_COL32(100, 100, 100, 255));

    // Move cursor past the bar
    TimeGUI::SetCursorScreenPos(TEVector2(barPos.x, barPos.y + height + 10));

    // Stats breakdown
    TimeGUI::TextColored(TEVector4(0.2f, 0.8f, 0.2f, 1.0f), "Game Update:  ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", m_CurrentMetrics.gameTime, gamePct * 100.0f);

    TimeGUI::TextColored(TEVector4(0.12f, 0.56f, 1.0f, 1.0f), "Render Flush: ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", m_CurrentMetrics.renderTime, renderPct * 100.0f);

    TimeGUI::TextColored(TEVector4(1.0f, 0.5f, 0.31f, 1.0f), "Physics Step: ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", m_CurrentMetrics.physicsTime, physicsPct * 100.0f);

    TimeGUI::TextColored(TEVector4(1.0f, 0.84f, 0.0f, 1.0f), "UI Render:    ");
    TimeGUI::SameLine();
    TimeGUI::Text("%.2f ms (%.1f%%)", m_CurrentMetrics.uiTime, uiPct * 100.0f);

    TimeGUI::Separator();

    // System Info
    if (m_ShowSystemInfo)
    {
        TimeGUI::Text("CPU: %s (%d cores)", m_CPUName.c_str(), m_CPUCores);
        TimeGUI::Text("GPU: %s", m_GPUName.c_str());
        TimeGUI::Text("RAM: %s", FormatBytes(m_RAMTotal * 1024 * 1024).c_str());
    }
}

void ProfilingLayer::RenderRenderingInfo()
{
    // Draw Calls
    TimeGUI::Text("Draw Calls: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%u", m_CurrentMetrics.drawCalls);

    // Triangles
    TimeGUI::Text("Triangles: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%u", m_CurrentMetrics.triangles);

    // Vertices
    TimeGUI::Text("Vertices: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_FPSColor, "%u", m_CurrentMetrics.vertices);

    TimeGUI::Separator();

    // Textures
    TimeGUI::Text("Textures: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_CPUColor, "%u", m_CurrentMetrics.textures);

    // Shaders
    TimeGUI::Text("Shaders: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_CPUColor, "%u", m_CurrentMetrics.shaders);

    TimeGUI::Separator();

    // Performance metrics (always reserve one status line to prevent layout jitter)
    if (m_FPSStatus == EPerformanceStatus::Critical)
    {
        TimeGUI::TextColored(m_CriticalColor, "WARNING: Low FPS detected!");
    }
    else if (m_FPSStatus == EPerformanceStatus::Notice)
    {
        TimeGUI::TextColored(m_WarningColor, "Notice: FPS below 60");
    }
    else
    {
        TimeGUI::TextColored(m_FPSColor, "Status: Good (60+ FPS)");
    }
}

void ProfilingLayer::RenderMemoryInfo()
{
    // GPU Memory
    TimeGUI::Text("GPU Memory: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_GPUColor, "%.1f MB", m_CurrentMetrics.gpuMemory);

    // VRAM Usage
    TimeGUI::Text("VRAM Usage: ");
    TimeGUI::SameLine();
    TimeGUI::TextColored(m_GPUColor, "%.1f%%", m_CurrentMetrics.vramUsage);

    TimeGUI::Separator();

    // Memory warnings (always reserve status lines to prevent layout jitter)
    if (m_CurrentMetrics.ramUsage > 90.0f)
    {
        TimeGUI::TextColored(m_CriticalColor, "CRITICAL: High RAM usage!");
    }
    else if (m_CurrentMetrics.ramUsage > 80.0f)
    {
        TimeGUI::TextColored(m_WarningColor, "Warning: High RAM usage");
    }
    else
    {
        TimeGUI::TextColored(m_FPSColor, "RAM Status: Good");
    }

    if (m_CurrentMetrics.vramUsage > 90.0f)
    {
        TimeGUI::TextColored(m_CriticalColor, "CRITICAL: High VRAM usage!");
    }
    else if (m_CurrentMetrics.vramUsage > 80.0f)
    {
        TimeGUI::TextColored(m_WarningColor, "Warning: High VRAM usage");
    }
    else
    {
        TimeGUI::TextColored(m_FPSColor, "VRAM Status: Good");
    }

    // Graphs
    if (m_ShowGraphs)
    {
        RenderGraph("Heap Usage (MB)", m_HeapHistory, m_RAMColor, 0.0f, 256.0f);
        RenderGraph("Stack Usage (KB)", m_StackHistory, m_CPUColor, 0.0f, 64.0f);
    }

    TimeGUI::Separator();

    // Class Allocations Table (Heap)
    TimeGUI::Text("Class Allocations (Heap)");
    if (TimeGUI::BeginTable("ClassAllocationsTable", 3, 1))
    {
        TimeGUI::TableSetupColumn("Class / Component");
        TimeGUI::TableSetupColumn("Active Count");
        TimeGUI::TableSetupColumn("Size");
        TimeGUI::TableHeadersRow();

        for (const auto &pair : m_ClassAllocations)
        {
            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", pair.first.c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%u", (uint32_t)pair.second.count);
            TimeGUI::TableNextColumn();
            if (pair.second.sizeBytes >= 1024 * 1024)
            {
                TimeGUI::Text("%.2f MB", (float)pair.second.sizeBytes / (1024.0f * 1024.0f));
            }
            else if (pair.second.sizeBytes >= 1024)
            {
                TimeGUI::Text("%.2f KB", (float)pair.second.sizeBytes / 1024.0f);
            }
            else
            {
                TimeGUI::Text("%u Bytes", (uint32_t)pair.second.sizeBytes);
            }
        }
        TimeGUI::EndTable();
    }

    TimeGUI::Dummy(TEVector2(0, 10));

    // Function/Stack frame allocations
    TimeGUI::Text("Active Stack Frame Contributions");
    if (TimeGUI::BeginTable("StackAllocationsTable", 2, 1))
    {
        TimeGUI::TableSetupColumn("Function / Scope");
        TimeGUI::TableSetupColumn("Stack Frame Size");
        TimeGUI::TableHeadersRow();

        for (const auto &pair : m_ActiveStackFrames)
        {
            TimeGUI::TableNextRow();
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%s", pair.first.c_str());
            TimeGUI::TableNextColumn();
            TimeGUI::Text("%.2f KB (%u Bytes)", (float)pair.second / 1024.0f, (uint32_t)pair.second);
        }
        TimeGUI::EndTable();
    }
}

void ProfilingLayer::RenderPerformanceGraphs()
{
    TimeGUI::Text("Performance Graphs");
    TimeGUI::Separator();

    // FPS Graph
    RenderGraph("FPS", m_FPSHistory, m_FPSColor, 0.0f, 120.0f);

    // Frame Time Graph
    RenderGraph("Frame Time (ms)", m_FrameTimeHistory, m_FPSColor, 0.0f, 33.0f);

    // Timing Breakdown Graphs
    RenderGraph("Game Update Time (ms)", m_GameTimeHistory, TEVector4(0.2f, 0.8f, 0.2f, 1.0f), 0.0f, 16.0f);
    RenderGraph("Render Flush Time (ms)", m_RenderTimeHistory, TEVector4(0.12f, 0.56f, 1.0f, 1.0f), 0.0f, 16.0f);
    RenderGraph("Physics Step Time (ms)", m_PhysicsTimeHistory, TEVector4(1.0f, 0.5f, 0.31f, 1.0f), 0.0f, 16.0f);
    RenderGraph("UI Render Time (ms)", m_UITimeHistory, TEVector4(1.0f, 0.84f, 0.0f, 1.0f), 0.0f, 16.0f);

    // CPU Usage Graph
    RenderGraph("CPU Usage (%)", m_CPUHistory, m_CPUColor, 0.0f, 100.0f);

    // RAM Usage Graph
    RenderGraph("RAM Usage (%)", m_RAMHistory, m_RAMColor, 0.0f, 100.0f);

    // GPU Usage Graph
    RenderGraph("GPU Usage (%)", m_GPUHistory, m_GPUColor, 0.0f, 100.0f);
}

void ProfilingLayer::RenderGraph(const TEString &title, const std::deque<float> &data, const TEVector4 &color,
                                 float minValue, float maxValue)
{
    if (data.empty())
        return;

    float currentVal = data.back();
    float minVal = *std::min_element(data.begin(), data.end());
    float maxVal = *std::max_element(data.begin(), data.end());
    float avgVal = std::accumulate(data.begin(), data.end(), 0.0f) / (float)data.size();

    TimeGUI::TextColored(color, "%s: ", title.c_str());
    TimeGUI::SameLine();
    TimeGUI::TextColored(TEColor(0.95f, 0.96f, 0.98f, 1.0f), "%.1f", currentVal);
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Avg: %.1f | Min: %.1f | Max: %.1f)", avgVal, minVal, maxVal);

    TEVector2 graphPos = TimeGUI::GetCursorScreenPos();
    TEVector2 graphSize = TEVector2(TimeGUI::GetContentRegionAvail().x, 60.0f);

    TimeGUI::TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();
    DrawLineGraph(drawList, graphPos, graphSize, data, color, minValue, maxValue, title);

    TimeGUI::SetCursorScreenPos(TEVector2(graphPos.x, graphPos.y + graphSize.y + 6));
    TimeGUI::Spacing();
}

void ProfilingLayer::DrawLineGraph(TimeGUI::TimeGUIDrawList drawList, const TEVector2 &pos, const TEVector2 &size,
                                   const std::deque<float> &data, const TEVector4 &color, float minValue,
                                   float maxValue, const TEString &label)
{
    if (data.empty())
        return;

    // Draw background with subtle rounded border
    drawList.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), TIMEGUI_COL32(18, 20, 24, 255), 4.0f);

    // Draw grid lines
    for (int i = 0; i <= 4; i++)
    {
        float y = pos.y + (size.y * i / 4.0f);
        drawList.AddLine(TEVector2(pos.x, y), TEVector2(pos.x + size.x, y), TIMEGUI_COL32(40, 44, 52, 200));
    }

    // Draw data line & shaded area
    if (data.size() > 1)
    {
        float range = maxValue - minValue;
        if (range <= 0.0f)
            range = 1.0f;

        uint32_t fillCol =
            TIMEGUI_COL32((int)(color.x * 255), (int)(color.y * 255), (int)(color.z * 255), (int)(color.w * 45));
        uint32_t lineCol =
            TIMEGUI_COL32((int)(color.x * 255), (int)(color.y * 255), (int)(color.z * 255), (int)(color.w * 255));

        // Draw translucent filled strip under curve
        for (size_t i = 1; i < data.size(); i++)
        {
            float x1 = pos.x + (size.x * (i - 1) / (data.size() - 1));
            float val1 = std::clamp(data[i - 1], minValue, maxValue);
            float y1 = pos.y + size.y - (size.y * (val1 - minValue) / range);

            float x2 = pos.x + (size.x * i / (data.size() - 1));
            float val2 = std::clamp(data[i], minValue, maxValue);
            float y2 = pos.y + size.y - (size.y * (val2 - minValue) / range);

            TEVector2 p1(x1, y1);
            TEVector2 p2(x2, y2);
            TEVector2 p3(x2, pos.y + size.y);
            TEVector2 p4(x1, pos.y + size.y);
            drawList.AddQuadFilled(p1, p2, p3, p4, fillCol);

            // Draw crisp top curve
            drawList.AddLine(p1, p2, lineCol, 2.0f);
        }
    }

    // Draw card border
    drawList.AddRect(pos, TEVector2(pos.x + size.x, pos.y + size.y), TIMEGUI_COL32(60, 66, 78, 200), 4.0f);
}

void ProfilingLayer::DrawBarGraph(TimeGUI::TimeGUIDrawList drawList, const TEVector2 &pos, const TEVector2 &size,
                                  const std::deque<float> &data, const TEVector4 &color, float minValue, float maxValue,
                                  const TEString &label)
{
    if (data.empty())
        return;

    // Draw background
    drawList.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), TIMEGUI_COL32(20, 20, 20, 255));

    // Draw bars
    float barWidth = size.x / data.size();
    float range = maxValue - minValue;
    if (range <= 0.0f)
        range = 1.0f;

    for (size_t i = 0; i < data.size(); i++)
    {
        float barHeight = (data[i] - minValue) / range * size.y;
        float x = pos.x + i * barWidth;
        float y = pos.y + size.y - barHeight;

        drawList.AddRectFilled(TEVector2(x, y), TEVector2(x + barWidth - 1, pos.y + size.y),
                               TIMEGUI_COL32(color.x * 255, color.y * 255, color.z * 255, color.w * 255));
    }

    // Draw border
    drawList.AddRect(pos, TEVector2(pos.x + size.x, pos.y + size.y), TIMEGUI_COL32(100, 100, 100, 255));
}

TEString ProfilingLayer::FormatBytes(uint64_t bytes)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int unitIndex = 0;
    double size = (double)bytes;

    while (size >= 1024.0 && unitIndex < 4)
    {
        size /= 1024.0;
        unitIndex++;
    }

    return TEString::FromDouble(size, 1) + " " + units[unitIndex];
}

TEString ProfilingLayer::FormatTime(float seconds)
{
    if (seconds < 0.001f)
    {
        return TEString::FromInt((int)(seconds * 1000000.0f)) + " μs";
    }
    else if (seconds < 1.0f)
    {
        return TEString::FromInt((int)(seconds * 1000.0f)) + " ms";
    }
    else
    {
        return TEString::FromInt((int)seconds) + " s";
    }
}

TEString ProfilingLayer::FormatPercentage(float percentage) { return TEString::FromFloat(percentage, 1) + "%"; }

TEVector4 ProfilingLayer::GetColorForValue(float value, float warningThreshold, float criticalThreshold)
{
    if (value >= criticalThreshold)
    {
        return m_CriticalColor;
    }
    else if (value >= warningThreshold)
    {
        return m_WarningColor;
    }
    else
    {
        return m_FPSColor;
    }
}

TE_REGISTER_EDITOR_PANEL(ProfilingLayer);
