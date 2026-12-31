#pragma once
#include "PreRequisites.h"
#include "VCSTypes.hpp"
#include "IVCSProvider.hpp"
#include "LocalHistoryManager.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEDelegate.hpp"
#include "EngineTypes/TEThreading.hpp"

// ==============================================================================
// VCSManager - Central Multi-Provider Version Control & History Subsystem
// ==============================================================================

class TE_API VCSManager
{
public:
    VCSManager() = default;
    ~VCSManager() = default;

    static VCSManager &Get();
    static void SetActiveInstance(VCSManager *instance);

    void Init(const TEString &projectRoot);
    void SetProjectRoot(const TEString &projectRoot);
    void Shutdown();
    void Tick(float deltaTime);
    void FlushPendingCallbacks();

    // Multi-Provider Registry & Selection
    void RegisterProvider(TERef<IVCSProvider> provider);
    TEArray<TERef<IVCSProvider>> GetAvailableProviders() const;
    IVCSProvider *GetActiveProvider() const;
    void SetActiveProvider(EVCSProviderType type);
    void AutoDetectRepository();

    // High-Level Actions (Delegates to active provider; results marshaled to main thread)
    void InitializeRepository(EVCSProviderType providerType = EVCSProviderType::Git,
                              TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void MigrateLocalToGit(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void RefreshStatus(TEFunction<void(bool success)> onComplete = nullptr);
    void RefreshBranches(TEFunction<void(bool success)> onComplete = nullptr);
    void RefreshLog(int32_t maxCount = 50, TEFunction<void(bool success)> onComplete = nullptr);
    void RequestDiff(const TEString &relativePath, bool staged,
                     TEFunction<void(bool success, const TEString &err)> onComplete = nullptr);
    void StageAll(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
    void UnstageAll(TEFunction<void(bool success, const TEString &err)> callback = nullptr);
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
    void RestoreLocalCommit(const TEString &commitId,
                            TEFunction<void(bool success, const TEString &err)> callback = nullptr);

    // Getters & Main-Thread Cached State
    const VCSStatusResult &GetCachedStatus() const { return m_CachedStatus; }
    const TEArray<VCSBranchInfo> &GetCachedBranches() const { return m_CachedBranches; }
    const TEArray<VCSCommitInfo> &GetCachedLog() const { return m_CachedLog; }
    const VCSFileDiff &GetCachedDiff() const { return m_CachedDiff; }
    const TEString &GetCachedDiffFile() const { return m_CachedDiffFile; }
    bool IsDiffLoading() const { return m_IsDiffLoading; }
    void ClearCachedDiff();

    bool IsBusy() const { return m_IsBusy; }
    const TEString &GetCurrentOperationName() const { return m_CurrentOpName; }
    const TEString &GetLastOperationMessage() const { return m_LastOpMessage; }
    bool WasLastOperationError() const { return m_LastOpWasError; }
    void SetOperationMessage(const TEString &message, bool isError);
    void ClearLastOperationMessage();

    const TEString &GetProjectRoot() const { return m_ProjectRoot; }
    LocalHistoryManager &GetLocalHistory() { return LocalHistoryManager::Get(); }

    // Event Delegates (fired on main thread)
    TEDelegate<void(const VCSStatusResult &)> OnStatusUpdated;
    TEDelegate<void(bool isBusy, const TEString &operationName)> OnBusyStateChanged;

private:
    void SetBusy(bool busy, const TEString &opName = "");
    void EnqueueMainThread(TEFunction<void()> task);
    void FinishOperation(bool success, const TEString &successMsg, const TEString &err,
                         TEFunction<void(bool, const TEString &)> callback, bool refreshAfter = true);

    mutable TEMutex m_PendingMutex;
    TEArray<TEFunction<void()>> m_PendingMainThreadTasks;

    TEString m_ProjectRoot;
    TEArray<TERef<IVCSProvider>> m_RegisteredProviders;
    TERef<IVCSProvider> m_ActiveProvider;
    VCSStatusResult m_CachedStatus;
    TEArray<VCSBranchInfo> m_CachedBranches;
    TEArray<VCSCommitInfo> m_CachedLog;
    VCSFileDiff m_CachedDiff;
    TEString m_CachedDiffFile;
    uint64_t m_DiffRequestGeneration = 0;
    bool m_IsDiffLoading = false;
    bool m_IsBusy = false;
    TEString m_CurrentOpName;
    TEString m_LastOpMessage;
    bool m_LastOpWasError = false;
    bool m_Initialized = false;
    float m_TimeSinceLastAutoPoll = 0.0f;
    float m_AutoPollInterval = 10.0f; // Poll every 10s if not busy
};
