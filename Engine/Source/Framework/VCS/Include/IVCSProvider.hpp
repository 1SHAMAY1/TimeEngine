#pragma once
#include "PreRequisites.h"
#include "VCSTypes.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEResult.hpp"
#include "EngineTypes/TEFunction.hpp"

// ==============================================================================
// IVCSProvider - Asynchronous Abstract Version Control Backend Interface
// ==============================================================================

class TE_API IVCSProvider
{
public:
    virtual ~IVCSProvider() = default;

    /// Returns the provider backend identifier enum.
    virtual EVCSProviderType GetType() const = 0;

    /// Returns the user-facing provider name (e.g. "Git", "Perforce", "Subversion").
    virtual TEString GetProviderName() const = 0;

    /// Returns true if the required client executable/CLI is installed and accessible on PATH.
    virtual bool IsInstalled() const = 0;

    /// Capability queries so UI can cleanly adapt across Git, Local VCS, Perforce, SVN, etc.
    virtual bool SupportsRemotes() const { return true; }
    virtual bool SupportsBranches() const { return true; }
    virtual bool SupportsStash() const { return true; }
    virtual bool SupportsCommitRestore() const { return false; }

    /// Checks synchronously if the given directory path is an active repository for this VCS.
    virtual bool IsRepository(const TEString &repoPath) const = 0;

    /// Asynchronously initializes a new repository at the given directory path.
    virtual void InitializeRepositoryAsync(const TEString &repoPath,
                                           TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously queries current repository status (branches, ahead/behind, modified files).
    virtual void GetStatusAsync(const TEString &repoPath,
                                TEFunction<void(const TEResult<VCSStatusResult, TEString> &)> callback) = 0;

    /// Asynchronously stages the given list of relative file paths.
    virtual void StageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                 TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously unstages the given list of relative file paths.
    virtual void UnstageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                   TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously discards working tree changes for the given list of relative file paths.
    virtual void DiscardFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                   TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously creates a commit with the staged changes.
    virtual void CommitAsync(const TEString &repoPath, const TEString &message,
                             TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously fetches updates from configured remotes.
    virtual void FetchAsync(const TEString &repoPath, TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously pulls updates from the specified remote and branch.
    virtual void PullAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                           TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously pushes committed changes to the specified remote and branch.
    virtual void PushAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                           TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously saves uncommitted changes into a temporary stash.
    virtual void StashSaveAsync(const TEString &repoPath, const TEString &message,
                                TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously pops the top stash onto the working directory.
    virtual void StashPopAsync(const TEString &repoPath,
                               TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously queries recent commit log history.
    virtual void GetLogAsync(const TEString &repoPath, int32_t maxCount,
                             TEFunction<void(const TEResult<TEArray<VCSCommitInfo>, TEString> &)> callback) = 0;

    /// Asynchronously computes unified diff for the given file path.
    virtual void GetDiffAsync(const TEString &repoPath, const TEString &filePath, bool staged,
                              TEFunction<void(const TEResult<VCSFileDiff, TEString> &)> callback) = 0;

    /// Asynchronously queries all available local and remote branches.
    virtual void GetBranchesAsync(const TEString &repoPath,
                                  TEFunction<void(const TEResult<TEArray<VCSBranchInfo>, TEString> &)> callback) = 0;

    /// Asynchronously creates a new branch.
    virtual void CreateBranchAsync(const TEString &repoPath, const TEString &branchName,
                                   TEFunction<void(bool success, const TEString &err)> callback) = 0;

    /// Asynchronously checks out / switches to an existing branch.
    virtual void SwitchBranchAsync(const TEString &repoPath, const TEString &branchName,
                                   TEFunction<void(bool success, const TEString &err)> callback) = 0;
};
