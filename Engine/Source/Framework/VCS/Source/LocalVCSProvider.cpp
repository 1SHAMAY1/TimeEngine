#include "PreRequisites.h"
#include "LocalVCSProvider.hpp"
#include "LocalHistoryManager.hpp"
#include "Threading/TaskSystem.hpp"
#include "Utils/TEFileSystem.hpp"

static bool MatchesProjectRoot(const LocalHistoryManager &mgr, const TEString &repoPath)
{
    TEString a = repoPath;
    a.ReplaceInline("\\", "/");
    while (a.Length() > 1 && a.EndsWith("/"))
        a = a.Substr(0, a.Length() - 1);

    TEString b = mgr.GetProjectRoot();
    b.ReplaceInline("\\", "/");
    while (b.Length() > 1 && b.EndsWith("/"))
        b = b.Substr(0, b.Length() - 1);

    return !b.IsEmpty() && a.Equals(b, ESearchCase::IgnoreCase);
}

static LocalHistoryManager *ResolveStore(const TEString &repoPath, LocalHistoryManager &scratch)
{
    LocalHistoryManager &active = LocalHistoryManager::Get();
    if (MatchesProjectRoot(active, repoPath))
        return &active;
    scratch.Init(repoPath);
    return &scratch;
}

bool LocalVCSProvider::IsRepository(const TEString &repoPath) const
{
    return LocalHistoryManager::IsLocalRepositoryAtPath(repoPath);
}

void LocalVCSProvider::InitializeRepositoryAsync(const TEString &repoPath,
                                                 TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           const bool ok = store->InitializeLocalRepository();
                           if (callback)
                               callback(ok,
                                        ok ? TEString("") : TEString("Failed to initialize Local VCS in .te/history/"));
                       });
}

void LocalVCSProvider::GetStatusAsync(const TEString &repoPath,
                                      TEFunction<void(const TEResult<VCSStatusResult, TEString> &)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           if (!store->IsLocalRepository())
                           {
                               if (callback)
                                   callback(TEResult<VCSStatusResult, TEString>::Err("Not a Local VCS repository."));
                               return;
                           }

                           VCSStatusResult status;
                           status.IsRepository = true;
                           status.ProviderType = EVCSProviderType::Local;
                           status.CurrentBranch = "local";

                           const TEArray<LocalWorkspaceFileStatus> ws = store->ComputeWorkspaceStatus();
                           for (size_t i = 0; i < ws.Num(); ++i)
                           {
                               const LocalWorkspaceFileStatus &f = ws[i];
                               VCSFileItem item;
                               item.RelativePath = f.RelativePath;
                               item.IsStaged = f.IsStaged;

                               if (!f.ExistsInHead && f.ExistsInWorking)
                               {
                                   item.WorkingStatus = EVCSFileStatus::Untracked;
                                   item.StagedStatus = f.IsStaged ? EVCSFileStatus::Added : EVCSFileStatus::Unmodified;
                               }
                               else if (f.ExistsInHead && !f.ExistsInWorking)
                               {
                                   item.WorkingStatus = EVCSFileStatus::Deleted;
                                   item.StagedStatus =
                                       f.IsStaged ? EVCSFileStatus::Deleted : EVCSFileStatus::Unmodified;
                               }
                               else
                               {
                                   item.WorkingStatus = EVCSFileStatus::Modified;
                                   item.StagedStatus =
                                       f.IsStaged ? EVCSFileStatus::Modified : EVCSFileStatus::Unmodified;
                               }

                               status.ChangedFiles.Add(TEMove(item));
                           }

                           if (callback)
                               callback(TEResult<VCSStatusResult, TEString>::Ok(status));
                       });
}

void LocalVCSProvider::StageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                       TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, relativePaths, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           const bool ok = store->StageFiles(relativePaths);
                           if (callback)
                               callback(ok, ok ? TEString("") : TEString("Failed to stage local files."));
                       });
}

void LocalVCSProvider::UnstageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                         TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, relativePaths, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           const bool ok = store->UnstageFiles(relativePaths);
                           if (callback)
                               callback(ok, ok ? TEString("") : TEString("Failed to unstage local files."));
                       });
}

void LocalVCSProvider::DiscardFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                         TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, relativePaths, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           TEString err;
                           const bool ok = store->DiscardFiles(relativePaths, err);
                           if (callback)
                               callback(ok, err);
                       });
}

void LocalVCSProvider::CommitAsync(const TEString &repoPath, const TEString &message,
                                   TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, message, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           TEString commitId;
                           TEString err;
                           const bool ok = store->CreateLocalCommit(message, "Local User", commitId, err);
                           if (callback)
                               callback(ok, err);
                       });
}

void LocalVCSProvider::FetchAsync(const TEString &, TEFunction<void(bool, const TEString &)> callback)
{
    if (callback)
        callback(false, "Remotes are not supported by Local VCS. Migrate to Git for Fetch/Pull/Push.");
}

void LocalVCSProvider::PullAsync(const TEString &, const TEString &, const TEString &,
                                 TEFunction<void(bool, const TEString &)> callback)
{
    if (callback)
        callback(false, "Remotes are not supported by Local VCS. Migrate to Git for Fetch/Pull/Push.");
}

void LocalVCSProvider::PushAsync(const TEString &, const TEString &, const TEString &,
                                 TEFunction<void(bool, const TEString &)> callback)
{
    if (callback)
        callback(false, "Remotes are not supported by Local VCS. Migrate to Git for Fetch/Pull/Push.");
}

void LocalVCSProvider::StashSaveAsync(const TEString &, const TEString &,
                                      TEFunction<void(bool, const TEString &)> callback)
{
    if (callback)
        callback(false, "Stash is not supported by Local VCS. Create a local checkpoint commit instead.");
}

void LocalVCSProvider::StashPopAsync(const TEString &, TEFunction<void(bool, const TEString &)> callback)
{
    if (callback)
        callback(false, "Stash is not supported by Local VCS.");
}

void LocalVCSProvider::GetLogAsync(const TEString &repoPath, int32_t maxCount,
                                   TEFunction<void(const TEResult<TEArray<VCSCommitInfo>, TEString> &)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, maxCount, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           const TEArray<LocalCommitEntry> localCommits = store->GetCommits(maxCount);

                           TEArray<VCSCommitInfo> out;
                           out.Reserve(localCommits.Num());
                           for (size_t i = 0; i < localCommits.Num(); ++i)
                           {
                               const LocalCommitEntry &lc = localCommits[i];
                               VCSCommitInfo info;
                               info.CommitHash = lc.CommitId;
                               info.ShortHash = lc.ShortId;
                               info.Author = lc.Author;
                               info.Timestamp = lc.Timestamp / 1000ULL;
                               info.Message = lc.Message;
                               if (!lc.ParentId.IsEmpty())
                                   info.ParentHashes.Add(lc.ParentId);
                               out.Add(TEMove(info));
                           }

                           if (callback)
                               callback(TEResult<TEArray<VCSCommitInfo>, TEString>::Ok(out));
                       });
}

void LocalVCSProvider::GetDiffAsync(const TEString &repoPath, const TEString &filePath, bool staged,
                                    TEFunction<void(const TEResult<VCSFileDiff, TEString> &)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, filePath, staged, callback]()
                       {
                           LocalHistoryManager scratch;
                           LocalHistoryManager *store = ResolveStore(repoPath, scratch);
                           VCSFileDiff diff;
                           TEString err;
                           if (store->ComputeDiffAgainstHead(filePath, staged, diff, err))
                           {
                               if (callback)
                                   callback(TEResult<VCSFileDiff, TEString>::Ok(diff));
                           }
                           else
                           {
                               if (callback)
                                   callback(TEResult<VCSFileDiff, TEString>::Err(err));
                           }
                       });
}

void LocalVCSProvider::GetBranchesAsync(const TEString &,
                                        TEFunction<void(const TEResult<TEArray<VCSBranchInfo>, TEString> &)> callback)
{
    TEArray<VCSBranchInfo> branches;
    VCSBranchInfo local;
    local.Name = "local";
    local.IsCurrent = true;
    local.IsRemote = false;
    branches.Add(TEMove(local));
    if (callback)
        callback(TEResult<TEArray<VCSBranchInfo>, TEString>::Ok(branches));
}

void LocalVCSProvider::CreateBranchAsync(const TEString &, const TEString &,
                                         TEFunction<void(bool, const TEString &)> callback)
{
    if (callback)
        callback(false, "Branches are not supported by Local VCS. Migrate to Git for branching.");
}

void LocalVCSProvider::SwitchBranchAsync(const TEString &, const TEString &,
                                         TEFunction<void(bool, const TEString &)> callback)
{
    if (callback)
        callback(false, "Branches are not supported by Local VCS. Migrate to Git for branching.");
}
