#include "PreRequisites.h"
#include "Time/Instrumentor.hpp"
#include "MathUtils.hpp"

Instrumentor::Instrumentor()
    : m_CurrentSession(nullptr), m_ProfileCount(0)
{
}

Instrumentor::~Instrumentor()
{
    EndSession();
}

void Instrumentor::BeginSession(const TEString &name, const TEString &filepath)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_CurrentSession)
    {
        EndSession();
    }

    m_FilePath = filepath;
    m_Buffer.Clear();
    m_CurrentSession = CreateScope<InstrumentationSession>(InstrumentationSession{name});
    WriteHeader();
}

void Instrumentor::EndSession()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_CurrentSession)
    {
        WriteFooter();
        TEFileSystem::WriteAllText(m_FilePath, m_Buffer);
        m_Buffer.Clear();
        m_CurrentSession.reset();
        m_ProfileCount = 0;
    }
}

void Instrumentor::WriteProfile(const ProfileResult &result)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (!m_CurrentSession)
        return;

    if (m_ProfileCount++ > 0)
        m_Buffer += ",";

    TEString name = result.Name;
    name.Replace("\"", "\\\"");

    m_Buffer += "{";
    m_Buffer += "\"cat\":\"function\",";
    m_Buffer += "\"dur\":" + TEString::FromInt64(result.ElapsedTime) + ",";
    m_Buffer += "\"name\":\"" + name + "\",";
    m_Buffer += "\"ph\":\"X\",";
    m_Buffer += "\"pid\":0,";
    m_Buffer += "\"tid\":" + TEString::FromUInt64(static_cast<uint64_t>(result.ThreadID)) + ",";
    m_Buffer += "\"ts\":" + TEString::FromInt64(result.Start);
    m_Buffer += "}";
}

void Instrumentor::RecordNetworkSample(const NetworkTelemetrySample &sample)
{
    TELockGuard<TEMutex> lock(m_Mutex);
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

void Instrumentor::WriteHeader()
{
    m_Buffer += "{\"otherData\": {},\"traceEvents\":[";
}

void Instrumentor::WriteFooter()
{
    m_Buffer += "],\"networkSummary\":{";
    m_Buffer += "\"totalBytesSent\":" + TEString::FromUInt64(static_cast<uint64_t>(m_TotalNetBytesSent)) + ",";
    m_Buffer += "\"totalBytesReceived\":" + TEString::FromUInt64(static_cast<uint64_t>(m_TotalNetBytesReceived)) + ",";
    m_Buffer += "\"totalRollbacks\":" + TEString::FromUInt64(static_cast<uint64_t>(m_TotalNetRollbacks));
    m_Buffer += "}}";
}

// InstrumentationTimer
InstrumentationTimer::InstrumentationTimer(const char *name)
    : m_Name(name), m_Stopped(false)
{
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

    long long start = m_StartTimepoint.TicksNanoseconds / 1000;
    long long end = endTimepoint.TicksNanoseconds / 1000;

    size_t threadID = 0;
    Instrumentor::Get().WriteProfile({m_Name, start, end - start, threadID});

    m_Stopped = true;
}
