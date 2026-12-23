#pragma once

#include "Log.h"
#include "PreRequisites.h"
#include "GameplayTag.hpp"
#include "GameplayTagContainer.hpp"
#include "Utils/TEFileSystem.hpp"

struct TagValidationIssue
{
    enum class Severity
    {
        Warning,
        Error
    };

    GameplayTag Tag;
    TEString Message;
    Severity IssueSeverity = Severity::Warning;
};

class GameplayTagManager
{
public:
    static GameplayTagManager &Get()
    {
        static GameplayTagManager instance;
        return instance;
    }

    GameplayTag RegisterTag(const TEString &tagString, const TEString &description = "")
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        GameplayTag tag(tagString);
        if (tag.IsValid())
        {
            if (!m_RegisteredTags.Contains(tag) || !description.IsEmpty())
            {
                m_RegisteredTags[tag] = description;
                TE_CORE_INFO("[GameplayTagManager] Registered tag: '{0}' (Description: '{1}')", tagString, description);
            }

            // Register ancestor parent tags implicitly if not present
            GameplayTag parent = tag.GetParentTag();
            while (parent.IsValid())
            {
                if (!m_RegisteredTags.Contains(parent))
                {
                    m_RegisteredTags[parent] = "Implicit Parent Tag";
                    TE_CORE_INFO("[GameplayTagManager] Implicitly registered ancestor tag: '{0}'", parent.ToString());
                }
                parent = parent.GetParentTag();
            }
        }
        else
        {
            TE_CORE_WARN("[GameplayTagManager] Attempted to register invalid tag: '{0}'", tagString);
        }
        return tag;
    }

    GameplayTag RegisterNativeTag(const TEString &tagString, const TEString &description = "")
    {
        GameplayTag tag = RegisterTag(tagString, description);
        if (tag.IsValid())
        {
            TELockGuard<TEMutex> lock(m_Mutex);
            m_NativeTags.Add(tag);
            TE_CORE_INFO("[GameplayTagManager] Registered native gameplay tag: '{0}'", tagString);
        }
        return tag;
    }

    bool IsTagRegistered(const GameplayTag &tag) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_RegisteredTags.Contains(tag);
    }

    bool IsTagRegistered(const TEString &tagString) const { return IsTagRegistered(GameplayTag(tagString)); }

    bool IsNativeTag(const GameplayTag &tag) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_NativeTags.Contains(tag);
    }

    bool RemoveTag(const GameplayTag &tag)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        if (m_RegisteredTags.Contains(tag))
        {
            TEString tagStr = tag.ToString();
            m_RegisteredTags.Remove(tag);
            m_NativeTags.Remove(tag);
            TE_CORE_INFO("[GameplayTagManager] Removed tag: '{0}'", tagStr);
            return true;
        }
        return false;
    }

    bool RemoveTag(const TEString &tagString) { return RemoveTag(GameplayTag(tagString)); }

    bool RenameTag(const GameplayTag &oldTag, const TEString &newTagName)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        auto *descPtr = m_RegisteredTags.Find(oldTag);
        if (!descPtr)
            return false;

        TEString desc = *descPtr;
        bool isNative = m_NativeTags.Contains(oldTag);
        TEString oldStr = oldTag.ToString();

        m_RegisteredTags.Remove(oldTag);
        m_NativeTags.Remove(oldTag);

        GameplayTag newTag(newTagName);
        if (newTag.IsValid())
        {
            m_RegisteredTags[newTag] = desc;
            if (isNative)
            {
                m_NativeTags.Add(newTag);
            }

            // Register parents of new tag
            GameplayTag parent = newTag.GetParentTag();
            while (parent.IsValid())
            {
                if (!m_RegisteredTags.Contains(parent))
                {
                    m_RegisteredTags[parent] = "Implicit Parent Tag";
                }
                parent = parent.GetParentTag();
            }
            TE_CORE_INFO("[GameplayTagManager] Renamed tag '{0}' -> '{1}'", oldStr, newTagName);
            return true;
        }
        return false;
    }

    TEString GetTagDescription(const GameplayTag &tag) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        auto *descPtr = m_RegisteredTags.Find(tag);
        if (descPtr)
        {
            return *descPtr;
        }
        return "";
    }

    void SetTagDescription(const GameplayTag &tag, const TEString &description)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        if (tag.IsValid())
        {
            m_RegisteredTags[tag] = description;
        }
    }

    TEArray<GameplayTag> GetRegisteredTags() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        TEArray<GameplayTag> tags;
        tags.Reserve(m_RegisteredTags.Num());
        m_RegisteredTags.ForEach([&tags](const GameplayTag &k, const TEString &v) { tags.Add(k); });
        tags.Sort();
        return tags;
    }

    const TEMap<GameplayTag, TEString> &GetRegisteredTagsMap() const { return m_RegisteredTags; }

    size_t GetTagCount() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_RegisteredTags.Num();
    }

    void Clear()
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        m_RegisteredTags.Clear();
        m_NativeTags.Clear();
    }

    // ===== INI File Management =====

    bool LoadTagsFromINI(const TEString &filePath)
    {
        if (!TEFileSystem::Exists(filePath))
            return false;

        bool inTagsSection = false;

        bool success = TEFileSystem::ForEachLine(
            filePath,
            [this, &inTagsSection](const TEString &rawLine)
            {
                TEString line = rawLine.Trim();

                // Ignore comments
                if (line.IsEmpty() || line.StartsWith(";") || line.StartsWith("#"))
                    return true;

                // Section headers
                if (line.StartsWith("[") && line.EndsWith("]"))
                {
                    TEString section = line.Mid(1, line.Length() - 2).ToLower();
                    inTagsSection = (section == "gameplaytags" || section == "tags" || section == "gameplaytag");
                    return true;
                }

                // Parse key-value or raw tags
                int64_t eqPos = line.Find("=");
                if (eqPos != -1)
                {
                    TEString key = line.Mid(0, eqPos).Trim();
                    TEString value = line.Mid(eqPos + 1).Trim();
                    TEString keyLower = key.ToLower();

                    if (keyLower == "tag" || keyLower == "gameplaytag")
                    {
                        if (value.StartsWith("(") && value.EndsWith(")"))
                        {
                            TEString inner = value.Mid(1, value.Length() - 2);
                            TEString tagStr, commentStr;

                            int64_t tagKeyPos = inner.Find("Tag=\"");
                            if (tagKeyPos != -1)
                            {
                                int64_t tagStart = tagKeyPos + 5;
                                int64_t tagEnd = inner.Find("\"", ESearchCase::CaseSensitive, ESearchDir::FromStart,
                                                            TECast<int>(tagStart));
                                if (tagEnd != -1)
                                    tagStr = inner.Mid(tagStart, tagEnd - tagStart);
                            }

                            int64_t devKeyPos = inner.Find("DevComment=\"");
                            if (devKeyPos != -1)
                            {
                                int64_t devStart = devKeyPos + 12;
                                int64_t devEnd = inner.Find("\"", ESearchCase::CaseSensitive, ESearchDir::FromStart,
                                                            TECast<int>(devStart));
                                if (devEnd != -1)
                                    commentStr = inner.Mid(devStart, devEnd - devStart);
                            }

                            if (!tagStr.IsEmpty())
                            {
                                RegisterTag(tagStr, commentStr);
                            }
                        }
                        else
                        {
                            int64_t commaPos = value.Find(",");
                            if (commaPos != -1)
                            {
                                TEString t = value.Mid(0, commaPos).Trim();
                                TEString c = value.Mid(commaPos + 1).Trim();
                                RegisterTag(t, c);
                            }
                            else
                            {
                                RegisterTag(value);
                            }
                        }
                    }
                    else if (keyLower == "taglist")
                    {
                        TEArray<TEString> items = value.Split(',');
                        for (const auto &item : items)
                        {
                            TEString trimmedItem = item.Trim();
                            if (!trimmedItem.IsEmpty())
                            {
                                RegisterTag(trimmedItem);
                            }
                        }
                    }
                    else
                    {
                        RegisterTag(key, value);
                    }
                }
                else
                {
                    int64_t comma = line.Find(",");
                    if (comma != -1)
                    {
                        RegisterTag(line.Mid(0, comma).Trim(), line.Mid(comma + 1).Trim());
                    }
                    else
                    {
                        RegisterTag(line);
                    }
                }
                return true;
            });

        TE_CORE_INFO("[GameplayTagManager] Successfully loaded tags from INI file: '{0}' (Total registered: {1})",
                     filePath, m_RegisteredTags.Num());
        return success;
    }

    bool SaveTagsToINI(const TEString &filePath) const
    {
        if (filePath.HasParentPath())
        {
            TEFileSystem::CreateDirectories(filePath.GetParentPath());
        }

        TELockGuard<TEMutex> lock(m_Mutex);

        TEString content = "[GameplayTags]\n; TimeEngine Gameplay Tag Configuration\n\n";

        TEArray<GameplayTag> tags;
        m_RegisteredTags.ForEach([&tags](const GameplayTag &k, const TEString &v) { tags.Add(k); });
        tags.Sort();

        for (const auto &tag : tags)
        {
            auto *descPtr = m_RegisteredTags.Find(tag);
            TEString comment = descPtr ? *descPtr : "";

            if (!comment.IsEmpty())
            {
                content += "+Tag=(Tag=\"" + tag.ToString() + "\",DevComment=\"" + comment + "\")\n";
            }
            else
            {
                content += "+Tag=(Tag=\"" + tag.ToString() + "\")\n";
            }
        }

        if (!TEFileSystem::WriteAllText(filePath, content))
        {
            TE_CORE_ERROR("[GameplayTagManager] Failed to write INI file: '{0}'", filePath);
            return false;
        }

        TE_CORE_INFO("[GameplayTagManager] Saved {0} tags to INI file: '{1}'", tags.Num(), filePath);
        return true;
    }

    // ===== Validation & Auto-Fix =====

    TEArray<TagValidationIssue> ValidateTags() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        TEArray<TagValidationIssue> issues;

        m_RegisteredTags.ForEach(
            [&](const GameplayTag &tag, const TEString &val)
            {
                const TEString &tagStr = tag.ToString();

                if (tagStr.IsEmpty())
                {
                    issues.Add({tag, "Empty tag name found.", TagValidationIssue::Severity::Error});
                    return;
                }

                // Check for consecutive dots
                if (tagStr.Contains(".."))
                {
                    issues.Add({tag, "Tag contains consecutive dots (empty segment): '" + tagStr + "'",
                                TagValidationIssue::Severity::Error});
                }

                // Check for invalid characters
                for (char c : tagStr)
                {
                    bool isAlphaNum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
                    if (!isAlphaNum && c != '.' && c != '_')
                    {
                        issues.Add({tag, TEString("Tag contains invalid character '") + c + "': '" + tagStr + "'",
                                    TagValidationIssue::Severity::Warning});
                        break;
                    }
                }

                // Check if ancestor tags are registered
                GameplayTag parent = tag.GetParentTag();
                while (parent.IsValid())
                {
                    if (!m_RegisteredTags.Contains(parent))
                    {
                        issues.Add({tag,
                                    "Missing ancestor parent tag '" + parent.ToString() + "' for tag '" + tagStr + "'",
                                    TagValidationIssue::Severity::Warning});
                    }
                    parent = parent.GetParentTag();
                }
            });

        if (!issues.IsEmpty())
        {
            TE_CORE_WARN("[GameplayTagManager] ValidateTags found {0} validation issue(s).", issues.Num());
        }
        else
        {
            TE_CORE_INFO("[GameplayTagManager] ValidateTags found 0 issues. Tag hierarchy is clean.");
        }

        return issues;
    }

    size_t FixTags()
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        size_t fixCount = 0;

        TEMap<GameplayTag, TEString> oldMap = m_RegisteredTags;
        TESet<GameplayTag> oldNative = m_NativeTags;

        m_RegisteredTags.Clear();
        m_NativeTags.Clear();

        oldMap.ForEach(
            [&](const GameplayTag &oldTag, const TEString &oldVal)
            {
                TEString cleaned;
                bool lastWasDot = false;
                for (char c : oldTag.ToString())
                {
                    bool isAlphaNum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
                    if (isAlphaNum || c == '_')
                    {
                        cleaned += c;
                        lastWasDot = false;
                    }

                    else if (c == '.')
                    {
                        if (!cleaned.IsEmpty() && !lastWasDot)
                        {
                            cleaned += '.';
                            lastWasDot = true;
                        }
                    }
                    else if (c == ' ' || c == '-' || c == ':')
                    {
                        if (!cleaned.IsEmpty() && !lastWasDot)
                        {
                            cleaned += '.';
                            lastWasDot = true;
                        }
                    }
                }

                // Strip trailing dot
                while (!cleaned.IsEmpty() && cleaned.EndsWith("."))
                {
                    cleaned = cleaned.Left(cleaned.Len() - 1);
                }

                if (cleaned.IsEmpty())
                {
                    fixCount++;
                    return;
                }

                if (cleaned != oldTag.ToString())
                {
                    fixCount++;
                }

                GameplayTag newTag(cleaned);
                m_RegisteredTags[newTag] = oldVal;
                if (oldNative.Contains(oldTag))
                {
                    m_NativeTags.Add(newTag);
                }

                // Ensure parent hierarchy is fully populated
                GameplayTag parent = newTag.GetParentTag();
                while (parent.IsValid())
                {
                    if (!m_RegisteredTags.Contains(parent))
                    {
                        m_RegisteredTags[parent] = "Implicit Parent Tag";
                        fixCount++;
                    }
                    parent = parent.GetParentTag();
                }
            });

        TE_CORE_INFO("[GameplayTagManager] FixTags completed. Repaired/resolved {0} issue(s).", fixCount);
        return fixCount;
    }

private:
    GameplayTagManager() = default;
    ~GameplayTagManager() = default;

    GameplayTagManager(const GameplayTagManager &) = delete;
    GameplayTagManager &operator=(const GameplayTagManager &) = delete;

private:
    mutable TEMutex m_Mutex;
    TEMap<GameplayTag, TEString> m_RegisteredTags;
    TESet<GameplayTag> m_NativeTags;
};

// ===== Native Gameplay Tag Macros =====

#define TE_DECLARE_GAMEPLAY_TAG(TagName) extern const GameplayTag TagName;

#define TE_DEFINE_GAMEPLAY_TAG_COMMENT(TagName, TagString, Comment)                                                    \
    const GameplayTag TagName = GameplayTagManager::Get().RegisterNativeTag(TagString, Comment);
