#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

// ==============================================================================
// Local History Snapshot Data Structures
// ==============================================================================

/// Trigger reason for creating a local history shadow snapshot.
enum class ESnapshotTrigger : uint8_t
{
    ManualSave = 0,   // User manually saved file/scene (Ctrl+S)
    AutoInterval,     // Automatic periodic background snapshot
    PreGitOperation,  // Automatic safety snapshot prior to pull/checkout/stash
    ExternalChange    // File changed on disk from external source
};

/// Represents an individual immutable snapshot entry inside .te/history/
struct LocalSnapshotEntry
{
    TEString SnapshotId;       // Unique ID based on timestamp and hash
    TEString FileRelativePath; // Path relative to project root (e.g. "Assets/Scenes/Main.tescene")
    TEString SnapshotFilePath; // Absolute or relative path inside .te/history/
    uint64_t Timestamp = 0;    // Unix timestamp (ms or sec)
    uint64_t FileSizeBytes = 0;// Size in bytes of snapshot file
    ESnapshotTrigger Trigger = ESnapshotTrigger::ManualSave;
    TEString Label;            // User or system description
    TEString ContentHash;      // Content hash for deduplication
};
