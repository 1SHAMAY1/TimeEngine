#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Threading/Threading.hpp"

struct ProfileResult
{
    TEString Name;
    long long Start;
    long long ElapsedTime;
    size_t ThreadID;
};

struct InstrumentationSession
{
    TEString Name;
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

class TE_API Instrumentor
{
public:
    Instrumentor();
    ~Instrumentor();

    void BeginSession(const TEString &name, const TEString &filepath = "results.json");
    void EndSession();

    void WriteProfile(const ProfileResult &result);
    void RecordNetworkSample(const NetworkTelemetrySample &sample);
    void RecordNetworkRpc(const TEString &rpcName, size_t payloadBytes);
    void WriteHeader();
    void WriteFooter();

    static Instrumentor &Get()
    {
        static Instrumentor instance;
        return instance;
    }

private:
    TEScope<InstrumentationSession> m_CurrentSession;
    TEString m_FilePath;
    TEString m_Buffer;
    int m_ProfileCount;
    TEMutex m_Mutex;

    TEArray<NetworkTelemetrySample> m_NetworkSamples;
    TEMap<TEString, size_t> m_RpcStats;
    size_t m_TotalNetBytesSent = 0;
    size_t m_TotalNetBytesReceived = 0;
    size_t m_TotalNetRollbacks = 0;
};

class TE_API InstrumentationTimer
{
public:
    InstrumentationTimer(const char *name);
    ~InstrumentationTimer();

    void Stop();

private:
    const char *m_Name;
    TETimePoint m_StartTimepoint;
    bool m_Stopped;
};

#define TE_PROFILE 1
#if TE_PROFILE
    #define TE_PROFILE_BEGIN_SESSION(name, filepath) Instrumentor::Get().BeginSession(name, filepath)
    #define TE_PROFILE_END_SESSION() Instrumentor::Get().EndSession()
    #define TE_PROFILE_SCOPE(name) InstrumentationTimer timer##__LINE__(name)
    #if defined(__GNUC__) || (defined(__MWERKS__) && (__MWERKS__ >= 0x3000)) || (defined(__ICC) && (__ICC >= 600)) || defined(__ghs__)
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__PRETTY_FUNCTION__)
    #elif defined(__DMC__) && (__DMC__ >= 0x810)
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__PRETTY_FUNCTION__)
    #elif defined(__FUNCSIG__)
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__FUNCSIG__)
    #elif (defined(__INTEL_COMPILER) && (__INTEL_COMPILER >= 600)) || (defined(__IBMCPP__) && (__IBMCPP__ >= 500))
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__FUNCTION__)
    #elif defined(__BORLANDC__) && (__BORLANDC__ >= 0x550)
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__FUNC__)
    #elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 199901)
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__func__)
    #elif defined(__cplusplus) && (__cplusplus >= 201103)
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__func__)
    #else
        #define TE_PROFILE_FUNCTION() TE_PROFILE_SCOPE(__FUNCTION__)
    #endif
#else
    #define TE_PROFILE_BEGIN_SESSION(name, filepath)
    #define TE_PROFILE_END_SESSION()
    #define TE_PROFILE_SCOPE(name)
    #define TE_PROFILE_FUNCTION()
#endif
