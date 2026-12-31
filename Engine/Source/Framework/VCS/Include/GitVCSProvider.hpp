#pragma once
#include "PreRequisites.h"
#include "IVCSProvider.hpp"
#include "EngineTypes/TEThreading.hpp"

// ==============================================================================
// GitVCSProvider - Asynchronous Git CLI Version Control Provider
// ==============================================================================

class TE_API GitVCSProvider : public IVCSProvider
{
public:
    GitVCSProvider();
    virtual ~GitVCSProvider() override = default;

    virtual EVCSProviderType GetType() const override { return EVCSProviderType::Git; }
    virtual TEString GetProviderName() const override { return "Git"; }

    virtual bool IsInstalled() const override;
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

    // Public Parsing Helpers (Exposed for robust Unit Testing)
    static VCSStatusResult ParsePorcelainV2(const TEString &output);
    static TEArray<VCSCommitInfo> ParseGitLog(const TEString &output);
    static VCSFileDiff ParseGitDiff(const TEString &output, const TEString &filePath);
    static TEArray<VCSBranchInfo> ParseGitBranches(const TEString &output);

private:
    struct ProcessResult
    {
        int ExitCode = -1;
        TEString StdOut;
        TEString StdErr;
    };

    static ProcessResult RunCommand(const TEString &command, const TEString &workingDir);

    mutable TEMutex m_InstallMutex;
    mutable bool m_IsInstalledCached = false;
    mutable bool m_IsInstalledValue = false;
};
