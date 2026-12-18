#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

// ==============================================================================
// Version Control System (VCS) Data Types & Structures
// ==============================================================================

/// High-level VCS status for individual working tree / index files.
enum class EVCSFileStatus : uint8_t
{
    Unmodified = 0,
    Modified,
    Added,
    Deleted,
    Renamed,
    Untracked,
    Conflicted,
    Ignored
};

/// Type of Version Control backend provider.
enum class EVCSProviderType : uint8_t
{
    None = 0,
    Git,
    Perforce,
    Subversion,
    Custom
};

/// Operation type for a diff line.
enum class EVCSDiffLineType : uint8_t
{
    Context = 0,
    Addition,
    Deletion
};

/// Represents an individual line inside a diff hunk.
struct VCSDiffLine
{
    EVCSDiffLineType Type = EVCSDiffLineType::Context;
    int32_t OldLineNumber = -1;
    int32_t NewLineNumber = -1;
    TEString Content;
};

/// Represents a hunk/chunk inside a file diff.
struct VCSDiffHunk
{
    int32_t OldStart = 0;
    int32_t OldCount = 0;
    int32_t NewStart = 0;
    int32_t NewCount = 0;
    TEString Header;
    TEArray<VCSDiffLine> Lines;
};

/// Represents a complete diff comparison for a single file.
struct VCSFileDiff
{
    TEString FilePath;
    TEString OldFilePath;
    bool IsBinary = false;
    bool IsNewFile = false;
    bool IsDeletedFile = false;
    TEArray<VCSDiffHunk> Hunks;
};

/// Represents a single tracked or untracked file item in the repository workspace.
struct VCSFileItem
{
    TEString RelativePath;
    EVCSFileStatus WorkingStatus = EVCSFileStatus::Unmodified;
    EVCSFileStatus StagedStatus = EVCSFileStatus::Unmodified;
    bool IsStaged = false;
    bool IsConflicted = false;
};

/// Full status snapshot of the current VCS working state.
struct VCSStatusResult
{
    bool IsRepository = false;
    EVCSProviderType ProviderType = EVCSProviderType::None;
    TEString CurrentBranch;
    TEString UpstreamBranch;
    int32_t AheadCount = 0;
    int32_t BehindCount = 0;
    TEArray<VCSFileItem> ChangedFiles;

    bool HasUncommittedChanges() const
    {
        return ChangedFiles.Num() > 0;
    }
};

/// Detailed metadata for a commit in history.
struct VCSCommitInfo
{
    TEString CommitHash;
    TEString ShortHash;
    TEString Author;
    TEString Email;
    uint64_t Timestamp = 0;
    TEString Message;
    TEArray<TEString> ParentHashes;
};

/// Information about a local or remote branch.
struct VCSBranchInfo
{
    TEString Name;
    TEString Upstream;
    bool IsCurrent = false;
    bool IsRemote = false;
};
