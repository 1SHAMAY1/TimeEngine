#pragma once

#include "Backends/ITTSAudioBackend.hpp"
#include "TTSAudioTypes.hpp"
#include "EngineTypes/TEString.hpp"

class TTSAudioEngine
{
public:
    static TTSAudioEngine &Get();

    bool Initialize();
    void Shutdown();
    bool IsInitialized() const { return m_Initialized; }

    void Speak(const TTSSpeakRequest &request);
    void SpeakSimple(const TEString &text, TTSSpeakMode mode = TTSSpeakMode::Async);
    void StopAll();

    TEArray<TEString> GetAvailableVoices();
    bool SetVoice(const TEString &voiceName);
    TEString GetCurrentVoice() const;

    bool IsSpeaking() const { return m_IsSpeaking; }
    size_t GetQueueSize();

private:
    TTSAudioEngine();
    ~TTSAudioEngine();

    void WorkerThreadMain();

private:
    TEScope<ITTSAudioBackend> m_Backend;
    TEAtomic<bool> m_Initialized{false};
    TEAtomic<bool> m_Running{false};
    TEAtomic<bool> m_IsSpeaking{false};

    TEThread m_WorkerThread;
    TEMutex m_QueueMutex;
    TEConditionVariable m_QueueCV;
    TEArray<TTSSpeakRequest> m_Queue;
};

