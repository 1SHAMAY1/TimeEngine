#pragma once
#include "PreRequisites.h"
#include "IVCSProvider.hpp"

// ==============================================================================
// LocalVCSProvider - Zero-Dependency Local VCS Provider backed by LocalHistoryManager
// ==============================================================================

class TE_API LocalVCSProvider : public IVCSProvider
{
public:
    LocalVCSProvider() = default;
    virtual ~LocalVCSProvider() override = default;

    virtual EVCSProviderType GetType() const override { return EVCSProviderType::Local; }
    virtual TEString GetProviderName() const override { return "Local VCS"; }

    virtual bool IsInstalled() const override { return true; }
    virtual bool SupportsRemotes() const override { return false; }
    virtual bool SupportsBranches() const override { return false; }
    virtual bool SupportsStash() const override { return false; }
    virtual bool SupportsCommitRestore() const override { return true; }

    virtual bool IsRepository(const TEString &repoPath) const override;

    virtual void InitializeRepositoryAsync(const TEString &repoPath,
                                           TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void GetStatusAsync(const TEString &repoPath,
                                TEFunction<void(const TEResult<VCSStatusResult, TEString> &)> callback) override;

    virtual void StageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                 TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void UnstageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                   TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void DiscardFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                   TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void CommitAsync(const TEString &repoPath, const TEString &message,
                             TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void FetchAsync(const TEString &repoPath,
                            TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void PullAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                           TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void PushAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                           TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void StashSaveAsync(const TEString &repoPath, const TEString &message,
                                TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void StashPopAsync(const TEString &repoPath,
                               TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void GetLogAsync(const TEString &repoPath, int32_t maxCount,
                             TEFunction<void(const TEResult<TEArray<VCSCommitInfo>, TEString> &)> callback) override;

    virtual void GetDiffAsync(const TEString &repoPath, const TEString &filePath, bool staged,
                              TEFunction<void(const TEResult<VCSFileDiff, TEString> &)> callback) override;

    virtual void
    GetBranchesAsync(const TEString &repoPath,
                     TEFunction<void(const TEResult<TEArray<VCSBranchInfo>, TEString> &)> callback) override;

    virtual void CreateBranchAsync(const TEString &repoPath, const TEString &branchName,
                                   TEFunction<void(bool success, const TEString &err)> callback) override;

    virtual void SwitchBranchAsync(const TEString &repoPath, const TEString &branchName,
                                   TEFunction<void(bool success, const TEString &err)> callback) override;
};
