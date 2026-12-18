#pragma once

#include "Core.h"
#include "GameplayUtils.hpp"
#include "Runtime/NarrativeBlackboard.hpp"

class NarrativeStringTable
{
public:
    NarrativeStringTable() = default;
    ~NarrativeStringTable() = default;

    void SetActiveLanguage(const TEString &languageCode) { m_ActiveLanguage = languageCode; }
    const TEString &GetActiveLanguage() const { return m_ActiveLanguage; }

    void SetString(const TEString &languageCode, const TEString &key, const TEString &value);
    TEString GetString(const TEString &key, const TEString &languageOverride = "") const;
    TEString GetRawString(const TEString &key) const { return GetString(key); }
    bool HasString(const TEString &key, const TEString &language = "") const;
    void RemoveString(const TEString &key, const TEString &language = "");

    TEArray<TEString> GetAvailableLanguages() const;
    TEArray<TEString> GetKeysForLanguage(const TEString &language) const;

    TEString Format(const TEString &key, const NarrativeBlackboard *blackboard = nullptr) const;
    TEString FormatString(const TEString &input, const NarrativeBlackboard *blackboard = nullptr) const;

    void Clear();

    TEString SerializeNativeText() const;
    bool DeserializeNativeText(const TEString &text);

private:
    TEString m_ActiveLanguage = "en_US";
    TEString m_FallbackLanguage = "en_US";
    // Language -> (Key -> LocalizedText)
    TEMap<TEString, TEMap<TEString, TEString>> m_Tables;
};
