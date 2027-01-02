#include "PreRequisites.h"
#include "VCSManager.hpp"
#include "GitVCSProvider.hpp"
#include "LocalVCSProvider.hpp"
#include "Utils/TEFileSystem.hpp"

static VCSManager *s_ActiveVCSManager = nullptr;

VCSManager &VCSManager::Get()
{
    if (s_ActiveVCSManager)
        return *s_ActiveVCSManager;
    static VCSManager s_Instance;
    return s_Instance;
}

void VCSManager::SetActiveInstance(VCSManager *instance) { s_ActiveVCSManager = instance; }

void VCSManager::Init(const TEString &projectRoot)
{
    m_RegisteredProviders.Clear();
    // Register Git before Local VCS so AutoDetect prefers existing Git repositories
    RegisterProvider(CreateRef<GitVCSProvider>());
    RegisterProvider(CreateRef<LocalVCSProvider>());

    m_Initialized = true;
    m_TimeSinceLastAutoPoll = 0.0f;
    m_LastOpMessage.Clear();
    m_LastOpWasError = false;
    ClearCachedDiff();

    SetProjectRoot(projectRoot);
}

void VCSManager::SetProjectRoot(const TEString &projectRoot)
{
    m_ProjectRoot = projectRoot;
    m_CachedBranches.Clear();
    m_CachedLog.Clear();
    ClearCachedDiff();

    if (m_ProjectRoot.IsEmpty() || !TEFileSystem::Exists(m_ProjectRoot))
    {
        m_ActiveProvider.Reset();
        m_CachedStatus = VCSStatusResult();
        m_CachedStatus.IsRepository = false;
        if (OnStatusUpdated.IsBound())
            OnStatusUpdated.Broadcast(m_CachedStatus);
        return;
    }

    // Initialize Local History shadow timeline for all projects
    LocalHistoryManager::Get().Init(m_ProjectRoot);

    AutoDetectRepository();
}

void VCSManager::Shutdown()
{
    FlushPendingCallbacks();
    LocalHistoryManager::Get().Shutdown();
    m_RegisteredProviders.Clear();
    m_ActiveProvider.Reset();
    m_CachedBranches.Clear();
    m_CachedLog.Clear();
    ClearCachedDiff();
    m_IsBusy = false;
    m_CurrentOpName.Clear();
    m_Initialized = false;
}

void VCSManager::EnqueueMainThread(TEFunction<void()> task)
{
    if (!task)
        return;
    TELockGuard<TEMutex> lock(m_PendingMutex);
    m_PendingMainThreadTasks.Add(TEMove(task));
}

void VCSManager::FlushPendingCallbacks()
{
    TEArray<TEFunction<void()>> batch;
    {
        TELockGuard<TEMutex> lock(m_PendingMutex);
        if (m_PendingMainThreadTasks.IsEmpty())
            return;
        batch = TEMove(m_PendingMainThreadTasks);
        m_PendingMainThreadTasks.Clear();
    }

    for (size_t i = 0; i < batch.Num(); ++i)
    {
        if (batch[i])
            batch[i]();
    }
}

void VCSManager::Tick(float deltaTime)
{
    if (!m_Initialized)
        return;

    FlushPendingCallbacks();
    LocalHistoryManager::Get().Tick(deltaTime);

    if (m_ActiveProvider && !m_IsBusy)
    {
        m_TimeSinceLastAutoPoll += deltaTime;
        if (m_TimeSinceLastAutoPoll >= m_AutoPollInterval)
        {
            m_TimeSinceLastAutoPoll = 0.0f;
            RefreshStatus();
        }
    }
}

void VCSManager::RegisterProvider(TERef<IVCSProvider> provider)
{
    if (!provider)
        return;

    for (size_t i = 0; i < m_RegisteredProviders.Num(); ++i)
    {
        if (m_RegisteredProviders[i]->GetType() == provider->GetType())
        {
            m_RegisteredProviders[i] = provider;
            return;
        }
    }

    m_RegisteredProviders.Add(provider);
}

TEArray<TERef<IVCSProvider>> VCSManager::GetAvailableProviders() const { return m_RegisteredProviders; }

IVCSProvider *VCSManager::GetActiveProvider() const { return m_ActiveProvider.Get(); }

void VCSManager::SetActiveProvider(EVCSProviderType type)
{
    m_CachedBranches.Clear();
    m_CachedLog.Clear();
    ClearCachedDiff();

    for (size_t i = 0; i < m_RegisteredProviders.Num(); ++i)
    {
        if (m_RegisteredProviders[i]->GetType() == type)
        {
            m_ActiveProvider = m_RegisteredProviders[i];
            RefreshStatus();
            return;
        }
    }

    if (type == EVCSProviderType::None)
    {
        m_ActiveProvider.Reset();
        m_CachedStatus = VCSStatusResult();
        if (OnStatusUpdated.IsBound())
            OnStatusUpdated.Broadcast(m_CachedStatus);
    }
}

void VCSManager::AutoDetectRepository()
{
    for (size_t i = 0; i < m_RegisteredProviders.Num(); ++i)
    {
        if (m_RegisteredProviders[i]->IsInstalled() && m_RegisteredProviders[i]->IsRepository(m_ProjectRoot))
        {
            m_ActiveProvider = m_RegisteredProviders[i];
            RefreshStatus();
            return;
        }
    }

    m_ActiveProvider.Reset();
    m_CachedStatus = VCSStatusResult();
    m_CachedStatus.IsRepository = false;
    if (OnStatusUpdated.IsBound())
        OnStatusUpdated.Broadcast(m_CachedStatus);
}

void VCSManager::SetBusy(bool busy, const TEString &opName)
{
    m_IsBusy = busy;
    m_CurrentOpName = busy ? opName : TEString("");
    if (OnBusyStateChanged.IsBound())
        OnBusyStateChanged.Broadcast(busy, m_CurrentOpName);
}

void VCSManager::SetOperationMessage(const TEString &message, bool isError)
{
    m_LastOpMessage = message;
    m_LastOpWasError = isError;
}

void VCSManager::ClearLastOperationMessage()
{
    m_LastOpMessage.Clear();
    m_LastOpWasError = false;
}

void VCSManager::ClearCachedDiff()
{
    ++m_DiffRequestGeneration;
    m_CachedDiff = VCSFileDiff();
    m_CachedDiffFile.Clear();
    m_IsDiffLoading = false;
}

void VCSManager::FinishOperation(bool success, const TEString &successMsg, const TEString &err,
                                 TEFunction<void(bool, const TEString &)> callback, bool refreshAfter)
{
    EnqueueMainThread(
        [this, success, successMsg, err, callback, refreshAfter]()
        {
            SetBusy(false);
            if (success)
            {
                if (!successMsg.IsEmpty())
                    SetOperationMessage(successMsg, false);
            }
            else
            {
                SetOperationMessage(err.IsEmpty() ? TEString("VCS operation failed.") : err, true);
            }
            if (refreshAfter)
                RefreshStatus();
            if (callback)
                callback(success, err);
        });
}

void VCSManager::InitializeRepository(EVCSProviderType providerType, TEFunction<void(bool, const TEString &)> callback)
{
    if (m_ProjectRoot.IsEmpty() || !TEFileSystem::Exists(m_ProjectRoot))
    {
        SetOperationMessage("No valid project open to initialize version control.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    IVCSProvider *targetProvider = nullptr;
    for (size_t i = 0; i < m_RegisteredProviders.Num(); ++i)
    {
        if (m_RegisteredProviders[i]->GetType() == providerType)
        {
            targetProvider = m_RegisteredProviders[i].Get();
            break;
        }
    }

    if (!targetProvider)
    {
        SetOperationMessage("VCS provider not found or not registered.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    const TEString provName = targetProvider->GetProviderName();
    SetBusy(true, "Initializing " + provName + " repository");
    targetProvider->InitializeRepositoryAsync(
        m_ProjectRoot,
        [this, providerType, provName, callback](bool success, const TEString &err)
        {
            EnqueueMainThread(
                [this, providerType, provName, success, err, callback]()
                {
                    SetBusy(false);
                    if (success)
                    {
                        SetOperationMessage("Initialized " + provName + " repository.", false);
                        SetActiveProvider(providerType);
                    }
                    else
                    {
                        SetOperationMessage(err.IsEmpty() ? ("Failed to initialize " + provName + ".") : err, true);
                    }
                    if (callback)
                        callback(success, err);
                });
        });
}

void VCSManager::MigrateLocalToGit(TEFunction<void(bool, const TEString &)> callback)
{
    if (m_ProjectRoot.IsEmpty() || !TEFileSystem::Exists(m_ProjectRoot))
    {
        SetOperationMessage("No active project to migrate.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    IVCSProvider *gitProvider = nullptr;
    for (size_t i = 0; i < m_RegisteredProviders.Num(); ++i)
    {
        if (m_RegisteredProviders[i]->GetType() == EVCSProviderType::Git)
        {
            gitProvider = m_RegisteredProviders[i].Get();
            break;
        }
    }

    if (!gitProvider || !gitProvider->IsInstalled())
    {
        SetOperationMessage("Git CLI is not installed on PATH. Install Git to migrate from Local VCS.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    // Ensure .te/ local shadow history stays ignored by Git
    const TEString gitIgnorePath = m_ProjectRoot + "/.gitignore";
    TEString existingIgnore = TEFileSystem::Exists(gitIgnorePath) ? TEFileSystem::ReadAllText(gitIgnorePath) : "";
    if (!existingIgnore.Contains(".te/"))
    {
        if (!existingIgnore.IsEmpty() && !existingIgnore.EndsWith("\n"))
            existingIgnore += "\n";
        existingIgnore += ".te/\n";
        TEFileSystem::WriteAllText(gitIgnorePath, existingIgnore);
    }

    SetBusy(true, "Migrating Local VCS -> Git");
    gitProvider->InitializeRepositoryAsync(
        m_ProjectRoot,
        [this, callback](bool success, const TEString &err)
        {
            EnqueueMainThread(
                [this, success, err, callback]()
                {
                    SetBusy(false);
                    if (success)
                    {
                        SetOperationMessage(
                            "Migrated to Git (.te/ added to .gitignore). Local History snapshots preserved.", false);
                        SetActiveProvider(EVCSProviderType::Git);
                    }
                    else
                    {
                        SetOperationMessage(err.IsEmpty() ? TEString("Migration to Git failed.") : err, true);
                    }
                    if (callback)
                        callback(success, err);
                });
        });
}

void VCSManager::RefreshStatus(TEFunction<void(bool)> onComplete)
{
    if (!m_ActiveProvider)
    {
        m_CachedStatus = VCSStatusResult();
        if (OnStatusUpdated.IsBound())
            OnStatusUpdated.Broadcast(m_CachedStatus);
        if (onComplete)
            onComplete(false);
        return;
    }

    m_ActiveProvider->GetStatusAsync(m_ProjectRoot,
                                     [this, onComplete](const TEResult<VCSStatusResult, TEString> &res)
                                     {
                                         EnqueueMainThread(
                                             [this, res, onComplete]()
                                             {
                                                 if (res.IsOk())
                                                 {
                                                     m_CachedStatus = res.Unwrap();
                                                     if (OnStatusUpdated.IsBound())
                                                         OnStatusUpdated.Broadcast(m_CachedStatus);
                                                     if (onComplete)
                                                         onComplete(true);
                                                 }
                                                 else
                                                 {
                                                     if (onComplete)
                                                         onComplete(false);
                                                 }
                                             });
                                     });
}

void VCSManager::RefreshBranches(TEFunction<void(bool)> onComplete)
{
    if (!m_ActiveProvider)
    {
        m_CachedBranches.Clear();
        if (onComplete)
            onComplete(false);
        return;
    }

    m_ActiveProvider->GetBranchesAsync(m_ProjectRoot,
                                       [this, onComplete](const TEResult<TEArray<VCSBranchInfo>, TEString> &res)
                                       {
                                           EnqueueMainThread(
                                               [this, res, onComplete]()
                                               {
                                                   if (res.IsOk())
                                                   {
                                                       m_CachedBranches = res.Unwrap();
                                                       if (onComplete)
                                                           onComplete(true);
                                                   }
                                                   else
                                                   {
                                                       if (onComplete)
                                                           onComplete(false);
                                                   }
                                               });
                                       });
}

void VCSManager::RefreshLog(int32_t maxCount, TEFunction<void(bool)> onComplete)
{
    if (!m_ActiveProvider)
    {
        m_CachedLog.Clear();
        if (onComplete)
            onComplete(false);
        return;
    }

    m_ActiveProvider->GetLogAsync(m_ProjectRoot, maxCount,
                                  [this, onComplete](const TEResult<TEArray<VCSCommitInfo>, TEString> &res)
                                  {
                                      EnqueueMainThread(
                                          [this, res, onComplete]()
                                          {
                                              if (res.IsOk())
                                              {
                                                  m_CachedLog = res.Unwrap();
                                                  if (onComplete)
                                                      onComplete(true);
                                              }
                                              else
                                              {
                                                  if (onComplete)
                                                      onComplete(false);
                                              }
                                          });
                                  });
}

void VCSManager::RequestDiff(const TEString &relativePath, bool staged,
                             TEFunction<void(bool, const TEString &)> onComplete)
{
    if (!m_ActiveProvider || relativePath.IsEmpty())
    {
        ClearCachedDiff();
        if (onComplete)
            onComplete(false, "No active VCS provider or file selected.");
        return;
    }

    const uint64_t reqGen = ++m_DiffRequestGeneration;
    m_CachedDiff = VCSFileDiff();
    m_CachedDiffFile = relativePath;
    m_IsDiffLoading = true;

    m_ActiveProvider->GetDiffAsync(
        m_ProjectRoot, relativePath, staged,
        [this, reqGen, relativePath, onComplete](const TEResult<VCSFileDiff, TEString> &res)
        {
            EnqueueMainThread(
                [this, reqGen, relativePath, res, onComplete]()
                {
                    if (reqGen != m_DiffRequestGeneration)
                        return;
                    m_IsDiffLoading = false;
                    if (res.IsOk())
                    {
                        m_CachedDiff = res.Unwrap();
                        if (onComplete)
                            onComplete(true, "");
                    }
                    else
                    {
                        const TEString err = res.Error();
                        SetOperationMessage(err.IsEmpty() ? ("Failed computing diff for " + relativePath) : err, true);
                        if (onComplete)
                            onComplete(false, err);
                    }
                });
        });
}

void VCSManager::StageAll(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Staging all changes");
    m_ActiveProvider->StageFilesAsync(m_ProjectRoot, {}, [this, callback](bool success, const TEString &err)
                                      { FinishOperation(success, "Staged all changes.", err, callback, true); });
}

void VCSManager::UnstageAll(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Unstaging all changes");
    m_ActiveProvider->UnstageFilesAsync(m_ProjectRoot, {}, [this, callback](bool success, const TEString &err)
                                        { FinishOperation(success, "Unstaged all changes.", err, callback, true); });
}

void VCSManager::StageFiles(const TEArray<TEString> &relativePaths, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Staging files");
    m_ActiveProvider->StageFilesAsync(m_ProjectRoot, relativePaths, [this, callback](bool success, const TEString &err)
                                      { FinishOperation(success, "", err, callback, true); });
}

void VCSManager::UnstageFiles(const TEArray<TEString> &relativePaths, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Unstaging files");
    m_ActiveProvider->UnstageFilesAsync(m_ProjectRoot, relativePaths,
                                        [this, callback](bool success, const TEString &err)
                                        { FinishOperation(success, "", err, callback, true); });
}

void VCSManager::DiscardFiles(const TEArray<TEString> &relativePaths, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Discarding changes");
    m_ActiveProvider->DiscardFilesAsync(
        m_ProjectRoot, relativePaths, [this, callback](bool success, const TEString &err)
        { FinishOperation(success, "Discarded selected changes.", err, callback, true); });
}

void VCSManager::Commit(const TEString &message, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Committing changes");
    m_ActiveProvider->CommitAsync(m_ProjectRoot, message,
                                  [this, callback](bool success, const TEString &err)
                                  {
                                      FinishOperation(
                                          success, "Commit created.", err,
                                          [this, callback](bool ok, const TEString &e)
                                          {
                                              if (ok)
                                                  RefreshLog();
                                              if (callback)
                                                  callback(ok, e);
                                          },
                                          true);
                                  });
}

void VCSManager::Fetch(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Fetching remotes");
    m_ActiveProvider->FetchAsync(m_ProjectRoot, [this, callback](bool success, const TEString &err)
                                 { FinishOperation(success, "Fetch completed.", err, callback, true); });
}

void VCSManager::Pull(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Pulling changes");
    m_ActiveProvider->PullAsync(m_ProjectRoot, "", "",
                                [this, callback](bool success, const TEString &err)
                                {
                                    FinishOperation(
                                        success, "Pull completed.", err,
                                        [this, callback](bool ok, const TEString &e)
                                        {
                                            if (ok)
                                                RefreshLog();
                                            if (callback)
                                                callback(ok, e);
                                        },
                                        true);
                                });
}

void VCSManager::Push(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Pushing changes");
    m_ActiveProvider->PushAsync(m_ProjectRoot, "", "", [this, callback](bool success, const TEString &err)
                                { FinishOperation(success, "Push completed.", err, callback, true); });
}

void VCSManager::StashSave(const TEString &message, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Stashing changes");
    m_ActiveProvider->StashSaveAsync(m_ProjectRoot, message, [this, callback](bool success, const TEString &err)
                                     { FinishOperation(success, "Changes stashed.", err, callback, true); });
}

void VCSManager::StashPop(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Popping stash");
    m_ActiveProvider->StashPopAsync(m_ProjectRoot, [this, callback](bool success, const TEString &err)
                                    { FinishOperation(success, "Stash popped.", err, callback, true); });
}

void VCSManager::SwitchBranch(const TEString &branchName, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Switching branch to " + branchName);
    m_ActiveProvider->SwitchBranchAsync(m_ProjectRoot, branchName,
                                        [this, branchName, callback](bool success, const TEString &err)
                                        {
                                            FinishOperation(
                                                success, "Switched to branch '" + branchName + "'.", err,
                                                [this, callback](bool ok, const TEString &e)
                                                {
                                                    if (ok)
                                                    {
                                                        RefreshBranches();
                                                        RefreshLog();
                                                    }
                                                    if (callback)
                                                        callback(ok, e);
                                                },
                                                true);
                                        });
}

void VCSManager::CreateBranch(const TEString &branchName, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        SetOperationMessage("No active VCS provider.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Creating branch " + branchName);
    m_ActiveProvider->CreateBranchAsync(m_ProjectRoot, branchName,
                                        [this, branchName, callback](bool success, const TEString &err)
                                        {
                                            FinishOperation(
                                                success, "Created branch '" + branchName + "'.", err,
                                                [this, callback](bool ok, const TEString &e)
                                                {
                                                    if (ok)
                                                    {
                                                        RefreshBranches();
                                                        RefreshLog();
                                                    }
                                                    if (callback)
                                                        callback(ok, e);
                                                },
                                                true);
                                        });
}

void VCSManager::RestoreLocalCommit(const TEString &commitId, TEFunction<void(bool, const TEString &)> callback)
{
    if (commitId.IsEmpty())
    {
        SetOperationMessage("No commit selected to restore.", true);
        if (callback)
            callback(false, m_LastOpMessage);
        return;
    }

    SetBusy(true, "Restoring local checkpoint " + commitId);
    EnqueueMainThread(
        [this, commitId, callback]()
        {
            TEString err;
            const bool ok = LocalHistoryManager::Get().RestoreCommitCheckpoint(commitId, err);
            SetBusy(false);
            if (ok)
            {
                SetOperationMessage("Restored local checkpoint " + commitId + ".", false);
                RefreshStatus();
            }
            else
            {
                SetOperationMessage(err.IsEmpty() ? TEString("Failed restoring checkpoint.") : err, true);
            }
            if (callback)
                callback(ok, err);
        });
}
