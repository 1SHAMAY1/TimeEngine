#pragma once
#include "PreRequisites.h"
#include "LocalHistoryTypes.hpp"
#include "VCSTypes.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEDelegate.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEThreading.hpp"

// ==============================================================================
// LocalHistoryManager - Local Shadow History, Time Machine & Local VCS Store
// ==============================================================================

class TE_API LocalHistoryManager
{
public:
    LocalHistoryManager() = default;
    ~LocalHistoryManager() = default;

    static LocalHistoryManager &Get();
    static void SetActiveInstance(LocalHistoryManager *instance);

    void Init(const TEString &projectRoot);
    void Shutdown();
    void Tick(float deltaTime);

    // Path & Time Helpers
    TEString NormalizeRelativePath(const TEString &filePath) const;
    bool IsIgnoredRelativePath(const TEString &relativePath) const;
    static TEString FormatTimestampReadable(uint64_t timestampMs);
    static uint64_t GetUnixTimeMs();

    // Shadow Snapshot History (.te/history/)
    bool CreateSnapshot(const TEString &filePath, ESnapshotTrigger trigger = ESnapshotTrigger::ManualSave,
                        const TEString &label = "");
    TEArray<LocalSnapshotEntry> GetFileHistory(const TEString &filePath) const;
    TEArray<TEString> GetTrackedFiles() const;
    bool RestoreSnapshot(const LocalSnapshotEntry &entry);
    bool ReadSnapshotContent(const LocalSnapshotEntry &entry, TEString &outText, bool &outIsBinary) const;
    void PruneHistory(uint32_t maxDaysRetention = 30, size_t maxSnapshotsPerFile = 50);
    void ClearHistory();

    // First-Class Local VCS Repository (.te/history/commits.manifest)
    bool InitializeLocalRepository();
    bool IsLocalRepository() const;
    static bool IsLocalRepositoryAtPath(const TEString &projectRoot);
    void ScanWorkspaceFiles(TEArray<TEString> &outRelativePaths) const;
    TEArray<LocalWorkspaceFileStatus> ComputeWorkspaceStatus() const;
    bool StageFiles(const TEArray<TEString> &relativePaths);
    bool UnstageFiles(const TEArray<TEString> &relativePaths);
    TEArray<TEString> GetStagedFiles() const;
    bool DiscardFiles(const TEArray<TEString> &relativePaths, TEString &outError);
    bool CreateLocalCommit(const TEString &message, const TEString &author, TEString &outCommitId, TEString &outError);
    TEArray<LocalCommitEntry> GetCommits(int32_t maxCount = 50) const;
    bool GetHeadCommitFileContent(const TEString &relativePath, TEString &outText, bool &outIsBinary,
                                  bool &outExists) const;
    bool RestoreFileFromCommit(const TEString &relativePath, const TEString &commitId, TEString &outError);
    bool RestoreCommitCheckpoint(const TEString &commitId, TEString &outError);
    bool ComputeDiffAgainstHead(const TEString &filePath, bool staged, VCSFileDiff &outDiff, TEString &outError) const;
    static VCSFileDiff ComputeLineDiff(const TEString &oldText, const TEString &newText, const TEString &filePath,
                                       bool isNewFile = false, bool isDeletedFile = false);

    // Auto-Snapshot Configuration
    void SetAutoSnapshotIntervalSeconds(uint32_t seconds) { m_AutoIntervalSeconds = seconds; }
    uint32_t GetAutoSnapshotIntervalSeconds() const { return m_AutoIntervalSeconds; }
    void SetAutoSnapshotCallback(TEFunction<void()> callback);

    const TEString &GetProjectRoot() const { return m_ProjectRoot; }
    const TEString &GetHistoryRoot() const { return m_HistoryRoot; }

    /// Event fired when a new snapshot is recorded.
    TEDelegate<void(const LocalSnapshotEntry &)> OnSnapshotCreated;

    /// Event fired when a snapshot is restored.
    TEDelegate<void(const LocalSnapshotEntry &)> OnSnapshotRestored;

private:
    TEString ComputeFileHash(const TEString &fullPath) const;
    TEString ComputeBytesHash(const TEArray<uint8_t> &bytes) const;
    TEString ComputeTextHash(const TEString &text) const;
    TEString FormatTimestampString(uint64_t timestamp) const;
    void EnsureDirectoryExists(const TEString &dirPath) const;
    void LoadSnapshotManifestUnlocked();
    void SaveSnapshotManifestUnlocked() const;
    void ScanLegacySnapshotsUnlocked();
    void LoadCommitsManifestUnlocked();
    void SaveCommitsManifestUnlocked() const;
    void LoadStagingManifestUnlocked();
    void SaveStagingManifestUnlocked() const;
    bool CreateSnapshotUnlocked(const TEString &normalizedRelPath, ESnapshotTrigger trigger, const TEString &label,
                                LocalSnapshotEntry *outEntry, bool forceReuseIfSameHash);
    TEString GetManifestPath(const TEString &name) const;
    TEString MakeRelativeToHistory(const TEString &absPath) const;
    TEString MakeAbsoluteFromHistory(const TEString &relOrAbsPath) const;
    bool IsSnapshotReferencedByCommitUnlocked(const TEString &snapshotAbsPath) const;

    mutable TEMutex m_Mutex;
    TEString m_ProjectRoot;
    TEString m_HistoryRoot;
    uint32_t m_AutoIntervalSeconds = 300; // 5 minutes
    float m_TimeSinceLastAutoSnapshot = 0.0f;
    TEMap<TEString, TEArray<LocalSnapshotEntry>> m_SnapshotIndex;
    TEArray<LocalCommitEntry> m_Commits; // Newest first
    TESet<TEString> m_StagedPaths;
    TEFunction<void()> m_AutoSnapshotCallback;
    bool m_Initialized = false;
};
