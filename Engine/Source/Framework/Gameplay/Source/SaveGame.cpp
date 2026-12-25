#include "PreRequisites.h"
#include "SaveGame.hpp"
#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

TE_REGISTER_ASSET(SaveGame);

SaveGame::SaveGame()
{
    m_Name = "NewSaveGame";
    Timestamp = TECast<uint64_t>(TETimePoint::Now().TicksNanoseconds / 1000000000LL);
}

SaveGame::SaveGame(const TEString &name) : m_Name(name)
{
    SlotName = name;
    Timestamp = TECast<uint64_t>(TETimePoint::Now().TicksNanoseconds / 1000000000LL);
}

TERef<Asset> SaveGame::Clone() const
{
    auto copy = CreateRef<SaveGame>(m_Name);
    copy->Version = Version;
    copy->SlotName = SlotName;
    copy->Timestamp = Timestamp;
    copy->PlaytimeSeconds = PlaytimeSeconds;
    copy->m_IntData = m_IntData;
    copy->m_FloatData = m_FloatData;
    copy->m_StringData = m_StringData;
    copy->m_BoolData = m_BoolData;
    copy->m_SerializedWorldState = m_SerializedWorldState;
    copy->m_SourceText = m_SourceText;
    return copy;
}

bool SaveGame::SaveToFile(const TEString &path)
{
    Timestamp = TECast<uint64_t>(TETimePoint::Now().TicksNanoseconds / 1000000000LL);

    TEString content;
    content += "SaveGame: " + (SlotName.IsEmpty() ? m_Name : SlotName) + "\n";
    content += "[TimeEngine.SaveGame]\n";
    content += "Version=" + TEString::FromInt(TECast<int>(Version)) + "\n";
    content += "SlotName=" + SlotName + "\n";
    content += "Timestamp=" + TEString::FromInt(TECast<int>(Timestamp)) + "\n";
    content += "PlaytimeSeconds=" + TEString::FromFloat(PlaytimeSeconds) + "\n";

    content += "[IntData]\n";
    for (const auto &pair : m_IntData)
    {
        content += pair.first + "=" + TEString::FromInt(TECast<int>(pair.second)) + "\n";
    }

    content += "[FloatData]\n";
    for (const auto &pair : m_FloatData)
    {
        content += pair.first + "=" + TEString::FromFloat(TECast<float>(pair.second)) + "\n";
    }

    content += "[StringData]\n";
    for (const auto &pair : m_StringData)
    {
        content += pair.first + "=" + pair.second + "\n";
    }

    content += "[BoolData]\n";
    for (const auto &pair : m_BoolData)
    {
        content += pair.first + "=" + (pair.second ? "true" : "false") + "\n";
    }

    content += "[Script]\n";
    content += m_SourceText + "\n";

    content += "[WorldState]\n";
    content += m_SerializedWorldState + "\n";

    return TEFileSystem::WriteAllText(path, content);
}

bool SaveGame::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_WARN("SaveGame::LoadFromFile: File does not exist: {}", path.c_str());
        return false;
    }

    Clear();

    TEString currentSection = "";
    bool inWorldState = false;
    bool inScript = false;
    TEString worldStateBuffer;
    TEString scriptBuffer;

    bool success = TEFileSystem::ForEachLine(path,
                                             [&](const TEString &line) -> bool
                                             {
                                                 TEString trimmed = line.Trim();

                                                 if (trimmed.StartsWith("[") && trimmed.EndsWith("]"))
                                                 {
                                                     if (inWorldState)
                                                     {
                                                         m_SerializedWorldState = worldStateBuffer.Trim();
                                                         inWorldState = false;
                                                     }
                                                     if (inScript)
                                                     {
                                                         m_SourceText = scriptBuffer;
                                                         inScript = false;
                                                     }

                                                     currentSection = trimmed.Substr(1, trimmed.Length() - 2);
                                                     if (currentSection == "WorldState")
                                                     {
                                                         inWorldState = true;
                                                         worldStateBuffer = "";
                                                     }
                                                     else if (currentSection == "Script")
                                                     {
                                                         inScript = true;
                                                         scriptBuffer = "";
                                                     }
                                                     return true;
                                                 }

                                                 if (inWorldState)
                                                 {
                                                     worldStateBuffer += line + "\n";
                                                     return true;
                                                 }

                                                 if (inScript)
                                                 {
                                                     scriptBuffer += line + "\n";
                                                     return true;
                                                 }

                                                 if (trimmed.IsEmpty())
                                                     return true;

                                                 int eqIdx = trimmed.Find("=");
                                                 if (eqIdx == -1)
                                                     return true;

                                                 TEString key = trimmed.Substr(0, eqIdx).Trim();
                                                 TEString val = trimmed.Substr(eqIdx + 1).Trim();

                                                 if (currentSection == "TimeEngine.SaveGame")
                                                 {
                                                     if (key == "Version")
                                                         Version = TECast<uint32_t>(val.ToInt());
                                                     else if (key == "SlotName")
                                                         SlotName = val;
                                                     else if (key == "Timestamp")
                                                         Timestamp = TECast<uint64_t>(val.ToInt());
                                                     else if (key == "PlaytimeSeconds")
                                                         PlaytimeSeconds = val.ToFloat();
                                                 }
                                                 else if (currentSection == "IntData")
                                                 {
                                                     m_IntData[key] = TECast<int64_t>(val.ToInt());
                                                 }
                                                 else if (currentSection == "FloatData")
                                                 {
                                                     m_FloatData[key] = TECast<double>(val.ToFloat());
                                                 }
                                                 else if (currentSection == "StringData")
                                                 {
                                                     m_StringData[key] = val;
                                                 }
                                                 else if (currentSection == "BoolData")
                                                 {
                                                     m_BoolData[key] = (val.ToLower() == "true" || val == "1");
                                                 }

                                                 return true;
                                             });

    if (inWorldState)
    {
        m_SerializedWorldState = worldStateBuffer.Trim();
    }
    if (inScript)
    {
        m_SourceText = scriptBuffer;
    }

    return success;
}

void SaveGame::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SlotName = m_Name;
    SaveToFile(path);
}
