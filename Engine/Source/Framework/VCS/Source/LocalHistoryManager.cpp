#include "PreRequisites.h"
#include "LocalHistoryManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include <ctime>

static LocalHistoryManager *s_ActiveLocalHistory = nullptr;

static TEString EscapeField(const TEString &input)
{
    TEString out;
    out.Reserve(input.Length());
    for (size_t i = 0; i < input.Length(); ++i)
    {
        const char c = input[i];
        if (c == '\\')
            out += "\\\\";
        else if (c == '\t')
            out += "\\t";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\n')
            out += "\\n";
        else
            out.Append(c);
    }
    return out;
}

static TEString UnescapeField(const TEString &input)
{
    TEString out;
    out.Reserve(input.Length());
    for (size_t i = 0; i < input.Length(); ++i)
    {
        if (input[i] == '\\' && i + 1 < input.Length())
        {
            const char n = input[i + 1];
            if (n == '\\')
                out.Append('\\');
            else if (n == 't')
                out.Append('\t');
            else if (n == 'r')
                out.Append('\r');
            else if (n == 'n')
                out.Append('\n');
            else
                out.Append(n);
            ++i;
        }
        else
        {
            out.Append(input[i]);
        }
    }
    return out;
}

static TEString NormalizeSlashes(TEString path)
{
    path.ReplaceInline("\\", "/");
    while (path.Contains("//"))
        path.ReplaceInline("//", "/");
    return path;
}

static TEString StripTrailingSlashes(TEString path)
{
    while (path.Length() > 1 && path.EndsWith("/"))
        path = path.Substr(0, path.Length() - 1);
    return path;
}

static bool IsBinaryBuffer(const TEArray<uint8_t> &bytes)
{
    const size_t checkLen = (bytes.Num() < 8192u) ? bytes.Num() : 8192u;
    for (size_t i = 0; i < checkLen; ++i)
    {
        if (bytes[i] == 0)
            return true;
    }
    return false;
}

static TEString BytesToText(const TEArray<uint8_t> &bytes)
{
    if (bytes.IsEmpty())
        return "";
    return TEString(reinterpret_cast<const char *>(bytes.Data()), bytes.Num());
}

static TEArray<TEString> SplitLinesClean(const TEString &text)
{
    TEArray<TEString> lines;
    if (text.IsEmpty())
        return lines;
    TEArray<TEString> raw = text.Split('\n');
    for (size_t i = 0; i < raw.Num(); ++i)
    {
        TEString line = raw[i];
        if (line.EndsWith("\r"))
            line = line.Substr(0, line.Length() - 1);
        lines.Add(TEMove(line));
    }
    // Remove single trailing empty line caused by final '\n'
    if (!lines.IsEmpty() && lines.Back().IsEmpty() && text.EndsWith("\n"))
        lines.PopBack();
    return lines;
}

static TEString TriggerToPrefix(ESnapshotTrigger trigger)
{
    switch (trigger)
    {
    case ESnapshotTrigger::AutoInterval:
        return "auto";
    case ESnapshotTrigger::PreGitOperation:
        return "pregit";
    case ESnapshotTrigger::ExternalChange:
        return "ext";
    case ESnapshotTrigger::LocalCommit:
        return "commit";
    case ESnapshotTrigger::ManualSave:
    default:
        return "save";
    }
}

static ESnapshotTrigger PrefixToTrigger(const TEString &prefix)
{
    if (prefix == "auto")
        return ESnapshotTrigger::AutoInterval;
    if (prefix == "pregit")
        return ESnapshotTrigger::PreGitOperation;
    if (prefix == "ext")
        return ESnapshotTrigger::ExternalChange;
    if (prefix == "commit")
        return ESnapshotTrigger::LocalCommit;
    return ESnapshotTrigger::ManualSave;
}

static bool IsIgnoredPathSegment(const TEString &seg)
{
    return seg.Equals(".te", ESearchCase::IgnoreCase) || seg.Equals(".git", ESearchCase::IgnoreCase) ||
           seg.Equals("Intermediate", ESearchCase::IgnoreCase) || seg.Equals("Binaries", ESearchCase::IgnoreCase) ||
           seg.Equals("Artifacts", ESearchCase::IgnoreCase) || seg.Equals("node_modules", ESearchCase::IgnoreCase) ||
           seg.Equals(".vs", ESearchCase::IgnoreCase) || seg.Equals(".vscode", ESearchCase::IgnoreCase) ||
           seg.Equals(".idea", ESearchCase::IgnoreCase);
}

static void WalkWorkspaceRecursive(const TEString &rootNorm, const TEString &currentDir,
                                   TEArray<TEString> &outRelativePaths)
{
    TEArray<TEString> files = TEFileSystem::GetFiles(currentDir, "", false);
    for (size_t i = 0; i < files.Num(); ++i)
    {
        TEString f = NormalizeSlashes(files[i]);
        TEString rel = f;
        if (f.Length() > rootNorm.Length() + 1 &&
            f.Substr(0, rootNorm.Length()).Equals(rootNorm, ESearchCase::IgnoreCase) && f[rootNorm.Length()] == '/')
        {
            rel = f.Mid(rootNorm.Length() + 1);
        }
        if (!rel.IsEmpty())
            outRelativePaths.Add(TEMove(rel));
    }

    TEArray<TEString> dirs = TEFileSystem::GetDirectories(currentDir, false);
    for (size_t i = 0; i < dirs.Num(); ++i)
    {
        TEString d = StripTrailingSlashes(NormalizeSlashes(dirs[i]));
        const int lastSlash = d.FindLast("/");
        const TEString seg = (lastSlash >= 0) ? d.Mid(static_cast<size_t>(lastSlash + 1)) : d;
        if (IsIgnoredPathSegment(seg))
            continue;
        WalkWorkspaceRecursive(rootNorm, d, outRelativePaths);
    }
}

static uint64_t s_MonotonicSeq = 0;

LocalHistoryManager &LocalHistoryManager::Get()
{
    if (s_ActiveLocalHistory)
        return *s_ActiveLocalHistory;
    static LocalHistoryManager s_Instance;
    return s_Instance;
}

void LocalHistoryManager::SetActiveInstance(LocalHistoryManager *instance) { s_ActiveLocalHistory = instance; }

uint64_t LocalHistoryManager::GetUnixTimeMs()
{
    const time_t nowSec = time(nullptr);
    if (nowSec <= 0)
        return 1000ULL;
    return static_cast<uint64_t>(nowSec) * 1000ULL;
}

TEString LocalHistoryManager::FormatTimestampReadable(uint64_t timestampMs)
{
    if (timestampMs == 0)
        return "unknown time";

    // Handle legacy millisecond epoch vs huge Windows FILETIME timestamps (> year 2200) gracefully
    uint64_t sec = timestampMs / 1000ULL;
    if (sec > 7258118400ULL)
    {
        // Convert approximate 1601-epoch ms to Unix epoch if encountered in legacy snapshots
        constexpr uint64_t kEpochDiffSec = 11644473600ULL;
        sec = (sec > kEpochDiffSec) ? (sec - kEpochDiffSec) : 0ULL;
    }

    const time_t t = static_cast<time_t>(sec);
    tm localTm{};
#if defined(TE_PLATFORM_WINDOWS) || defined(_WIN32)
    if (localtime_s(&localTm, &t) != 0)
        return TEString::FromUInt64(timestampMs);
#else
    if (!localtime_r(&t, &localTm))
        return TEString::FromUInt64(timestampMs);
#endif
    return TEString::Printf("%04d-%02d-%02d %02d:%02d:%02d", localTm.tm_year + 1900, localTm.tm_mon + 1,
                            localTm.tm_mday, localTm.tm_hour, localTm.tm_min, localTm.tm_sec);
}

void LocalHistoryManager::Init(const TEString &projectRoot)
{
    TELockGuard<TEMutex> lock(m_Mutex);

    m_ProjectRoot = projectRoot.IsEmpty() ? TEFileSystem::GetCurrentWorkingDirectory() : projectRoot;
    m_ProjectRoot = StripTrailingSlashes(NormalizeSlashes(m_ProjectRoot));
    m_HistoryRoot = m_ProjectRoot + "/.te/history";
    EnsureDirectoryExists(m_HistoryRoot);

    m_SnapshotIndex.Clear();
    m_Commits.Clear();
    m_StagedPaths.Clear();
    m_TimeSinceLastAutoSnapshot = 0.0f;
    m_Initialized = true;

    LoadSnapshotManifestUnlocked();
    ScanLegacySnapshotsUnlocked();
    LoadCommitsManifestUnlocked();
    LoadStagingManifestUnlocked();
}

void LocalHistoryManager::Shutdown()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_SnapshotIndex.Clear();
    m_Commits.Clear();
    m_StagedPaths.Clear();
    m_Initialized = false;
}

void LocalHistoryManager::SetAutoSnapshotCallback(TEFunction<void()> callback)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_AutoSnapshotCallback = TEMove(callback);
}

void LocalHistoryManager::Tick(float deltaTime)
{
    TEFunction<void()> callbackToRun;
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        if (!m_Initialized || m_AutoIntervalSeconds == 0)
            return;

        m_TimeSinceLastAutoSnapshot += deltaTime;
        if (m_TimeSinceLastAutoSnapshot >= static_cast<float>(m_AutoIntervalSeconds))
        {
            m_TimeSinceLastAutoSnapshot = 0.0f;
            callbackToRun = m_AutoSnapshotCallback;
        }
    }

    if (callbackToRun)
        callbackToRun();
}

void LocalHistoryManager::EnsureDirectoryExists(const TEString &dirPath) const
{
    if (!TEFileSystem::Exists(dirPath))
        TEFileSystem::CreateDirectories(dirPath);
}

TEString LocalHistoryManager::GetManifestPath(const TEString &name) const { return m_HistoryRoot + "/" + name; }

TEString LocalHistoryManager::MakeRelativeToHistory(const TEString &absPath) const
{
    TEString norm = NormalizeSlashes(absPath);
    if (norm.Length() > m_HistoryRoot.Length() + 1 &&
        norm.Substr(0, m_HistoryRoot.Length()).Equals(m_HistoryRoot, ESearchCase::IgnoreCase) &&
        norm[m_HistoryRoot.Length()] == '/')
    {
        return norm.Mid(m_HistoryRoot.Length() + 1);
    }
    return norm;
}

TEString LocalHistoryManager::MakeAbsoluteFromHistory(const TEString &relOrAbsPath) const
{
    if (relOrAbsPath.IsEmpty())
        return "";
    TEString norm = NormalizeSlashes(relOrAbsPath);
    if (norm.IsAbsolute())
        return norm;
    return m_HistoryRoot + "/" + norm;
}

TEString LocalHistoryManager::NormalizeRelativePath(const TEString &filePath) const
{
    if (filePath.IsEmpty())
        return "";

    TEString norm = NormalizeSlashes(filePath.Trim());
    if (!m_ProjectRoot.IsEmpty())
    {
#if defined(TE_PLATFORM_WINDOWS) || defined(_WIN32)
        const ESearchCase cmpCase = ESearchCase::IgnoreCase;
#else
        const ESearchCase cmpCase = ESearchCase::CaseSensitive;
#endif
        if (norm.Equals(m_ProjectRoot, cmpCase))
            return "";
        if (norm.Length() > m_ProjectRoot.Length() + 1 &&
            norm.Substr(0, m_ProjectRoot.Length()).Equals(m_ProjectRoot, cmpCase) &&
            norm[m_ProjectRoot.Length()] == '/')
        {
            norm = norm.Mid(m_ProjectRoot.Length() + 1);
        }
        else if (norm.IsAbsolute())
        {
            // Try normalizing via TEFileSystem::GetAbsolutePath in case relative prefix differed
            TEString absRoot = StripTrailingSlashes(NormalizeSlashes(TEFileSystem::GetAbsolutePath(m_ProjectRoot)));
            if (!absRoot.IsEmpty() && norm.Length() > absRoot.Length() + 1 &&
                norm.Substr(0, absRoot.Length()).Equals(absRoot, cmpCase) && norm[absRoot.Length()] == '/')
            {
                norm = norm.Mid(absRoot.Length() + 1);
            }
        }
    }

    while (norm.StartsWith("./"))
        norm = norm.Mid(2);
    while (norm.StartsWith("/"))
        norm = norm.Mid(1);
    return norm;
}

bool LocalHistoryManager::IsIgnoredRelativePath(const TEString &relativePath) const
{
    if (relativePath.IsEmpty())
        return true;
    TEArray<TEString> parts = NormalizeSlashes(relativePath).Split('/');
    for (size_t i = 0; i < parts.Num(); ++i)
    {
        if (IsIgnoredPathSegment(parts[i]))
            return true;
    }
    return false;
}

TEString LocalHistoryManager::ComputeBytesHash(const TEArray<uint8_t> &bytes) const
{
    if (bytes.IsEmpty())
        return "0000000000000000";

    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < bytes.Num(); ++i)
    {
        hash ^= static_cast<uint64_t>(bytes[i]);
        hash *= 1099511628211ULL;
    }

    TEString hex = TEString::ToHex64(hash, false, false);
    while (hex.Length() < 16u)
        hex = "0" + hex;
    return hex;
}

TEString LocalHistoryManager::ComputeTextHash(const TEString &text) const
{
    if (text.IsEmpty())
        return "0000000000000000";

    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < text.Length(); ++i)
    {
        hash ^= static_cast<uint64_t>(static_cast<uint8_t>(text[i]));
        hash *= 1099511628211ULL;
    }

    TEString hex = TEString::ToHex64(hash, false, false);
    while (hex.Length() < 16u)
        hex = "0" + hex;
    return hex;
}

TEString LocalHistoryManager::ComputeFileHash(const TEString &fullPath) const
{
    if (!TEFileSystem::Exists(fullPath) || TEFileSystem::IsDirectory(fullPath))
        return "";

    TEArray<uint8_t> bytes = TEFileSystem::ReadAllBytes(fullPath);
    return ComputeBytesHash(bytes);
}

TEString LocalHistoryManager::FormatTimestampString(uint64_t timestamp) const
{
    return TEString::FromUInt64(timestamp);
}

void LocalHistoryManager::LoadSnapshotManifestUnlocked()
{
    const TEString manifestPath = GetManifestPath("snapshots.manifest");
    if (!TEFileSystem::Exists(manifestPath))
        return;

    const TEString content = TEFileSystem::ReadAllText(manifestPath);
    const TEArray<TEString> lines = SplitLinesClean(content);
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        if (lines[i].IsEmpty())
            continue;
        const TEArray<TEString> cols = lines[i].Split('\t');
        if (cols.Num() < 7)
            continue;

        LocalSnapshotEntry entry;
        entry.Timestamp = static_cast<uint64_t>(cols[0].ToInt64());
        entry.Trigger = static_cast<ESnapshotTrigger>(cols[1].ToInt());
        entry.FileSizeBytes = static_cast<uint64_t>(cols[2].ToInt64());
        entry.ContentHash = UnescapeField(cols[3]);
        entry.FileRelativePath = NormalizeRelativePath(UnescapeField(cols[4]));
        entry.SnapshotFilePath = MakeAbsoluteFromHistory(UnescapeField(cols[5]));
        entry.Label = UnescapeField(cols[6]);
        entry.SnapshotId = FormatTimestampString(entry.Timestamp) + "_" + entry.ContentHash;

        if (entry.FileRelativePath.IsEmpty() || !TEFileSystem::Exists(entry.SnapshotFilePath))
            continue;

        if (!m_SnapshotIndex.Contains(entry.FileRelativePath))
            m_SnapshotIndex.Add(entry.FileRelativePath, TEArray<LocalSnapshotEntry>());
        m_SnapshotIndex[entry.FileRelativePath].Add(TEMove(entry));
    }
}

void LocalHistoryManager::SaveSnapshotManifestUnlocked() const
{
    EnsureDirectoryExists(m_HistoryRoot);
    TEString out;
    for (const auto &pair : m_SnapshotIndex)
    {
        const TEArray<LocalSnapshotEntry> &list = pair.second;
        for (size_t i = 0; i < list.Num(); ++i)
        {
            const LocalSnapshotEntry &e = list[i];
            out += TEString::FromUInt64(e.Timestamp) + "\t";
            out += TEString::FromInt(static_cast<int>(e.Trigger)) + "\t";
            out += TEString::FromUInt64(e.FileSizeBytes) + "\t";
            out += EscapeField(e.ContentHash) + "\t";
            out += EscapeField(e.FileRelativePath) + "\t";
            out += EscapeField(MakeRelativeToHistory(e.SnapshotFilePath)) + "\t";
            out += EscapeField(e.Label) + "\n";
        }
    }
    TEFileSystem::WriteAllText(GetManifestPath("snapshots.manifest"), out);
}

void LocalHistoryManager::ScanLegacySnapshotsUnlocked()
{
    if (!TEFileSystem::Exists(m_HistoryRoot))
        return;

    TEArray<TEString> files = TEFileSystem::GetFiles(m_HistoryRoot, ".snapshot", true);
    bool addedAny = false;
    for (size_t i = 0; i < files.Num(); ++i)
    {
        const TEString absSnap = NormalizeSlashes(files[i]);
        const TEString relToHist = MakeRelativeToHistory(absSnap);
        const int lastSlash = relToHist.FindLast("/");
        if (lastSlash <= 0)
            continue;

        const TEString fileRelPath = NormalizeRelativePath(relToHist.Substr(0, static_cast<size_t>(lastSlash)));
        const TEString snapFileName = relToHist.Mid(static_cast<size_t>(lastSlash + 1));
        if (fileRelPath.IsEmpty())
            continue;

        // Skip if already indexed from snapshots.manifest
        bool exists = false;
        if (const auto *list = m_SnapshotIndex.Find(fileRelPath))
        {
            for (size_t j = 0; j < list->Num(); ++j)
            {
                if (NormalizeSlashes((*list)[j].SnapshotFilePath).Equals(absSnap, ESearchCase::IgnoreCase))
                {
                    exists = true;
                    break;
                }
            }
        }
        if (exists)
            continue;

        TEString stem = snapFileName;
        if (stem.EndsWith(".snapshot"))
            stem = stem.Substr(0, stem.Length() - 9);
        const TEArray<TEString> parts = stem.Split('_');
        ESnapshotTrigger trigger = ESnapshotTrigger::ManualSave;
        uint64_t ts = GetUnixTimeMs();
        TEString hash = "";
        if (parts.Num() >= 3)
        {
            trigger = PrefixToTrigger(parts[0]);
            ts = static_cast<uint64_t>(parts[1].ToInt64());
            hash = parts[2];
        }
        else
        {
            hash = ComputeFileHash(absSnap);
        }

        LocalSnapshotEntry entry;
        entry.SnapshotId = FormatTimestampString(ts) + "_" + hash;
        entry.FileRelativePath = fileRelPath;
        entry.SnapshotFilePath = absSnap;
        entry.Timestamp = ts;
        entry.FileSizeBytes = TEFileSystem::FileSize(absSnap);
        entry.Trigger = trigger;
        entry.Label = TriggerToPrefix(trigger) + " snapshot";
        entry.ContentHash = hash;

        if (!m_SnapshotIndex.Contains(fileRelPath))
            m_SnapshotIndex.Add(fileRelPath, TEArray<LocalSnapshotEntry>());
        m_SnapshotIndex[fileRelPath].Add(TEMove(entry));
        addedAny = true;
    }

    if (addedAny)
    {
        for (auto &pair : m_SnapshotIndex)
        {
            pair.second.Sort([](const LocalSnapshotEntry &a, const LocalSnapshotEntry &b)
                             { return a.Timestamp > b.Timestamp; });
        }
        SaveSnapshotManifestUnlocked();
    }
}

void LocalHistoryManager::LoadCommitsManifestUnlocked()
{
    const TEString path = GetManifestPath("commits.manifest");
    if (!TEFileSystem::Exists(path))
        return;

    const TEString content = TEFileSystem::ReadAllText(path);
    const TEArray<TEString> lines = SplitLinesClean(content);
    LocalCommitEntry current;
    bool inCommit = false;

    for (size_t i = 0; i < lines.Num(); ++i)
    {
        const TEString &line = lines[i];
        if (line.StartsWith("COMMIT\t"))
        {
            const TEArray<TEString> cols = line.Split('\t');
            if (cols.Num() >= 7)
            {
                current = LocalCommitEntry();
                current.CommitId = UnescapeField(cols[1]);
                current.ShortId = UnescapeField(cols[2]);
                current.Timestamp = static_cast<uint64_t>(cols[3].ToInt64());
                current.ParentId = UnescapeField(cols[4]);
                current.Author = UnescapeField(cols[5]);
                current.Message = UnescapeField(cols[6]);
                inCommit = true;
            }
        }
        else if (inCommit && line.StartsWith("FILE\t"))
        {
            const TEArray<TEString> cols = line.Split('\t');
            if (cols.Num() >= 4)
            {
                const TEString hash = UnescapeField(cols[1]);
                const TEString relPath = NormalizeRelativePath(UnescapeField(cols[2]));
                const TEString snapRel = UnescapeField(cols[3]);
                if (!relPath.IsEmpty())
                {
                    current.FileHashes.Add(relPath, hash);
                    current.FileSnapshots.Add(relPath, snapRel);
                }
            }
        }
        else if (inCommit && line == "END")
        {
            m_Commits.Add(TEMove(current));
            inCommit = false;
        }
    }
}

void LocalHistoryManager::SaveCommitsManifestUnlocked() const
{
    EnsureDirectoryExists(m_HistoryRoot);
    TEString out = "LOCAL_VCS_V1\n";
    for (size_t i = 0; i < m_Commits.Num(); ++i)
    {
        const LocalCommitEntry &c = m_Commits[i];
        out += "COMMIT\t" + EscapeField(c.CommitId) + "\t" + EscapeField(c.ShortId) + "\t" +
               TEString::FromUInt64(c.Timestamp) + "\t" + EscapeField(c.ParentId) + "\t" + EscapeField(c.Author) +
               "\t" + EscapeField(c.Message) + "\n";

        for (const auto &pair : c.FileHashes)
        {
            const TEString *snapRel = c.FileSnapshots.Find(pair.first);
            out += "FILE\t" + EscapeField(pair.second) + "\t" + EscapeField(pair.first) + "\t" +
                   EscapeField(snapRel ? *snapRel : TEString("")) + "\n";
        }
        out += "END\n";
    }
    TEFileSystem::WriteAllText(GetManifestPath("commits.manifest"), out);
}

void LocalHistoryManager::LoadStagingManifestUnlocked()
{
    const TEString path = GetManifestPath("staging.manifest");
    if (!TEFileSystem::Exists(path))
        return;

    const TEString content = TEFileSystem::ReadAllText(path);
    const TEArray<TEString> lines = SplitLinesClean(content);
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        const TEString rel = NormalizeRelativePath(UnescapeField(lines[i]));
        if (!rel.IsEmpty() && !IsIgnoredRelativePath(rel))
            m_StagedPaths.Add(rel);
    }
}

void LocalHistoryManager::SaveStagingManifestUnlocked() const
{
    EnsureDirectoryExists(m_HistoryRoot);
    TEString out;
    for (const auto &path : m_StagedPaths)
        out += EscapeField(path) + "\n";
    TEFileSystem::WriteAllText(GetManifestPath("staging.manifest"), out);
}

bool LocalHistoryManager::CreateSnapshotUnlocked(const TEString &normalizedRelPath, ESnapshotTrigger trigger,
                                                 const TEString &label, LocalSnapshotEntry *outEntry,
                                                 bool forceReuseIfSameHash)
{
    if (!m_Initialized || normalizedRelPath.IsEmpty() || IsIgnoredRelativePath(normalizedRelPath))
        return false;

    const TEString fullSourcePath = m_ProjectRoot + "/" + normalizedRelPath;
    if (!TEFileSystem::Exists(fullSourcePath) || TEFileSystem::IsDirectory(fullSourcePath))
        return false;

    const TEString contentHash = ComputeFileHash(fullSourcePath);
    if (contentHash.IsEmpty())
        return false;

    // Deduplicate against latest snapshot for this file
    if (const auto *existing = m_SnapshotIndex.Find(normalizedRelPath))
    {
        if (existing->Num() > 0 && (*existing)[0].ContentHash == contentHash &&
            TEFileSystem::Exists((*existing)[0].SnapshotFilePath))
        {
            if (forceReuseIfSameHash && outEntry)
                *outEntry = (*existing)[0];
            return forceReuseIfSameHash;
        }
    }

    const uint64_t timeMs = GetUnixTimeMs();
    const TEString snapshotSubdir = m_HistoryRoot + "/" + normalizedRelPath;
    EnsureDirectoryExists(snapshotSubdir);

    const TEString triggerPrefix = TriggerToPrefix(trigger);
    const TEString snapshotFileName =
        triggerPrefix + "_" + FormatTimestampString(timeMs) + "_" + contentHash + ".snapshot";
    const TEString destSnapshotPath = snapshotSubdir + "/" + snapshotFileName;

    if (!TEFileSystem::Exists(destSnapshotPath))
    {
        if (!TEFileSystem::CopyFile(fullSourcePath, destSnapshotPath, true))
            return false;
    }

    LocalSnapshotEntry entry;
    entry.SnapshotId = FormatTimestampString(timeMs) + "_" + contentHash;
    entry.FileRelativePath = normalizedRelPath;
    entry.SnapshotFilePath = destSnapshotPath;
    entry.Timestamp = timeMs;
    entry.FileSizeBytes = TEFileSystem::FileSize(destSnapshotPath);
    entry.Trigger = trigger;
    entry.Label = label.IsEmpty() ? (triggerPrefix + " snapshot") : label;
    entry.ContentHash = contentHash;

    if (!m_SnapshotIndex.Contains(normalizedRelPath))
        m_SnapshotIndex.Add(normalizedRelPath, TEArray<LocalSnapshotEntry>());

    m_SnapshotIndex[normalizedRelPath].Insert(0, entry);
    SaveSnapshotManifestUnlocked();

    if (outEntry)
        *outEntry = entry;
    return true;
}

bool LocalHistoryManager::CreateSnapshot(const TEString &filePath, ESnapshotTrigger trigger, const TEString &label)
{
    LocalSnapshotEntry created;
    bool didCreate = false;
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        const TEString relPath = NormalizeRelativePath(filePath);
        didCreate = CreateSnapshotUnlocked(relPath, trigger, label, &created, false);
    }

    if (didCreate && OnSnapshotCreated.IsBound())
        OnSnapshotCreated.Broadcast(created);
    return didCreate;
}

TEArray<LocalSnapshotEntry> LocalHistoryManager::GetFileHistory(const TEString &filePath) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    const TEString relPath = NormalizeRelativePath(filePath);
    if (const auto *found = m_SnapshotIndex.Find(relPath))
        return *found;
    return TEArray<LocalSnapshotEntry>();
}

TEArray<TEString> LocalHistoryManager::GetTrackedFiles() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<TEString> files;
    for (const auto &pair : m_SnapshotIndex)
    {
        if (!pair.second.IsEmpty())
            files.Add(pair.first);
    }
    files.Sort([](const TEString &a, const TEString &b) { return a < b; });
    return files;
}

bool LocalHistoryManager::RestoreSnapshot(const LocalSnapshotEntry &entry)
{
    bool ok = false;
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        if (!m_Initialized || entry.FileRelativePath.IsEmpty() || entry.SnapshotFilePath.IsEmpty())
            return false;

        if (!TEFileSystem::Exists(entry.SnapshotFilePath))
            return false;

        const TEString relPath = NormalizeRelativePath(entry.FileRelativePath);
        const TEString targetPath = m_ProjectRoot + "/" + relPath;
        const int lastSlash = targetPath.FindLast("/");
        if (lastSlash > 0)
            EnsureDirectoryExists(targetPath.Substr(0, static_cast<size_t>(lastSlash)));

        // Save current state before overwriting
        CreateSnapshotUnlocked(relPath, ESnapshotTrigger::PreGitOperation,
                               "Safety snapshot before restoring " + entry.SnapshotId, nullptr, false);

        ok = TEFileSystem::CopyFile(entry.SnapshotFilePath, targetPath, true);
    }

    if (ok && OnSnapshotRestored.IsBound())
        OnSnapshotRestored.Broadcast(entry);
    return ok;
}

bool LocalHistoryManager::ReadSnapshotContent(const LocalSnapshotEntry &entry, TEString &outText,
                                              bool &outIsBinary) const
{
    outText.Clear();
    outIsBinary = false;
    if (entry.SnapshotFilePath.IsEmpty() || !TEFileSystem::Exists(entry.SnapshotFilePath))
        return false;

    const TEArray<uint8_t> bytes = TEFileSystem::ReadAllBytes(entry.SnapshotFilePath);
    outIsBinary = IsBinaryBuffer(bytes);
    if (!outIsBinary)
        outText = BytesToText(bytes);
    return true;
}

bool LocalHistoryManager::IsSnapshotReferencedByCommitUnlocked(const TEString &snapshotAbsPath) const
{
    const TEString normTarget = NormalizeSlashes(snapshotAbsPath);
    for (size_t i = 0; i < m_Commits.Num(); ++i)
    {
        for (const auto &pair : m_Commits[i].FileSnapshots)
        {
            const TEString refAbs = NormalizeSlashes(MakeAbsoluteFromHistory(pair.second));
            if (refAbs.Equals(normTarget, ESearchCase::IgnoreCase))
                return true;
        }
    }
    return false;
}

void LocalHistoryManager::PruneHistory(uint32_t maxDaysRetention, size_t maxSnapshotsPerFile)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (!m_Initialized)
        return;

    const uint64_t nowMs = GetUnixTimeMs();
    const uint64_t retentionWindowMs = static_cast<uint64_t>(maxDaysRetention) * 24ULL * 3600ULL * 1000ULL;

    for (auto &pair : m_SnapshotIndex)
    {
        TEArray<LocalSnapshotEntry> &list = pair.second;
        TEArray<LocalSnapshotEntry> kept;

        for (size_t i = 0; i < list.Num(); ++i)
        {
            const bool withinCount = (kept.Num() < maxSnapshotsPerFile);
            const bool withinAge =
                (nowMs >= list[i].Timestamp) ? ((nowMs - list[i].Timestamp) <= retentionWindowMs) : true;
            const bool pinnedByCommit = IsSnapshotReferencedByCommitUnlocked(list[i].SnapshotFilePath);

            if ((withinCount && withinAge) || pinnedByCommit)
            {
                kept.Add(list[i]);
            }
            else if (TEFileSystem::Exists(list[i].SnapshotFilePath))
            {
                TEFileSystem::Remove(list[i].SnapshotFilePath);
            }
        }

        list = TEMove(kept);
    }

    SaveSnapshotManifestUnlocked();
}

void LocalHistoryManager::ClearHistory()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (!m_HistoryRoot.IsEmpty() && TEFileSystem::Exists(m_HistoryRoot))
        TEFileSystem::RemoveAll(m_HistoryRoot);
    m_SnapshotIndex.Clear();
    m_Commits.Clear();
    m_StagedPaths.Clear();
    if (!m_HistoryRoot.IsEmpty())
        EnsureDirectoryExists(m_HistoryRoot);
}

// ==============================================================================
// First-Class Local VCS Repository Operations
// ==============================================================================

bool LocalHistoryManager::IsLocalRepositoryAtPath(const TEString &projectRoot)
{
    if (projectRoot.IsEmpty())
        return false;
    const TEString norm = StripTrailingSlashes(NormalizeSlashes(projectRoot));
    return TEFileSystem::Exists(norm + "/.te/history/commits.manifest");
}

bool LocalHistoryManager::InitializeLocalRepository()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (!m_Initialized)
        return false;

    EnsureDirectoryExists(m_HistoryRoot);
    if (!TEFileSystem::Exists(GetManifestPath("commits.manifest")))
        SaveCommitsManifestUnlocked();
    if (!TEFileSystem::Exists(GetManifestPath("staging.manifest")))
        SaveStagingManifestUnlocked();
    return true;
}

bool LocalHistoryManager::IsLocalRepository() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Initialized && TEFileSystem::Exists(GetManifestPath("commits.manifest"));
}

void LocalHistoryManager::ScanWorkspaceFiles(TEArray<TEString> &outRelativePaths) const
{
    outRelativePaths.Clear();
    if (m_ProjectRoot.IsEmpty() || !TEFileSystem::Exists(m_ProjectRoot))
        return;

    WalkWorkspaceRecursive(m_ProjectRoot, m_ProjectRoot, outRelativePaths);
    outRelativePaths.Sort([](const TEString &a, const TEString &b) { return a < b; });
}

TEArray<LocalWorkspaceFileStatus> LocalHistoryManager::ComputeWorkspaceStatus() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<LocalWorkspaceFileStatus> results;
    if (!m_Initialized)
        return results;

    TEArray<TEString> workingFiles;
    ScanWorkspaceFiles(workingFiles);

    TESet<TEString> seen;
    const LocalCommitEntry *head = m_Commits.IsEmpty() ? nullptr : &m_Commits[0];

    for (size_t i = 0; i < workingFiles.Num(); ++i)
    {
        const TEString &rel = workingFiles[i];
        if (IsIgnoredRelativePath(rel))
            continue;
        seen.Add(rel);

        const TEString fullPath = m_ProjectRoot + "/" + rel;
        const TEString workingHash = ComputeFileHash(fullPath);
        const TEString *headHash = head ? head->FileHashes.Find(rel) : nullptr;

        if (!headHash || *headHash != workingHash)
        {
            LocalWorkspaceFileStatus st;
            st.RelativePath = rel;
            st.ExistsInWorking = true;
            st.ExistsInHead = (headHash != nullptr);
            st.IsStaged = m_StagedPaths.Contains(rel);
            st.WorkingHash = workingHash;
            st.HeadHash = headHash ? *headHash : TEString("");
            results.Add(TEMove(st));
        }
    }

    if (head)
    {
        for (const auto &pair : head->FileHashes)
        {
            if (seen.Contains(pair.first))
                continue;
            LocalWorkspaceFileStatus st;
            st.RelativePath = pair.first;
            st.ExistsInWorking = false;
            st.ExistsInHead = true;
            st.IsStaged = m_StagedPaths.Contains(pair.first);
            st.HeadHash = pair.second;
            results.Add(TEMove(st));
        }
    }

    results.Sort([](const LocalWorkspaceFileStatus &a, const LocalWorkspaceFileStatus &b)
                 { return a.RelativePath < b.RelativePath; });
    return results;
}

bool LocalHistoryManager::StageFiles(const TEArray<TEString> &relativePaths)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (!m_Initialized)
        return false;

    if (relativePaths.IsEmpty())
    {
        // Stage all currently changed workspace files
        TEArray<TEString> workingFiles;
        ScanWorkspaceFiles(workingFiles);
        const LocalCommitEntry *head = m_Commits.IsEmpty() ? nullptr : &m_Commits[0];
        TESet<TEString> seen;
        for (size_t i = 0; i < workingFiles.Num(); ++i)
        {
            const TEString &rel = workingFiles[i];
            if (IsIgnoredRelativePath(rel))
                continue;
            seen.Add(rel);
            const TEString wHash = ComputeFileHash(m_ProjectRoot + "/" + rel);
            const TEString *hHash = head ? head->FileHashes.Find(rel) : nullptr;
            if (!hHash || *hHash != wHash)
                m_StagedPaths.Add(rel);
        }
        if (head)
        {
            for (const auto &pair : head->FileHashes)
            {
                if (!seen.Contains(pair.first))
                    m_StagedPaths.Add(pair.first);
            }
        }
    }
    else
    {
        for (size_t i = 0; i < relativePaths.Num(); ++i)
        {
            const TEString rel = NormalizeRelativePath(relativePaths[i]);
            if (!rel.IsEmpty() && !IsIgnoredRelativePath(rel))
                m_StagedPaths.Add(rel);
        }
    }

    SaveStagingManifestUnlocked();
    return true;
}

bool LocalHistoryManager::UnstageFiles(const TEArray<TEString> &relativePaths)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (!m_Initialized)
        return false;

    if (relativePaths.IsEmpty())
    {
        m_StagedPaths.Clear();
    }
    else
    {
        for (size_t i = 0; i < relativePaths.Num(); ++i)
            m_StagedPaths.Remove(NormalizeRelativePath(relativePaths[i]));
    }

    SaveStagingManifestUnlocked();
    return true;
}

TEArray<TEString> LocalHistoryManager::GetStagedFiles() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<TEString> out;
    for (const auto &p : m_StagedPaths)
        out.Add(p);
    out.Sort([](const TEString &a, const TEString &b) { return a < b; });
    return out;
}

bool LocalHistoryManager::DiscardFiles(const TEArray<TEString> &relativePaths, TEString &outError)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outError.Clear();
    if (!m_Initialized)
    {
        outError = "Local VCS is not initialized.";
        return false;
    }
    if (m_Commits.IsEmpty())
    {
        outError = "No local commits exist yet to discard back to.";
        return false;
    }

    const LocalCommitEntry &head = m_Commits[0];
    bool allOk = true;
    TEArray<TEString> targets = relativePaths;
    if (targets.IsEmpty())
    {
        for (const auto &pair : head.FileHashes)
            targets.Add(pair.first);
    }

    for (size_t i = 0; i < targets.Num(); ++i)
    {
        const TEString rel = NormalizeRelativePath(targets[i]);
        const TEString *snapRel = head.FileSnapshots.Find(rel);
        if (!snapRel || snapRel->IsEmpty())
        {
            outError = "Cannot discard untracked file: " + rel;
            allOk = false;
            continue;
        }

        const TEString snapAbs = MakeAbsoluteFromHistory(*snapRel);
        if (!TEFileSystem::Exists(snapAbs))
        {
            outError = "Missing snapshot object for: " + rel;
            allOk = false;
            continue;
        }

        const TEString targetAbs = m_ProjectRoot + "/" + rel;
        CreateSnapshotUnlocked(rel, ESnapshotTrigger::PreGitOperation, "Safety snapshot before discard", nullptr,
                               false);
        const int lastSlash = targetAbs.FindLast("/");
        if (lastSlash > 0)
            EnsureDirectoryExists(targetAbs.Substr(0, static_cast<size_t>(lastSlash)));
        if (!TEFileSystem::CopyFile(snapAbs, targetAbs, true))
        {
            outError = "Failed to restore file: " + rel;
            allOk = false;
        }
        else
        {
            m_StagedPaths.Remove(rel);
        }
    }

    SaveStagingManifestUnlocked();
    return allOk;
}

bool LocalHistoryManager::CreateLocalCommit(const TEString &message, const TEString &author, TEString &outCommitId,
                                            TEString &outError)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outCommitId.Clear();
    outError.Clear();

    if (!m_Initialized)
    {
        outError = "Local VCS is not initialized.";
        return false;
    }
    if (message.Trim().IsEmpty())
    {
        outError = "Commit message cannot be empty.";
        return false;
    }
    if (m_StagedPaths.IsEmpty())
    {
        outError = "No files are staged for local commit.";
        return false;
    }

    LocalCommitEntry commit;
    commit.Timestamp = GetUnixTimeMs();
    commit.Author = author.IsEmpty() ? TEString("Local User") : author;
    commit.Message = message.Trim();
    if (!m_Commits.IsEmpty())
    {
        commit.ParentId = m_Commits[0].CommitId;
        commit.FileHashes = m_Commits[0].FileHashes;
        commit.FileSnapshots = m_Commits[0].FileSnapshots;
    }

    bool anyActualChange = false;
    for (const auto &rel : m_StagedPaths)
    {
        const TEString fullPath = m_ProjectRoot + "/" + rel;
        if (TEFileSystem::Exists(fullPath) && !TEFileSystem::IsDirectory(fullPath))
        {
            LocalSnapshotEntry snap;
            if (!CreateSnapshotUnlocked(rel, ESnapshotTrigger::LocalCommit, "Commit: " + commit.Message, &snap, true))
            {
                outError = "Failed to snapshot staged file: " + rel;
                return false;
            }
            const TEString *prevHash = commit.FileHashes.Find(rel);
            if (!prevHash || *prevHash != snap.ContentHash)
                anyActualChange = true;
            commit.FileHashes.Add(rel, snap.ContentHash);
            commit.FileSnapshots.Add(rel, MakeRelativeToHistory(snap.SnapshotFilePath));
        }
        else if (commit.FileHashes.Contains(rel))
        {
            commit.FileHashes.Remove(rel);
            commit.FileSnapshots.Remove(rel);
            anyActualChange = true;
        }
    }

    if (!anyActualChange)
    {
        outError = "Staged files match the latest local commit; nothing to commit.";
        return false;
    }

    const uint64_t seq = ++s_MonotonicSeq;
    const TEString idSeed = TEString::FromUInt64(commit.Timestamp) + "|" + TEString::FromUInt64(seq) + "|" +
                            commit.ParentId + "|" + commit.Message;
    commit.CommitId = ComputeTextHash(idSeed);
    commit.ShortId = (commit.CommitId.Length() > 7) ? commit.CommitId.Substr(0, 7) : commit.CommitId;

    m_Commits.Insert(0, commit);
    m_StagedPaths.Clear();
    SaveCommitsManifestUnlocked();
    SaveStagingManifestUnlocked();

    outCommitId = commit.CommitId;
    return true;
}

TEArray<LocalCommitEntry> LocalHistoryManager::GetCommits(int32_t maxCount) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<LocalCommitEntry> out;
    const size_t limit = (maxCount > 0) ? static_cast<size_t>(maxCount) : m_Commits.Num();
    const size_t count = (m_Commits.Num() < limit) ? m_Commits.Num() : limit;
    out.Reserve(count);
    for (size_t i = 0; i < count; ++i)
        out.Add(m_Commits[i]);
    return out;
}

bool LocalHistoryManager::GetHeadCommitFileContent(const TEString &relativePath, TEString &outText, bool &outIsBinary,
                                                   bool &outExists) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outText.Clear();
    outIsBinary = false;
    outExists = false;

    if (m_Commits.IsEmpty())
        return true;

    const TEString rel = NormalizeRelativePath(relativePath);
    const TEString *snapRel = m_Commits[0].FileSnapshots.Find(rel);
    if (!snapRel || snapRel->IsEmpty())
        return true;

    const TEString snapAbs = MakeAbsoluteFromHistory(*snapRel);
    if (!TEFileSystem::Exists(snapAbs))
        return false;

    outExists = true;
    const TEArray<uint8_t> bytes = TEFileSystem::ReadAllBytes(snapAbs);
    outIsBinary = IsBinaryBuffer(bytes);
    if (!outIsBinary)
        outText = BytesToText(bytes);
    return true;
}

bool LocalHistoryManager::RestoreFileFromCommit(const TEString &relativePath, const TEString &commitId,
                                                TEString &outError)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outError.Clear();
    const TEString rel = NormalizeRelativePath(relativePath);
    for (size_t i = 0; i < m_Commits.Num(); ++i)
    {
        if (m_Commits[i].CommitId == commitId || m_Commits[i].ShortId == commitId)
        {
            const TEString *snapRel = m_Commits[i].FileSnapshots.Find(rel);
            if (!snapRel)
            {
                outError = "File not present in commit " + commitId;
                return false;
            }
            const TEString snapAbs = MakeAbsoluteFromHistory(*snapRel);
            if (!TEFileSystem::Exists(snapAbs))
            {
                outError = "Snapshot object missing on disk.";
                return false;
            }
            const TEString targetAbs = m_ProjectRoot + "/" + rel;
            CreateSnapshotUnlocked(rel, ESnapshotTrigger::PreGitOperation, "Safety snapshot before commit restore",
                                   nullptr, false);
            const int lastSlash = targetAbs.FindLast("/");
            if (lastSlash > 0)
                EnsureDirectoryExists(targetAbs.Substr(0, static_cast<size_t>(lastSlash)));
            if (!TEFileSystem::CopyFile(snapAbs, targetAbs, true))
            {
                outError = "Failed writing restored file: " + rel;
                return false;
            }
            return true;
        }
    }

    outError = "Commit not found: " + commitId;
    return false;
}

bool LocalHistoryManager::RestoreCommitCheckpoint(const TEString &commitId, TEString &outError)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    outError.Clear();
    const LocalCommitEntry *target = nullptr;
    for (size_t i = 0; i < m_Commits.Num(); ++i)
    {
        if (m_Commits[i].CommitId == commitId || m_Commits[i].ShortId == commitId)
        {
            target = &m_Commits[i];
            break;
        }
    }
    if (!target)
    {
        outError = "Commit not found: " + commitId;
        return false;
    }

    // Snapshot every file in the target checkpoint before overwriting
    for (const auto &pair : target->FileSnapshots)
    {
        const TEString &rel = pair.first;
        const TEString snapAbs = MakeAbsoluteFromHistory(pair.second);
        if (!TEFileSystem::Exists(snapAbs))
        {
            outError = "Snapshot object missing for " + rel;
            return false;
        }
        const TEString targetAbs = m_ProjectRoot + "/" + rel;
        CreateSnapshotUnlocked(rel, ESnapshotTrigger::PreGitOperation,
                               "Safety snapshot before restoring commit " + target->ShortId, nullptr, false);
        const int lastSlash = targetAbs.FindLast("/");
        if (lastSlash > 0)
            EnsureDirectoryExists(targetAbs.Substr(0, static_cast<size_t>(lastSlash)));
        if (!TEFileSystem::CopyFile(snapAbs, targetAbs, true))
        {
            outError = "Failed restoring " + rel;
            return false;
        }
    }
    return true;
}

VCSFileDiff LocalHistoryManager::ComputeLineDiff(const TEString &oldText, const TEString &newText,
                                                 const TEString &filePath, bool isNewFile, bool isDeletedFile)
{
    VCSFileDiff diff;
    diff.FilePath = filePath;
    diff.IsNewFile = isNewFile;
    diff.IsDeletedFile = isDeletedFile;

    const TEArray<TEString> oldLines = SplitLinesClean(oldText);
    const TEArray<TEString> newLines = SplitLinesClean(newText);
    constexpr size_t kMaxPreviewLines = 5000u;

    if (isNewFile)
    {
        if (newLines.IsEmpty())
            return diff;
        VCSDiffHunk hunk;
        const size_t n = (newLines.Num() < kMaxPreviewLines) ? newLines.Num() : kMaxPreviewLines;
        hunk.OldStart = 0;
        hunk.OldCount = 0;
        hunk.NewStart = 1;
        hunk.NewCount = static_cast<int32_t>(n);
        hunk.Header = "@@ -0,0 +1," + TEString::FromInt(hunk.NewCount) + " @@ (new / untracked file)";
        for (size_t i = 0; i < n; ++i)
        {
            VCSDiffLine line;
            line.Type = EVCSDiffLineType::Addition;
            line.NewLineNumber = static_cast<int32_t>(i + 1);
            line.Content = newLines[i];
            hunk.Lines.Add(TEMove(line));
        }
        diff.Hunks.Add(TEMove(hunk));
        return diff;
    }

    if (isDeletedFile)
    {
        if (oldLines.IsEmpty())
            return diff;
        VCSDiffHunk hunk;
        const size_t n = (oldLines.Num() < kMaxPreviewLines) ? oldLines.Num() : kMaxPreviewLines;
        hunk.OldStart = 1;
        hunk.OldCount = static_cast<int32_t>(n);
        hunk.NewStart = 0;
        hunk.NewCount = 0;
        hunk.Header = "@@ -1," + TEString::FromInt(hunk.OldCount) + " +0,0 @@ (deleted file)";
        for (size_t i = 0; i < n; ++i)
        {
            VCSDiffLine line;
            line.Type = EVCSDiffLineType::Deletion;
            line.OldLineNumber = static_cast<int32_t>(i + 1);
            line.Content = oldLines[i];
            hunk.Lines.Add(TEMove(line));
        }
        diff.Hunks.Add(TEMove(hunk));
        return diff;
    }

    // Trim identical prefix & suffix
    size_t prefix = 0;
    while (prefix < oldLines.Num() && prefix < newLines.Num() && oldLines[prefix] == newLines[prefix])
        ++prefix;

    if (prefix == oldLines.Num() && prefix == newLines.Num())
        return diff; // Identical

    size_t suffix = 0;
    while (suffix < (oldLines.Num() - prefix) && suffix < (newLines.Num() - prefix) &&
           oldLines[oldLines.Num() - 1 - suffix] == newLines[newLines.Num() - 1 - suffix])
    {
        ++suffix;
    }

    const size_t oldMidEnd = oldLines.Num() - suffix;
    const size_t newMidEnd = newLines.Num() - suffix;
    const size_t ctxStart = (prefix > 3u) ? (prefix - 3u) : 0u;
    const size_t ctxEnd = (suffix > 3u) ? 3u : suffix;

    VCSDiffHunk hunk;
    hunk.OldStart = static_cast<int32_t>(ctxStart + 1);
    hunk.OldCount = static_cast<int32_t>((oldMidEnd + ctxEnd) - ctxStart);
    hunk.NewStart = static_cast<int32_t>(ctxStart + 1);
    hunk.NewCount = static_cast<int32_t>((newMidEnd + ctxEnd) - ctxStart);
    hunk.Header = "@@ -" + TEString::FromInt(hunk.OldStart) + "," + TEString::FromInt(hunk.OldCount) + " +" +
                  TEString::FromInt(hunk.NewStart) + "," + TEString::FromInt(hunk.NewCount) + " @@";

    // Leading context
    for (size_t i = ctxStart; i < prefix; ++i)
    {
        VCSDiffLine dl;
        dl.Type = EVCSDiffLineType::Context;
        dl.OldLineNumber = static_cast<int32_t>(i + 1);
        dl.NewLineNumber = static_cast<int32_t>(i + 1);
        dl.Content = oldLines[i];
        hunk.Lines.Add(TEMove(dl));
    }

    const size_t m = oldMidEnd - prefix;
    const size_t n = newMidEnd - prefix;
    if (m * n <= 65536u && m > 0 && n > 0)
    {
        // Exact LCS diff inside changed region
        const size_t stride = n + 1;
        TEArray<int32_t> dp;
        dp.Resize((m + 1) * stride, 0);
        for (size_t i = m; i > 0; --i)
        {
            for (size_t j = n; j > 0; --j)
            {
                if (oldLines[prefix + i - 1] == newLines[prefix + j - 1])
                    dp[(i - 1) * stride + (j - 1)] = dp[i * stride + j] + 1;
                else
                {
                    const int32_t a = dp[i * stride + (j - 1)];
                    const int32_t b = dp[(i - 1) * stride + j];
                    dp[(i - 1) * stride + (j - 1)] = (a > b) ? a : b;
                }
            }
        }

        size_t i = 0;
        size_t j = 0;
        while (i < m || j < n)
        {
            if (i < m && j < n && oldLines[prefix + i] == newLines[prefix + j])
            {
                VCSDiffLine dl;
                dl.Type = EVCSDiffLineType::Context;
                dl.OldLineNumber = static_cast<int32_t>(prefix + i + 1);
                dl.NewLineNumber = static_cast<int32_t>(prefix + j + 1);
                dl.Content = oldLines[prefix + i];
                hunk.Lines.Add(TEMove(dl));
                ++i;
                ++j;
            }
            else if (i < m && (j == n || dp[(i + 1) * stride + j] >= dp[i * stride + (j + 1)]))
            {
                VCSDiffLine dl;
                dl.Type = EVCSDiffLineType::Deletion;
                dl.OldLineNumber = static_cast<int32_t>(prefix + i + 1);
                dl.Content = oldLines[prefix + i];
                hunk.Lines.Add(TEMove(dl));
                ++i;
            }
            else
            {
                VCSDiffLine dl;
                dl.Type = EVCSDiffLineType::Addition;
                dl.NewLineNumber = static_cast<int32_t>(prefix + j + 1);
                dl.Content = newLines[prefix + j];
                hunk.Lines.Add(TEMove(dl));
                ++j;
            }
        }
    }
    else
    {
        for (size_t i = prefix; i < oldMidEnd && hunk.Lines.Num() < kMaxPreviewLines; ++i)
        {
            VCSDiffLine dl;
            dl.Type = EVCSDiffLineType::Deletion;
            dl.OldLineNumber = static_cast<int32_t>(i + 1);
            dl.Content = oldLines[i];
            hunk.Lines.Add(TEMove(dl));
        }
        for (size_t j = prefix; j < newMidEnd && hunk.Lines.Num() < kMaxPreviewLines; ++j)
        {
            VCSDiffLine dl;
            dl.Type = EVCSDiffLineType::Addition;
            dl.NewLineNumber = static_cast<int32_t>(j + 1);
            dl.Content = newLines[j];
            hunk.Lines.Add(TEMove(dl));
        }
    }

    // Trailing context
    for (size_t k = 0; k < ctxEnd; ++k)
    {
        VCSDiffLine dl;
        dl.Type = EVCSDiffLineType::Context;
        dl.OldLineNumber = static_cast<int32_t>(oldMidEnd + k + 1);
        dl.NewLineNumber = static_cast<int32_t>(newMidEnd + k + 1);
        dl.Content = oldLines[oldMidEnd + k];
        hunk.Lines.Add(TEMove(dl));
    }

    diff.Hunks.Add(TEMove(hunk));
    return diff;
}

bool LocalHistoryManager::ComputeDiffAgainstHead(const TEString &filePath, bool /*staged*/, VCSFileDiff &outDiff,
                                                 TEString &outError) const
{
    outDiff = VCSFileDiff();
    outError.Clear();

    const TEString rel = NormalizeRelativePath(filePath);
    outDiff.FilePath = rel;

    TEString oldText;
    bool oldBinary = false;
    bool oldExists = false;
    if (!GetHeadCommitFileContent(rel, oldText, oldBinary, oldExists))
    {
        outError = "Failed reading HEAD snapshot for: " + rel;
        return false;
    }

    const TEString fullWorking = m_ProjectRoot + "/" + rel;
    const bool newExists = TEFileSystem::Exists(fullWorking) && !TEFileSystem::IsDirectory(fullWorking);
    bool newBinary = false;
    TEString newText;
    if (newExists)
    {
        const TEArray<uint8_t> bytes = TEFileSystem::ReadAllBytes(fullWorking);
        newBinary = IsBinaryBuffer(bytes);
        if (!newBinary)
            newText = BytesToText(bytes);
    }

    if (oldBinary || newBinary)
    {
        outDiff.IsBinary = true;
        outDiff.IsNewFile = (!oldExists && newExists);
        outDiff.IsDeletedFile = (oldExists && !newExists);
        return true;
    }

    outDiff = ComputeLineDiff(oldText, newText, rel, !oldExists && newExists, oldExists && !newExists);
    return true;
}
