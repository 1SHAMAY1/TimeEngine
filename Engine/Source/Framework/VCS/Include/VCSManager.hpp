#pragma once
#include "PreRequisites.h"
#include "VCSTypes.hpp"
#include "IVCSProvider.hpp"
#include "LocalHistoryManager.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEDelegate.hpp"

// ==============================================================================
// VCSManager - Central Multi-Provider Version Control & History Subsystem
// ==============================================================================

class TE_API VCSManager
{
public:
    static VCSManager &Get();

    void Init(const TEString &projectRoot);
    void SetProjectRoot(const TEString &projectRoot);
    void Shutdown();
    void Tick(float deltaTime);

    // Multi-Provider Registry & Selection
    void RegisterProvider(TERef<IVCSProvider> provider);
    TEArray<TERef<IVCSProvider>> GetAvailableProviders() const;
    IVCSProvider *GetActiveProvider() const;
    void SetActiveProvider(EVCSProviderType type);
    void AutoDetectRepository();

    // High-Level Actions (Delegates to active provider)
    void InitializeRepository(EVCSProviderType providerType = EVCSProviderType::Git,
                              TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void RefreshStatus(TEFunction<void(bool success)> onComplete = nullptr);
    void StageAll(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void StageFiles(const TEArray<TEString> &relativePaths,
                    TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void UnstageFiles(const TEArray<TEString> &relativePaths,
                      TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void DiscardFiles(const TEArray<TEString> &relativePaths,
                      TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void Commit(const TEString &message, TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void Fetch(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void Pull(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void Push(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void StashSave(const TEString &message, TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void StashPop(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void SwitchBranch(const TEString &branchName,
                      TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void CreateBranch(const TEString &branchName,
                      TEFunction<void(bool success, const TEString &err)> callback = nullptr);

    // Getters & Status
    const VCSStatusResult &GetCachedStatus() const { return m_CachedStatus; }
    bool IsBusy() const { return m_IsBusy; }
    const TEString &GetProjectRoot() const { return m_ProjectRoot; }
    LocalHistoryManager &GetLocalHistory() { return LocalHistoryManager::Get(); }

    // Event Delegates
    TEDelegate<void(const VCSStatusResult &)> OnStatusUpdated;
    TEDelegate<void(bool isBusy, const TEString &operationName)> OnBusyStateChanged;

private:
    VCSManager() = default;
    ~VCSManager() = default;

    void SetBusy(bool busy, const TEString &opName = "");

    TEString m_ProjectRoot;
    TEArray<TERef<IVCSProvider>> m_RegisteredProviders;
    TERef<IVCSProvider> m_ActiveProvider;
    VCSStatusResult m_CachedStatus;
    bool m_IsBusy = false;
    bool m_Initialized = false;
    float m_TimeSinceLastAutoPoll = 0.0f;
    float m_AutoPollInterval = 10.0f; // Poll every 10s if not busy
};
