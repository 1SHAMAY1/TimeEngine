#include "PreRequisites.h"
#include "LocalHistoryManager.hpp"
#include "Utils/TEFileSystem.hpp"

static uint64_t GetCurrentTimeMs(const TEString &path)
{
    uint64_t t = TEFileSystem::GetLastWriteTime(path);
    return (t > 0) ? t : 1000ULL;
}

LocalHistoryManager &LocalHistoryManager::Get()
{
    static LocalHistoryManager s_Instance;
    return s_Instance;
}

void LocalHistoryManager::Init(const TEString &projectRoot)
{
    m_ProjectRoot = projectRoot;
    if (m_ProjectRoot.IsEmpty())
    {
        m_ProjectRoot = TEFileSystem::GetCurrentWorkingDirectory();
    }

    m_HistoryRoot = m_ProjectRoot + "/.te/history";
    EnsureDirectoryExists(m_HistoryRoot);

    m_SnapshotIndex.Clear();
    m_TimeSinceLastAutoSnapshot = 0.0f;
    m_Initialized = true;
}

void LocalHistoryManager::Shutdown()
{
    m_SnapshotIndex.Clear();
    m_Initialized = false;
}

void LocalHistoryManager::Tick(float deltaTime)
{
    if (!m_Initialized || m_AutoIntervalSeconds == 0)
        return;

    m_TimeSinceLastAutoSnapshot += deltaTime;
    if (m_TimeSinceLastAutoSnapshot >= static_cast<float>(m_AutoIntervalSeconds))
    {
        m_TimeSinceLastAutoSnapshot = 0.0f;
    }
}

void LocalHistoryManager::EnsureDirectoryExists(const TEString &dirPath) const
{
    if (!TEFileSystem::Exists(dirPath))
    {
        TEFileSystem::CreateDirectories(dirPath);
    }
}

TEString LocalHistoryManager::ComputeFileHash(const TEString &fullPath) const
{
    if (!TEFileSystem::Exists(fullPath))
        return "";

    TEArray<uint8_t> bytes = TEFileSystem::ReadAllBytes(fullPath);
    if (bytes.Num() == 0)
        return "empty";

    // Fast FNV-1a 64-bit hash
    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < bytes.Num(); ++i)
    {
        hash ^= static_cast<uint64_t>(bytes[i]);
        hash *= 1099511628211ULL;
    }

    return TEString::FromInt64(static_cast<int64_t>(hash));
}

TEString LocalHistoryManager::FormatTimestampString(uint64_t timestamp) const
{
    return TEString::FromInt64(static_cast<int64_t>(timestamp));
}

bool LocalHistoryManager::CreateSnapshot(const TEString &relativeFilePath, ESnapshotTrigger trigger,
                                         const TEString &label)
{
    if (!m_Initialized || relativeFilePath.IsEmpty())
        return false;

    TEString fullSourcePath = m_ProjectRoot + "/" + relativeFilePath;
    if (!TEFileSystem::Exists(fullSourcePath) || TEFileSystem::IsDirectory(fullSourcePath))
        return false;

    TEString contentHash = ComputeFileHash(fullSourcePath);
    if (contentHash.IsEmpty())
        return false;

    // Check if latest existing snapshot already has the exact same content hash
    if (m_SnapshotIndex.Contains(relativeFilePath))
    {
        const TEArray<LocalSnapshotEntry> &existing = m_SnapshotIndex[relativeFilePath];
        if (existing.Num() > 0 && existing[0].ContentHash == contentHash)
        {
            return false; // Deduplicated, identical content
        }
    }

    uint64_t timeMs = GetCurrentTimeMs(fullSourcePath);
    TEString snapshotSubdir = m_HistoryRoot + "/" + relativeFilePath;
    EnsureDirectoryExists(snapshotSubdir);

    TEString triggerPrefix = "save";
    if (trigger == ESnapshotTrigger::AutoInterval)
        triggerPrefix = "auto";
    else if (trigger == ESnapshotTrigger::PreGitOperation)
        triggerPrefix = "pregit";
    else if (trigger == ESnapshotTrigger::ExternalChange)
        triggerPrefix = "ext";

    TEString snapshotFileName = triggerPrefix + "_" + FormatTimestampString(timeMs) + "_" + contentHash + ".snapshot";
    TEString destSnapshotPath = snapshotSubdir + "/" + snapshotFileName;

    if (!TEFileSystem::CopyFile(fullSourcePath, destSnapshotPath, true))
        return false;

    LocalSnapshotEntry entry;
    entry.SnapshotId = FormatTimestampString(timeMs) + "_" + contentHash;
    entry.FileRelativePath = relativeFilePath;
    entry.SnapshotFilePath = destSnapshotPath;
    entry.Timestamp = timeMs;
    entry.FileSizeBytes = TEFileSystem::FileSize(destSnapshotPath);
    entry.Trigger = trigger;
    entry.Label = label.IsEmpty() ? (triggerPrefix + " snapshot") : label;
    entry.ContentHash = contentHash;

    if (!m_SnapshotIndex.Contains(relativeFilePath))
    {
        m_SnapshotIndex.Add(relativeFilePath, TEArray<LocalSnapshotEntry>());
    }

    // Insert newest at index 0
    m_SnapshotIndex[relativeFilePath].Insert(0, entry);

    if (OnSnapshotCreated.IsBound())
    {
        OnSnapshotCreated.Broadcast(entry);
    }

    return true;
}

TEArray<LocalSnapshotEntry> LocalHistoryManager::GetFileHistory(const TEString &relativeFilePath) const
{
    const auto *found = m_SnapshotIndex.Find(relativeFilePath);
    if (found)
    {
        return *found;
    }
    return TEArray<LocalSnapshotEntry>();
}

bool LocalHistoryManager::RestoreSnapshot(const LocalSnapshotEntry &entry)
{
    if (!m_Initialized || entry.FileRelativePath.IsEmpty() || entry.SnapshotFilePath.IsEmpty())
        return false;

    if (!TEFileSystem::Exists(entry.SnapshotFilePath))
        return false;

    TEString targetPath = m_ProjectRoot + "/" + entry.FileRelativePath;

    // Create a safety snapshot of current state before restoring
    CreateSnapshot(entry.FileRelativePath, ESnapshotTrigger::PreGitOperation,
                   "Safety snapshot before restoring " + entry.SnapshotId);

    if (!TEFileSystem::CopyFile(entry.SnapshotFilePath, targetPath, true))
        return false;

    if (OnSnapshotRestored.IsBound())
    {
        OnSnapshotRestored.Broadcast(entry);
    }

    return true;
}

void LocalHistoryManager::PruneHistory(uint32_t maxDaysRetention, size_t maxSnapshotsPerFile)
{
    if (!m_Initialized)
        return;

    uint64_t nowMs = GetCurrentTimeMs(m_HistoryRoot);
    uint64_t retentionWindowMs = static_cast<uint64_t>(maxDaysRetention) * 24ULL * 3600ULL * 1000ULL;

    for (auto &pair : m_SnapshotIndex)
    {
        TEArray<LocalSnapshotEntry> &list = pair.second;
        TEArray<LocalSnapshotEntry> kept;

        for (size_t i = 0; i < list.Num(); ++i)
        {
            bool withinCount = (kept.Num() < maxSnapshotsPerFile);
            bool withinAge = (nowMs >= list[i].Timestamp) ? ((nowMs - list[i].Timestamp) <= retentionWindowMs) : true;

            if (withinCount && withinAge)
            {
                kept.Add(list[i]);
            }
            else
            {
                if (TEFileSystem::Exists(list[i].SnapshotFilePath))
                {
                    TEFileSystem::Remove(list[i].SnapshotFilePath);
                }
            }
        }

        list = kept;
    }
}

void LocalHistoryManager::ClearHistory()
{
    if (TEFileSystem::Exists(m_HistoryRoot))
    {
        TEFileSystem::RemoveAll(m_HistoryRoot);
    }
    m_SnapshotIndex.Clear();
    EnsureDirectoryExists(m_HistoryRoot);
}
