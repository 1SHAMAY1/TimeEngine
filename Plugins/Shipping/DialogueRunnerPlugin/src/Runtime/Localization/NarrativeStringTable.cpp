#include "NarrativeStringTable.hpp"

static TEString EscapePipes(const TEString &str)
{
    TEString result;
    result.Reserve(str.Length() + 8);
    for (size_t i = 0; i < str.Length(); ++i)
    {
        char c = str[i];
        if (c == '|')
            result += "\\|";
        else if (c == '\\')
            result += "\\\\";
        else if (c == '\n')
            result += "\\n";
        else if (c == '\r')
            result += "\\r";
        else
            result += c;
    }
    return result;
}

static TEString UnescapePipes(const TEString &str)
{
    TEString result;
    result.Reserve(str.Length());
    for (size_t i = 0; i < str.Length(); ++i)
    {
        if (str[i] == '\\' && i + 1 < str.Length())
        {
            if (str[i + 1] == '|')
            {
                result += '|';
                ++i;
            }
            else if (str[i + 1] == '\\')
            {
                result += '\\';
                ++i;
            }
            else if (str[i + 1] == 'n')
            {
                result += '\n';
                ++i;
            }
            else if (str[i + 1] == 'r')
            {
                result += '\r';
                ++i;
            }
            else
            {
                result += str[i];
            }
        }
        else
        {
            result += str[i];
        }
    }
    return result;
}

void NarrativeStringTable::SetString(const TEString &language, const TEString &key, const TEString &localizedText)
{
    m_Tables[language][key] = localizedText;
}

TEString NarrativeStringTable::GetString(const TEString &key, const TEString &languageOverride) const
{
    TEString lang = languageOverride.IsEmpty() ? m_ActiveLanguage : languageOverride;

    const auto *langTable = m_Tables.Find(lang);
    if (langTable)
    {
        const auto *val = langTable->Find(key);
        if (val)
            return *val;
    }

    if (lang != m_FallbackLanguage)
    {
        const auto *fallbackTable = m_Tables.Find(m_FallbackLanguage);
        if (fallbackTable)
        {
            const auto *val = fallbackTable->Find(key);
            if (val)
                return *val;
        }
    }

    return key;
}

bool NarrativeStringTable::HasString(const TEString &key, const TEString &language) const
{
    TEString lang = language.IsEmpty() ? m_ActiveLanguage : language;
    const auto *langTable = m_Tables.Find(lang);
    if (langTable)
        return langTable->Find(key) != nullptr;
    return false;
}

void NarrativeStringTable::RemoveString(const TEString &key, const TEString &language)
{
    TEString lang = language.IsEmpty() ? m_ActiveLanguage : language;
    auto *langTable = m_Tables.Find(lang);
    if (langTable)
        langTable->Remove(key);
}

TEArray<TEString> NarrativeStringTable::GetAvailableLanguages() const
{
    TEArray<TEString> languages;
    m_Tables.ForEach([&](const TEString &lang, const TEMap<TEString, TEString> &) {
        languages.Add(lang);
    });
    return languages;
}

TEArray<TEString> NarrativeStringTable::GetKeysForLanguage(const TEString &language) const
{
    TEArray<TEString> keys;
    const auto *langTable = m_Tables.Find(language);
    if (langTable)
    {
        langTable->ForEach([&](const TEString &key, const TEString &) {
            keys.Add(key);
        });
    }
    return keys;
}

TEString NarrativeStringTable::Format(const TEString &key, const NarrativeBlackboard *blackboard) const
{
    TEString text = GetString(key);
    return FormatString(text, blackboard);
}

TEString NarrativeStringTable::FormatString(const TEString &input, const NarrativeBlackboard *blackboard) const
{
    if (!blackboard)
        return input;

    TEString result;
    size_t i = 0;
    while (i < input.Length())
    {
        if (input[i] == '{')
        {
            int closeBrace = input.Find("}", ESearchCase::CaseSensitive, ESearchDir::FromStart, TECast<int>(i));
            if (closeBrace != -1)
            {
                TEString varName = input.Substr(i + 1, static_cast<size_t>(closeBrace) - i - 1).Trim();
                if (blackboard->Has(varName))
                {
                    result += blackboard->Get(varName).AsString();
                    i = static_cast<size_t>(closeBrace) + 1;
                    continue;
                }
            }
        }
        result += input.Substr(i, 1);
        ++i;
    }
    return result;
}

void NarrativeStringTable::Clear() { m_Tables.Clear(); }

TEString NarrativeStringTable::SerializeNativeText() const
{
    TEString result;
    result += "ActiveLanguage: " + m_ActiveLanguage + "\n";
    result += "FallbackLanguage: " + m_FallbackLanguage + "\n";
    m_Tables.ForEach([&](const TEString &lang, const TEMap<TEString, TEString> &table) {
        table.ForEach([&](const TEString &key, const TEString &val) {
            result += "LocString: " + lang + "|" + EscapePipes(key) + "|" + EscapePipes(val) + "\n";
        });
    });
    return result;
}

bool NarrativeStringTable::DeserializeNativeText(const TEString &text)
{
    Clear();
    if (text.IsEmpty())
        return true;

    TEArray<TEString> lines = text.Split('\n');
    for (TEString line : lines)
    {
        if (!line.IsEmpty() && line[line.Length() - 1] == '\r')
            line = line.Substr(0, line.Length() - 1);

        if (line.Find("ActiveLanguage: ") == 0)
        {
            m_ActiveLanguage = line.Substr(16);
        }
        else if (line.Find("FallbackLanguage: ") == 0)
        {
            m_FallbackLanguage = line.Substr(18);
        }
        else if (line.Find("LocString: ") == 0)
        {
            TEString content = line.Substr(11);
            TEArray<TEString> parts = content.Split('|');
            if (parts.Num() >= 3)
            {
                SetString(parts[0], UnescapePipes(parts[1]), UnescapePipes(parts[2]));
            }
        }
    }

    return true;
}
