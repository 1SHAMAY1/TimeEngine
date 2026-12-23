#include "PreRequisites.h"
#include "VCSTypes.hpp"
#include "IVCSProvider.hpp"
#include "GitVCSProvider.hpp"
#include "LocalHistoryManager.hpp"
#include "VCSManager.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

// -----------------------------------------------------------------------------
// Mock VCS Provider for Testing Multi-Provider Management & Latency
// -----------------------------------------------------------------------------

class MockVCSProvider : public IVCSProvider
{
public:
    EVCSProviderType MockType = EVCSProviderType::Custom;
    TEString MockName = "MockVCS";
    bool Installed = true;
    bool Repo = true;

    virtual EVCSProviderType GetType() const override { return MockType; }
    virtual TEString GetProviderName() const override { return MockName; }
    virtual bool IsInstalled() const override { return Installed; }
    virtual bool IsRepository(const TEString &repoPath) const override { return Repo; }

    virtual void InitializeRepositoryAsync(const TEString &repoPath,
                                           TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void GetStatusAsync(const TEString &repoPath,
                                TEFunction<void(const TEResult<VCSStatusResult, TEString> &)> callback) override
    {
        VCSStatusResult st;
        st.IsRepository = true;
        st.ProviderType = MockType;
        st.CurrentBranch = "feature/mock-branch";
        st.UpstreamBranch = "origin/feature/mock-branch";
        st.AheadCount = 2;
        st.BehindCount = 1;

        VCSFileItem item;
        item.RelativePath = "Assets/Scenes/TestScene.tescene";
        item.WorkingStatus = EVCSFileStatus::Modified;
        item.StagedStatus = EVCSFileStatus::Unmodified;
        item.IsStaged = false;
        st.ChangedFiles.Add(item);

        if (callback)
            callback(TEResult<VCSStatusResult, TEString>::Ok(st));
    }

    virtual void StageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                 TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void UnstageFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                   TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void DiscardFilesAsync(const TEString &repoPath, const TEArray<TEString> &relativePaths,
                                   TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void CommitAsync(const TEString &repoPath, const TEString &message,
                             TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void FetchAsync(const TEString &repoPath, TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void PullAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                           TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void PushAsync(const TEString &repoPath, const TEString &remote, const TEString &branch,
                           TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void StashSaveAsync(const TEString &repoPath, const TEString &message,
                                TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void StashPopAsync(const TEString &repoPath, TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void GetLogAsync(const TEString &repoPath, int32_t maxCount,
                             TEFunction<void(const TEResult<TEArray<VCSCommitInfo>, TEString> &)> callback) override
    {
        TEArray<VCSCommitInfo> commits;
        VCSCommitInfo c;
        c.CommitHash = "abcdef1234567890";
        c.ShortHash = "abcdef1";
        c.Author = "Developer";
        c.Message = "Mock commit message";
        commits.Add(c);
        if (callback)
            callback(TEResult<TEArray<VCSCommitInfo>, TEString>::Ok(commits));
    }

    virtual void GetDiffAsync(const TEString &repoPath, const TEString &filePath, bool staged,
                              TEFunction<void(const TEResult<VCSFileDiff, TEString> &)> callback) override
    {
        VCSFileDiff diff;
        diff.FilePath = filePath;
        VCSDiffHunk hunk;
        hunk.Header = "@@ -1,3 +1,4 @@";
        VCSDiffLine line1;
        line1.Type = EVCSDiffLineType::Context;
        line1.Content = "line 1";
        hunk.Lines.Add(line1);
        VCSDiffLine line2;
        line2.Type = EVCSDiffLineType::Addition;
        line2.Content = "added line";
        hunk.Lines.Add(line2);
        diff.Hunks.Add(hunk);
        if (callback)
            callback(TEResult<VCSFileDiff, TEString>::Ok(diff));
    }

    virtual void
    GetBranchesAsync(const TEString &repoPath,
                     TEFunction<void(const TEResult<TEArray<VCSBranchInfo>, TEString> &)> callback) override
    {
        TEArray<VCSBranchInfo> list;
        VCSBranchInfo b1;
        b1.Name = "main";
        b1.IsCurrent = false;
        list.Add(b1);
        VCSBranchInfo b2;
        b2.Name = "feature/mock-branch";
        b2.IsCurrent = true;
        list.Add(b2);
        if (callback)
            callback(TEResult<TEArray<VCSBranchInfo>, TEString>::Ok(list));
    }

    virtual void CreateBranchAsync(const TEString &repoPath, const TEString &branchName,
                                   TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }

    virtual void SwitchBranchAsync(const TEString &repoPath, const TEString &branchName,
                                   TEFunction<void(bool, const TEString &)> callback) override
    {
        if (callback)
            callback(true, "");
    }
};

// ==============================================================================
// 1. Local History Snapshot Tests
// ==============================================================================

TE_TEST_CASE(VCSSuite, LocalHistory_CreateRetrieveDeduplicateRestore)
{
    TEString testRoot = "Artifacts/TestLocalHistory";
    TEFileSystem::CreateDirectories(testRoot);

    TEString testFileRel = "TestAsset.txt";
    TEString testFileAbs = testRoot + "/" + testFileRel;
    TEFileSystem::WriteAllText(testFileAbs, "Version 1 Content");

    LocalHistoryManager &history = LocalHistoryManager::Get();
    history.Init(testRoot);
    history.ClearHistory();

    // 1. Create first snapshot
    bool created1 = history.CreateSnapshot(testFileRel, ESnapshotTrigger::ManualSave, "Initial save");
    TE_CHECK(created1);

    TEArray<LocalSnapshotEntry> entries = history.GetFileHistory(testFileRel);
    TE_CHECK_EQ(entries.Num(), 1u);
    TE_CHECK_EQ(entries[0].FileRelativePath, testFileRel);
    TE_CHECK_EQ(entries[0].Label, "Initial save");

    // 2. Deduplication check: identical content should not create another snapshot
    bool createdDup = history.CreateSnapshot(testFileRel, ESnapshotTrigger::AutoInterval, "Auto tick");
    TE_CHECK(!createdDup);
    entries = history.GetFileHistory(testFileRel);
    TE_CHECK_EQ(entries.Num(), 1u);

    // 3. Modify content and create second snapshot
    TEFileSystem::WriteAllText(testFileAbs, "Version 2 Content Modified");
    bool created2 = history.CreateSnapshot(testFileRel, ESnapshotTrigger::ManualSave, "Second save");
    TE_CHECK(created2);

    entries = history.GetFileHistory(testFileRel);
    TE_CHECK_EQ(entries.Num(), 2u);
    TE_CHECK_EQ(entries[0].Label, "Second save"); // Newest first

    // 4. Restore snapshot 1
    bool restored = history.RestoreSnapshot(entries[1]);
    TE_CHECK(restored);
    TEString restoredContent = TEFileSystem::ReadAllText(testFileAbs);
    TE_CHECK_EQ(restoredContent, "Version 1 Content");

    // Clean up
    history.ClearHistory();
    history.Shutdown();
    TEFileSystem::RemoveAll(testRoot);
}

// ==============================================================================
// 2. Git Status Porcelain V2 Parser Tests
// ==============================================================================

TE_TEST_CASE(VCSSuite, GitPorcelainV2_Parser)
{
    TEString syntheticPorcelain =
        "# branch.oid a1b2c3d4e5f6\n"
        "# branch.head feature/player-controller\n"
        "# branch.upstream origin/feature/player-controller\n"
        "# branch.ab +3 -1\n"
        "1 .M N... 100644 100644 100644 e69de29bb2d1d6434b8b29ae775ad8c2e48c5391 "
        "e69de29bb2d1d6434b8b29ae775ad8c2e48c5391 Source/Player.cpp\n"
        "1 M. N... 100644 100644 100644 e69de29bb2d1d6434b8b29ae775ad8c2e48c5391 "
        "e69de29bb2d1d6434b8b29ae775ad8c2e48c5391 Source/Player.hpp\n"
        "? Assets/Textures/NewSprite.png\n"
        "u UU N... 100644 100644 100644 100644 e69de29 e69de29 e69de29 Assets/Scenes/Main.tescene\n";

    VCSStatusResult status = GitVCSProvider::ParsePorcelainV2(syntheticPorcelain);

    TE_CHECK(status.IsRepository);
    TE_CHECK_EQ(status.CurrentBranch, "feature/player-controller");
    TE_CHECK_EQ(status.UpstreamBranch, "origin/feature/player-controller");
    TE_CHECK_EQ(status.AheadCount, 3);
    TE_CHECK_EQ(status.BehindCount, 1);
    TE_CHECK_EQ(status.ChangedFiles.Num(), 4u);

    // File 1: Modified in working tree (not staged)
    TE_CHECK_EQ(status.ChangedFiles[0].RelativePath, "Source/Player.cpp");
    TE_CHECK_EQ(static_cast<int>(status.ChangedFiles[0].WorkingStatus), static_cast<int>(EVCSFileStatus::Modified));
    TE_CHECK(!status.ChangedFiles[0].IsStaged);

    // File 2: Staged
    TE_CHECK_EQ(status.ChangedFiles[1].RelativePath, "Source/Player.hpp");
    TE_CHECK_EQ(static_cast<int>(status.ChangedFiles[1].StagedStatus), static_cast<int>(EVCSFileStatus::Modified));
    TE_CHECK(status.ChangedFiles[1].IsStaged);

    // File 3: Untracked
    TE_CHECK_EQ(status.ChangedFiles[2].RelativePath, "Assets/Textures/NewSprite.png");
    TE_CHECK_EQ(static_cast<int>(status.ChangedFiles[2].WorkingStatus), static_cast<int>(EVCSFileStatus::Untracked));

    // File 4: Conflicted
    TE_CHECK_EQ(status.ChangedFiles[3].RelativePath, "Assets/Scenes/Main.tescene");
    TE_CHECK(status.ChangedFiles[3].IsConflicted);
}

// ==============================================================================
// 3. Git Log and Diff Parser Tests
// ==============================================================================

TE_TEST_CASE(VCSSuite, GitLogAndDiff_Parsers)
{
    // Test Git Log Parser
    TEString logOutput =
        "1234567890abcdef1234567890abcdef12345678|1234567|Alice|alice@timeengine.io|1700000000|Implement ECS "
        "Systems|parent1 parent2\n"
        "abcdef1234567890abcdef1234567890abcdef12|abcdef1|Bob|bob@timeengine.io|1699999000|Initial Commit|\n";

    TEArray<VCSCommitInfo> commits = GitVCSProvider::ParseGitLog(logOutput);
    TE_CHECK_EQ(commits.Num(), 2u);
    TE_CHECK_EQ(commits[0].ShortHash, "1234567");
    TE_CHECK_EQ(commits[0].Author, "Alice");
    TE_CHECK_EQ(commits[0].Message, "Implement ECS Systems");
    TE_CHECK_EQ(commits[0].ParentHashes.Num(), 2u);
    TE_CHECK_EQ(commits[1].ParentHashes.Num(), 0u);

    // Test Git Diff Parser
    TEString diffOutput = "diff --git a/Source/Main.cpp b/Source/Main.cpp\n"
                          "--- a/Source/Main.cpp\n"
                          "+++ b/Source/Main.cpp\n"
                          "@@ -10,3 +10,4 @@\n"
                          " int a = 1;\n"
                          "-int b = 2;\n"
                          "+int b = 20;\n"
                          "+int c = 30;\n";

    VCSFileDiff diff = GitVCSProvider::ParseGitDiff(diffOutput, "Source/Main.cpp");
    TE_CHECK_EQ(diff.FilePath, "Source/Main.cpp");
    TE_CHECK(!diff.IsBinary);
    TE_CHECK_EQ(diff.Hunks.Num(), 1u);
    TE_CHECK_EQ(diff.Hunks[0].Lines.Num(), 4u);
    TE_CHECK_EQ(static_cast<int>(diff.Hunks[0].Lines[0].Type), static_cast<int>(EVCSDiffLineType::Context));
    TE_CHECK_EQ(static_cast<int>(diff.Hunks[0].Lines[1].Type), static_cast<int>(EVCSDiffLineType::Deletion));
    TE_CHECK_EQ(static_cast<int>(diff.Hunks[0].Lines[2].Type), static_cast<int>(EVCSDiffLineType::Addition));
    TE_CHECK_EQ(static_cast<int>(diff.Hunks[0].Lines[3].Type), static_cast<int>(EVCSDiffLineType::Addition));
}

// ==============================================================================
// 4. VCS Manager Multi-Provider Registry & Delegates Tests
// ==============================================================================

TE_TEST_CASE(VCSSuite, VCSManager_MultiProviderRegistry)
{
    VCSManager &mgr = VCSManager::Get();
    mgr.Init("Artifacts/TestVCSManager");

    auto mockGit = CreateRef<MockVCSProvider>();
    mockGit->MockType = EVCSProviderType::Git;
    mockGit->MockName = "Mock Git";

    auto mockSVN = CreateRef<MockVCSProvider>();
    mockSVN->MockType = EVCSProviderType::Subversion;
    mockSVN->MockName = "Mock SVN";

    mgr.RegisterProvider(mockGit);
    mgr.RegisterProvider(mockSVN);

    TEArray<TERef<IVCSProvider>> providers = mgr.GetAvailableProviders();
    TE_CHECK(providers.Num() >= 2);

    // Switch active provider
    mgr.SetActiveProvider(EVCSProviderType::Subversion);
    IVCSProvider *active = mgr.GetActiveProvider();
    TE_CHECK(active != nullptr);
    TE_CHECK_EQ(active->GetProviderName(), "Mock SVN");

    mgr.Shutdown();
}
