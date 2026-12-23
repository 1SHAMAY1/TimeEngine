#include "PreRequisites.h"
#include "VCSManager.hpp"
#include "GitVCSProvider.hpp"
#include "Utils/TEFileSystem.hpp"

VCSManager &VCSManager::Get()
{
    static VCSManager s_Instance;
    return s_Instance;
}

void VCSManager::Init(const TEString &projectRoot)
{
    // Register built-in providers
    m_RegisteredProviders.Clear();
    RegisterProvider(CreateRef<GitVCSProvider>());

    m_Initialized = true;
    m_TimeSinceLastAutoPoll = 0.0f;

    SetProjectRoot(projectRoot);
}

void VCSManager::SetProjectRoot(const TEString &projectRoot)
{
    m_ProjectRoot = projectRoot;

    if (m_ProjectRoot.IsEmpty() || !TEFileSystem::Exists(m_ProjectRoot))
    {
        m_ActiveProvider.Reset();
        m_CachedStatus = VCSStatusResult();
        m_CachedStatus.IsRepository = false;
        if (OnStatusUpdated.IsBound())
        {
            OnStatusUpdated.Broadcast(m_CachedStatus);
        }
        return;
    }

    // Initialize Local History
    LocalHistoryManager::Get().Init(m_ProjectRoot);

    AutoDetectRepository();
}

void VCSManager::Shutdown()
{
    LocalHistoryManager::Get().Shutdown();
    m_RegisteredProviders.Clear();
    m_ActiveProvider.Reset();
    m_Initialized = false;
}

void VCSManager::Tick(float deltaTime)
{
    if (!m_Initialized)
        return;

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
        {
            OnStatusUpdated.Broadcast(m_CachedStatus);
        }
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
    {
        OnStatusUpdated.Broadcast(m_CachedStatus);
    }
}

void VCSManager::SetBusy(bool busy, const TEString &opName)
{
    m_IsBusy = busy;
    if (OnBusyStateChanged.IsBound())
    {
        OnBusyStateChanged.Broadcast(busy, opName);
    }
}

void VCSManager::InitializeRepository(EVCSProviderType providerType, TEFunction<void(bool, const TEString &)> callback)
{
    if (m_ProjectRoot.IsEmpty() || !TEFileSystem::Exists(m_ProjectRoot))
    {
        if (callback)
            callback(false, "No valid project open to initialize version control");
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
        if (callback)
            callback(false, "VCS provider not found or not registered");
        return;
    }

    SetBusy(true, "Initializing repository");
    targetProvider->InitializeRepositoryAsync(m_ProjectRoot,
                                              [this, providerType, callback](bool success, const TEString &err)
                                              {
                                                  SetBusy(false);
                                                  if (success)
                                                  {
                                                      SetActiveProvider(providerType);
                                                      AutoDetectRepository();
                                                  }
                                                  if (callback)
                                                      callback(success, err);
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
                                         if (res.IsOk())
                                         {
                                             m_CachedStatus = res.Unwrap();
                                             if (OnStatusUpdated.IsBound())
                                             {
                                                 OnStatusUpdated.Broadcast(m_CachedStatus);
                                             }
                                             if (onComplete)
                                                 onComplete(true);
                                         }
                                         else
                                         {
                                             if (onComplete)
                                                 onComplete(false);
                                         }
                                     });
}

void VCSManager::StageAll(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Staging all changes");
    m_ActiveProvider->StageFilesAsync(m_ProjectRoot, {},
                                      [this, callback](bool success, const TEString &err)
                                      {
                                          SetBusy(false);
                                          RefreshStatus();
                                          if (callback)
                                              callback(success, err);
                                      });
}

void VCSManager::StageFiles(const TEArray<TEString> &relativePaths, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Staging files");
    m_ActiveProvider->StageFilesAsync(m_ProjectRoot, relativePaths,
                                      [this, callback](bool success, const TEString &err)
                                      {
                                          SetBusy(false);
                                          RefreshStatus();
                                          if (callback)
                                              callback(success, err);
                                      });
}

void VCSManager::UnstageFiles(const TEArray<TEString> &relativePaths, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Unstaging files");
    m_ActiveProvider->UnstageFilesAsync(m_ProjectRoot, relativePaths,
                                        [this, callback](bool success, const TEString &err)
                                        {
                                            SetBusy(false);
                                            RefreshStatus();
                                            if (callback)
                                                callback(success, err);
                                        });
}

void VCSManager::DiscardFiles(const TEArray<TEString> &relativePaths, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Discarding files");
    m_ActiveProvider->DiscardFilesAsync(m_ProjectRoot, relativePaths,
                                        [this, callback](bool success, const TEString &err)
                                        {
                                            SetBusy(false);
                                            RefreshStatus();
                                            if (callback)
                                                callback(success, err);
                                        });
}

void VCSManager::Commit(const TEString &message, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Committing changes");
    m_ActiveProvider->CommitAsync(m_ProjectRoot, message,
                                  [this, callback](bool success, const TEString &err)
                                  {
                                      SetBusy(false);
                                      RefreshStatus();
                                      if (callback)
                                          callback(success, err);
                                  });
}

void VCSManager::Fetch(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Fetching remotes");
    m_ActiveProvider->FetchAsync(m_ProjectRoot,
                                 [this, callback](bool success, const TEString &err)
                                 {
                                     SetBusy(false);
                                     RefreshStatus();
                                     if (callback)
                                         callback(success, err);
                                 });
}

void VCSManager::Pull(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Pulling changes");
    m_ActiveProvider->PullAsync(m_ProjectRoot, "", "",
                                [this, callback](bool success, const TEString &err)
                                {
                                    SetBusy(false);
                                    RefreshStatus();
                                    if (callback)
                                        callback(success, err);
                                });
}

void VCSManager::Push(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Pushing changes");
    m_ActiveProvider->PushAsync(m_ProjectRoot, "", "",
                                [this, callback](bool success, const TEString &err)
                                {
                                    SetBusy(false);
                                    RefreshStatus();
                                    if (callback)
                                        callback(success, err);
                                });
}

void VCSManager::StashSave(const TEString &message, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Stashing changes");
    m_ActiveProvider->StashSaveAsync(m_ProjectRoot, message,
                                     [this, callback](bool success, const TEString &err)
                                     {
                                         SetBusy(false);
                                         RefreshStatus();
                                         if (callback)
                                             callback(success, err);
                                     });
}

void VCSManager::StashPop(TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Popping stash");
    m_ActiveProvider->StashPopAsync(m_ProjectRoot,
                                    [this, callback](bool success, const TEString &err)
                                    {
                                        SetBusy(false);
                                        RefreshStatus();
                                        if (callback)
                                            callback(success, err);
                                    });
}

void VCSManager::SwitchBranch(const TEString &branchName, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Switching branch to " + branchName);
    m_ActiveProvider->SwitchBranchAsync(m_ProjectRoot, branchName,
                                        [this, callback](bool success, const TEString &err)
                                        {
                                            SetBusy(false);
                                            RefreshStatus();
                                            if (callback)
                                                callback(success, err);
                                        });
}

void VCSManager::CreateBranch(const TEString &branchName, TEFunction<void(bool, const TEString &)> callback)
{
    if (!m_ActiveProvider)
    {
        if (callback)
            callback(false, "No active VCS provider");
        return;
    }

    SetBusy(true, "Creating branch " + branchName);
    m_ActiveProvider->CreateBranchAsync(m_ProjectRoot, branchName,
                                        [this, callback](bool success, const TEString &err)
                                        {
                                            SetBusy(false);
                                            RefreshStatus();
                                            if (callback)
                                                callback(success, err);
                                        });
}
