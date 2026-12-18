#pragma once
#include "PreRequisites.h"
#include "LocalHistoryTypes.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEDelegate.hpp"

// ==============================================================================
// LocalHistoryManager - Local Shadow History & Time Machine Subsystem
// ==============================================================================

class TE_API LocalHistoryManager
{
public:
    static LocalHistoryManager &Get();

    void Init(const TEString &projectRoot);
    void Shutdown();
    void Tick(float deltaTime);

    /// Captures a shadow snapshot of the given relative file if content has changed.
    bool CreateSnapshot(const TEString &relativeFilePath, ESnapshotTrigger trigger = ESnapshotTrigger::ManualSave,
                        const TEString &label = "");

    /// Retrieves all historical snapshots for a given relative file path, newest first.
    TEArray<LocalSnapshotEntry> GetFileHistory(const TEString &relativeFilePath) const;

    /// Restores a file from a historical snapshot entry.
    bool RestoreSnapshot(const LocalSnapshotEntry &entry);

    /// Deletes snapshots older than maxDaysRetention and ensures at most maxSnapshotsPerFile per file.
    void PruneHistory(uint32_t maxDaysRetention = 30, size_t maxSnapshotsPerFile = 50);

    /// Clears all stored local history snapshots in .te/history/.
    void ClearHistory();

    /// Sets the interval in seconds for automatic periodic snapshots of open files.
    void SetAutoSnapshotIntervalSeconds(uint32_t seconds) { m_AutoIntervalSeconds = seconds; }
    uint32_t GetAutoSnapshotIntervalSeconds() const { return m_AutoIntervalSeconds; }

    /// Event fired when a new snapshot is recorded.
    TEDelegate<void(const LocalSnapshotEntry &)> OnSnapshotCreated;

    /// Event fired when a snapshot is restored.
    TEDelegate<void(const LocalSnapshotEntry &)> OnSnapshotRestored;

private:
    LocalHistoryManager() = default;
    ~LocalHistoryManager() = default;

    TEString ComputeFileHash(const TEString &fullPath) const;
    TEString FormatTimestampString(uint64_t timestamp) const;
    void EnsureDirectoryExists(const TEString &dirPath) const;

    TEString m_ProjectRoot;
    TEString m_HistoryRoot;
    uint32_t m_AutoIntervalSeconds = 300; // 5 minutes
    float m_TimeSinceLastAutoSnapshot = 0.0f;
    TEMap<TEString, TEArray<LocalSnapshotEntry>> m_SnapshotIndex;
    bool m_Initialized = false;
};
