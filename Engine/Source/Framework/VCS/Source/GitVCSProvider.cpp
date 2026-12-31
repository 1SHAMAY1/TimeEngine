#include "PreRequisites.h"
#include "GitVCSProvider.hpp"
#include "LocalHistoryManager.hpp"
#include "Threading/TaskSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

GitVCSProvider::GitVCSProvider() {}

bool GitVCSProvider::IsInstalled() const
{
    TELockGuard<TEMutex> lock(m_InstallMutex);
    if (m_IsInstalledCached)
        return m_IsInstalledValue;

    int exitCode = 0;
    TEString stdOut, stdErr;
    PlatformUtils::ExecuteProcess("git --version", "", exitCode, stdOut, stdErr);
    m_IsInstalledValue = (exitCode == 0 && stdOut.Contains("git version"));
    m_IsInstalledCached = true;
    return m_IsInstalledValue;
}

bool GitVCSProvider::IsRepository(const TEString &repoPath) const
{
    if (repoPath.IsEmpty() || !TEFileSystem::Exists(repoPath))
        return false;

    // Must have direct .git folder or file (submodules / worktrees)
    TEString dotGit = repoPath + "/.git";
    if (!TEFileSystem::Exists(dotGit))
        return false;

    int exitCode = 0;
    TEString stdOut, stdErr;
    PlatformUtils::ExecuteProcess("git rev-parse --show-toplevel", repoPath, exitCode, stdOut, stdErr);
    if (exitCode != 0)
        return false;

    TEString toplevel = stdOut.Trim();
    toplevel.ReplaceInline("\\", "/");
    TEString normalizedRepo = repoPath;
    normalizedRepo.ReplaceInline("\\", "/");

    while (toplevel.EndsWith("/"))
        toplevel = toplevel.Substr(0, toplevel.Length() - 1);
    while (normalizedRepo.EndsWith("/"))
        normalizedRepo = normalizedRepo.Substr(0, normalizedRepo.Length() - 1);

    return normalizedRepo.Equals(toplevel, ESearchCase::IgnoreCase);
}

void GitVCSProvider::InitializeRepositoryAsync(const TEString &repoPath,
                                               TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, callback]()
                       {
                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess("git init", repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                           {
                               callback(ok, ok ? "" : stdErr);
                           }
                       });
}

void GitVCSProvider::GetStatusAsync(const TEString &repoPath,
                                    TEFunction<void(const TEResult<VCSStatusResult, TEString> &)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [this, repoPath, callback]()
                       {
                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess("git status --porcelain=v2 --branch", repoPath, exitCode,
                                                         stdOut, stdErr);

                           if (exitCode != 0)
                           {
                               if (callback)
                                   callback(TEResult<VCSStatusResult, TEString>::Err(stdErr));
                               return;
                           }

                           VCSStatusResult status = ParsePorcelainV2(stdOut);
                           status.IsRepository = true;
                           status.ProviderType = EVCSProviderType::Git;

                           if (callback)
                               callback(TEResult<VCSStatusResult, TEString>::Ok(status));
                       });
}

void GitVCSProvider::StageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                     TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, relativePaths, callback]()
                       {
                           TEString cmd = "git add";
                           if (relativePaths.Num() == 0)
                           {
                               cmd += " -A";
                           }
                           else
                           {
                               for (size_t i = 0; i < relativePaths.Num(); ++i)
                               {
                                   cmd += " \"" + relativePaths[i] + "\"";
                               }
                           }

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::UnstageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                       TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, relativePaths, callback]()
                       {
                           TEString cmd = "git restore --staged";
                           if (relativePaths.Num() == 0)
                           {
                               cmd += " .";
                           }
                           else
                           {
                               for (size_t i = 0; i < relativePaths.Num(); ++i)
                               {
                                   cmd += " \"" + relativePaths[i] + "\"";
                               }
                           }

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::DiscardFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                       TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, relativePaths, callback]()
                       {
                           TEString cmd = "git restore";
                           if (relativePaths.Num() == 0)
                           {
                               cmd += " .";
                           }
                           else
                           {
                               for (size_t i = 0; i < relativePaths.Num(); ++i)
                               {
                                   cmd += " \"" + relativePaths[i] + "\"";
                               }
                           }

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::CommitAsync(const TEString &repoPath, const TEString &message,
                                 TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, message, callback]()
                       {
                           TEString safeMsg = message;
                           safeMsg.ReplaceInline("\"", "\\\"");
                           TEString cmd = "git commit -m \"" + safeMsg + "\"";

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::FetchAsync(const TEString &repoPath, TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, callback]()
                       {
                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess("git fetch --all --prune", repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::PullAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                               TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, remote, branch, callback]()
                       {
                           TEString cmd = "git pull";
                           if (!remote.IsEmpty())
                               cmd += " " + remote;
                           if (!branch.IsEmpty())
                               cmd += " " + branch;

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::PushAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                               TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, remote, branch, callback]()
                       {
                           TEString cmd = "git push";
                           if (!remote.IsEmpty())
                               cmd += " " + remote;
                           if (!branch.IsEmpty())
                               cmd += " " + branch;

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::StashSaveAsync(const TEString &repoPath, const TEString &message,
                                    TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, message, callback]()
                       {
                           TEString cmd = "git stash push";
                           if (!message.IsEmpty())
                           {
                               TEString safeMsg = message;
                               safeMsg.ReplaceInline("\"", "\\\"");
                               cmd += " -m \"" + safeMsg + "\"";
                           }

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::StashPopAsync(const TEString &repoPath,
                                   TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, callback]()
                       {
                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess("git stash pop", repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::GetLogAsync(const TEString &repoPath, int32_t maxCount,
                                 TEFunction<void(const TEResult<TEArray<VCSCommitInfo>, TEString> &)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [this, repoPath, maxCount, callback]()
                       {
                           int count = (maxCount > 0) ? maxCount : 50;
                           TEString cmd =
                               "git log --pretty=format:\"%H|%h|%an|%ae|%ct|%s|%P\" -n " + TEString::FromInt(count);

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);

                           if (exitCode != 0)
                           {
                               if (callback)
                                   callback(TEResult<TEArray<VCSCommitInfo>, TEString>::Err(stdErr));
                               return;
                           }

                           TEArray<VCSCommitInfo> commits = ParseGitLog(stdOut);
                           if (callback)
                               callback(TEResult<TEArray<VCSCommitInfo>, TEString>::Ok(commits));
                       });
}

void GitVCSProvider::GetDiffAsync(const TEString &repoPath, const TEString &filePath, bool staged,
                                  TEFunction<void(const TEResult<VCSFileDiff, TEString> &)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [this, repoPath, filePath, staged, callback]()
                       {
                           TEString cmd = "git diff --unified=3";
                           if (staged)
                               cmd += " --staged";
                           if (!filePath.IsEmpty())
                               cmd += " -- \"" + filePath + "\"";

                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);

                           if (exitCode != 0)
                           {
                               if (callback)
                                   callback(TEResult<VCSFileDiff, TEString>::Err(stdErr));
                               return;
                           }

                           VCSFileDiff diff = ParseGitDiff(stdOut, filePath);

                           // Synthesize addition preview for untracked files (git diff omits them)
                           if (diff.Hunks.IsEmpty() && !diff.IsBinary && !filePath.IsEmpty())
                           {
                               int trackedCode = 0;
                               TEString lsOut, lsErr;
                               PlatformUtils::ExecuteProcess("git ls-files --error-unmatch -- \"" + filePath + "\"",
                                                             repoPath, trackedCode, lsOut, lsErr);
                               if (trackedCode != 0)
                               {
                                   TEString fullPath = repoPath + "/" + filePath;
                                   if (TEFileSystem::Exists(fullPath) && !TEFileSystem::IsDirectory(fullPath))
                                   {
                                       TEArray<uint8_t> bytes = TEFileSystem::ReadAllBytes(fullPath);
                                       bool isBinary = false;
                                       const size_t checkLen = (bytes.Num() < 8192u) ? bytes.Num() : 8192u;
                                       for (size_t i = 0; i < checkLen; ++i)
                                       {
                                           if (bytes[i] == 0)
                                           {
                                               isBinary = true;
                                               break;
                                           }
                                       }
                                       if (isBinary)
                                       {
                                           diff.IsBinary = true;
                                           diff.IsNewFile = true;
                                       }
                                       else
                                       {
                                           TEString text(reinterpret_cast<const char *>(bytes.Data()), bytes.Num());
                                           diff = LocalHistoryManager::ComputeLineDiff("", text, filePath, true, false);
                                       }
                                   }
                               }
                           }

                           if (callback)
                               callback(TEResult<VCSFileDiff, TEString>::Ok(diff));
                       });
}

void GitVCSProvider::GetBranchesAsync(const TEString &repoPath,
                                      TEFunction<void(const TEResult<TEArray<VCSBranchInfo>, TEString> &)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [this, repoPath, callback]()
                       {
                           TEString cmd = "git branch -a --format=\"%(refname:short)|%(upstream:short)|%(HEAD)\"";
                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);

                           if (exitCode != 0)
                           {
                               if (callback)
                                   callback(TEResult<TEArray<VCSBranchInfo>, TEString>::Err(stdErr));
                               return;
                           }

                           TEArray<VCSBranchInfo> branches = ParseGitBranches(stdOut);
                           if (callback)
                               callback(TEResult<TEArray<VCSBranchInfo>, TEString>::Ok(branches));
                       });
}

void GitVCSProvider::CreateBranchAsync(const TEString &repoPath, const TEString &branchName,
                                       TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, branchName, callback]()
                       {
                           TEString cmd = "git checkout -b \"" + branchName + "\"";
                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

void GitVCSProvider::SwitchBranchAsync(const TEString &repoPath, const TEString &branchName,
                                       TEFunction<void(bool success, const TEString &err)> callback)
{
    TaskSystem::Submit(TaskType::CALC,
                       [repoPath, branchName, callback]()
                       {
                           TEString cmd = "git checkout \"" + branchName + "\"";
                           int exitCode = 0;
                           TEString stdOut, stdErr;
                           PlatformUtils::ExecuteProcess(cmd, repoPath, exitCode, stdOut, stdErr);
                           bool ok = (exitCode == 0);
                           if (callback)
                               callback(ok, ok ? "" : stdErr);
                       });
}

// -----------------------------------------------------------------------------
// Pure TEString Parsing Logic (Zero STL string/stringstream/getline)
// -----------------------------------------------------------------------------

static EVCSFileStatus CharToStatus(char c)
{
    switch (c)
    {
    case 'M':
        return EVCSFileStatus::Modified;
    case 'A':
        return EVCSFileStatus::Added;
    case 'D':
        return EVCSFileStatus::Deleted;
    case 'R':
        return EVCSFileStatus::Renamed;
    case '?':
        return EVCSFileStatus::Untracked;
    case 'U':
        return EVCSFileStatus::Conflicted;
    case '!':
        return EVCSFileStatus::Ignored;
    default:
        return EVCSFileStatus::Unmodified;
    }
}

VCSStatusResult GitVCSProvider::ParsePorcelainV2(const TEString &output)
{
    VCSStatusResult result;
    result.IsRepository = true;
    result.ProviderType = EVCSProviderType::Git;

    TEArray<TEString> lines = output.Split('\n');
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.IsEmpty())
            continue;

        if (line.StartsWith("# branch.head "))
        {
            result.CurrentBranch = line.Mid(14).Trim();
        }
        else if (line.StartsWith("# branch.upstream "))
        {
            result.UpstreamBranch = line.Mid(18).Trim();
        }
        else if (line.StartsWith("# branch.ab "))
        {
            TEArray<TEString> parts = line.Mid(12).Trim().Split(' ');
            if (parts.Num() >= 2)
            {
                result.AheadCount = parts[0].ToInt();
                result.BehindCount = -parts[1].ToInt();
            }
        }
        else if (line.StartsWith("1 ") || line.StartsWith("2 "))
        {
            TEArray<TEString> tokens = line.Split(' ');
            if (tokens.Num() >= 9)
            {
                VCSFileItem item;
                TEString xy = tokens[1];
                item.RelativePath = tokens[8];
                for (size_t t = 9; t < tokens.Num(); ++t)
                {
                    item.RelativePath += " " + tokens[t];
                }

                if (xy.Len() >= 2)
                {
                    item.StagedStatus = CharToStatus(xy[0]);
                    item.WorkingStatus = CharToStatus(xy[1]);
                    item.IsStaged = (item.StagedStatus != EVCSFileStatus::Unmodified &&
                                     item.StagedStatus != EVCSFileStatus::Untracked);
                }
                result.ChangedFiles.Add(item);
            }
        }
        else if (line.StartsWith("? "))
        {
            VCSFileItem item;
            item.RelativePath = line.Mid(2).Trim();
            item.WorkingStatus = EVCSFileStatus::Untracked;
            item.StagedStatus = EVCSFileStatus::Unmodified;
            item.IsStaged = false;
            result.ChangedFiles.Add(item);
        }
        else if (line.StartsWith("u "))
        {
            TEArray<TEString> tokens = line.Split(' ');
            if (tokens.Num() >= 11)
            {
                VCSFileItem item;
                item.RelativePath = tokens[10];
                item.WorkingStatus = EVCSFileStatus::Conflicted;
                item.IsConflicted = true;
                result.ChangedFiles.Add(item);
            }
        }
    }

    return result;
}

TEArray<VCSCommitInfo> GitVCSProvider::ParseGitLog(const TEString &output)
{
    TEArray<VCSCommitInfo> commits;
    TEArray<TEString> lines = output.Split('\n');

    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.IsEmpty())
            continue;

        TEArray<TEString> parts = line.Split('|');
        if (parts.Num() >= 6)
        {
            VCSCommitInfo info;
            info.CommitHash = parts[0];
            info.ShortHash = parts[1];
            info.Author = parts[2];
            info.Email = parts[3];
            info.Timestamp = static_cast<uint64_t>(parts[4].ToInt64());
            info.Message = parts[5];

            if (parts.Num() >= 7 && !parts[6].IsEmpty())
            {
                info.ParentHashes = parts[6].Split(' ');
            }

            commits.Add(info);
        }
    }

    return commits;
}

VCSFileDiff GitVCSProvider::ParseGitDiff(const TEString &output, const TEString &filePath)
{
    VCSFileDiff fileDiff;
    fileDiff.FilePath = filePath;

    TEArray<TEString> lines = output.Split('\n');
    VCSDiffHunk currentHunk;
    bool inHunk = false;
    int currentOldLine = 0;
    int currentNewLine = 0;

    for (size_t i = 0; i < lines.Num(); ++i)
    {
        const TEString &line = lines[i];

        if (line.StartsWith("Binary files "))
        {
            fileDiff.IsBinary = true;
            break;
        }
        else if (line.StartsWith("@@ "))
        {
            if (inHunk)
            {
                fileDiff.Hunks.Add(currentHunk);
                currentHunk = VCSDiffHunk();
            }

            inHunk = true;
            currentHunk.Header = line;

            int minusIdx = line.Find("-");
            int plusIdx = line.Find("+");
            if (minusIdx != -1 && plusIdx != -1)
            {
                int endOldIdx = line.Find(" ", plusIdx);
                TEString oldRange = line.Mid(minusIdx + 1, plusIdx - minusIdx - 2);
                TEArray<TEString> oldParts = oldRange.Split(',');
                currentHunk.OldStart = oldParts[0].ToInt();
                currentHunk.OldCount = (oldParts.Num() > 1) ? oldParts[1].ToInt() : 1;

                TEString newRange = line.Mid(plusIdx + 1, (endOldIdx != -1) ? (endOldIdx - plusIdx - 1) : 100);
                int atAtIdx = newRange.Find(" @@");
                if (atAtIdx != -1)
                    newRange = newRange.Left(atAtIdx);
                TEArray<TEString> newParts = newRange.Split(',');
                currentHunk.NewStart = newParts[0].ToInt();
                currentHunk.NewCount = (newParts.Num() > 1) ? newParts[1].ToInt() : 1;

                currentOldLine = currentHunk.OldStart;
                currentNewLine = currentHunk.NewStart;
            }
        }
        else if (inHunk)
        {
            if (line.IsEmpty())
                continue;

            VCSDiffLine diffLine;
            char op = line[0];
            diffLine.Content = line.Mid(1);

            if (op == '+')
            {
                diffLine.Type = EVCSDiffLineType::Addition;
                diffLine.NewLineNumber = currentNewLine++;
            }
            else if (op == '-')
            {
                diffLine.Type = EVCSDiffLineType::Deletion;
                diffLine.OldLineNumber = currentOldLine++;
            }
            else
            {
                diffLine.Type = EVCSDiffLineType::Context;
                diffLine.OldLineNumber = currentOldLine++;
                diffLine.NewLineNumber = currentNewLine++;
            }

            currentHunk.Lines.Add(diffLine);
        }
    }

    if (inHunk)
    {
        fileDiff.Hunks.Add(currentHunk);
    }

    return fileDiff;
}

TEArray<VCSBranchInfo> GitVCSProvider::ParseGitBranches(const TEString &output)
{
    TEArray<VCSBranchInfo> branches;
    TEArray<TEString> lines = output.Split('\n');

    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.IsEmpty())
            continue;

        TEArray<TEString> parts = line.Split('|');
        if (parts.Num() >= 3)
        {
            VCSBranchInfo info;
            info.Name = parts[0];
            info.Upstream = parts[1];
            info.IsCurrent = (parts[2] == "*" || parts[2] == "+");
            info.IsRemote = (parts[0].StartsWith("origin/") || parts[0].StartsWith("remotes/"));
            branches.Add(info);
        }
    }

    return branches;
}
