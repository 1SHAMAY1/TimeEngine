#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"

// ==============================================================================
// Local History & Local VCS Data Structures
// ==============================================================================

/// Trigger reason for creating a local history shadow snapshot.
enum class ESnapshotTrigger : uint8_t
{
    ManualSave = 0,  // User manually saved file/scene (Ctrl+S)
    AutoInterval,    // Automatic periodic background snapshot
    PreGitOperation, // Automatic safety snapshot prior to pull/checkout/stash/restore
    ExternalChange,  // File changed on disk from external source
    LocalCommit      // Snapshot captured as part of a Local VCS commit checkpoint
};

/// Represents an individual immutable snapshot entry inside .te/history/
struct LocalSnapshotEntry
{
    TEString SnapshotId;        // Unique ID based on timestamp and hash
    TEString FileRelativePath;  // Path relative to project root (e.g. "Assets/Scenes/Main.teasset")
    TEString SnapshotFilePath;  // Absolute path inside .te/history/
    uint64_t Timestamp = 0;     // Unix epoch timestamp in milliseconds
    uint64_t FileSizeBytes = 0; // Size in bytes of snapshot file
    ESnapshotTrigger Trigger = ESnapshotTrigger::ManualSave;
    TEString Label;       // User or system description
    TEString ContentHash; // Content hash for deduplication
};

/// Represents a multi-file checkpoint commit stored in .te/history/commits.manifest
struct LocalCommitEntry
{
    TEString CommitId;
    TEString ShortId;
    uint64_t Timestamp = 0; // Unix epoch timestamp in milliseconds
    TEString Author;
    TEString Message;
    TEString ParentId;
    TEMap<TEString, TEString> FileHashes;    // relativePath -> contentHash
    TEMap<TEString, TEString> FileSnapshots; // relativePath -> snapshot path relative to .te/history/
};

/// Status comparison of a single workspace file against the latest Local VCS commit.
struct LocalWorkspaceFileStatus
{
    TEString RelativePath;
    bool ExistsInWorking = false;
    bool ExistsInHead = false;
    bool IsStaged = false;
    TEString WorkingHash;
    TEString HeadHash;
};
