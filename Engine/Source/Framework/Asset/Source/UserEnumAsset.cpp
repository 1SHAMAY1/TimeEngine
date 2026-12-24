#include "PreRequisites.h"
#include "UserEnumAsset.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"
#include "AssetManager.hpp"

TE_REGISTER_ASSET(UserEnumAsset);

UserEnumAsset::UserEnumAsset(const TEString &name) : m_Name(name) {}

TERef<Asset> UserEnumAsset::Clone() const
{
    auto copy = CreateRef<UserEnumAsset>(m_Name);
    copy->m_Entries = m_Entries;
    copy->m_SourcePath = m_SourcePath;
    copy->m_IsBitmask = m_IsBitmask;
    return copy;
}

void UserEnumAsset::AddEntry(const TEString &name, int64_t value, const TEString &displayName)
{
    m_Entries.Add(TEEnumEntry(name, value, displayName));
}

void UserEnumAsset::RemoveEntry(size_t index)
{
    if (index < m_Entries.Num())
        m_Entries.RemoveAt(index);
}

void UserEnumAsset::RegisterInReflection() const
{
    if (m_Name.IsEmpty())
        return;

    auto &reg = TEReflectionRegistry::Get();
    if (!m_SourcePath.IsEmpty())
        reg.UnregisterTypesBySourcePath(m_SourcePath);

    TEReflectedEnum en(m_Name, TETypeSource::EditorAsset, m_SourcePath);
    en.Entries = m_Entries;
    en.IsBitmask = m_IsBitmask;
    reg.RegisterEnum(en);
}

bool UserEnumAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("UserEnumAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    m_SourcePath = path;
    m_Handle = AssetRegistry::RegisterPath(path);
    m_Entries.Clear();
    m_IsBitmask = false;

    bool ok = TEFileSystem::ForEachLine(path,
                                        [this](const TEString &line)
                                        {
                                            if (line.StartsWith("UserEnum: "))
                                            {
                                                m_Name = line.Mid(10).Trim();
                                            }
                                            else if (line.StartsWith("Bitmask: "))
                                            {
                                                TEString bStr = line.Mid(9).Trim();
                                                m_IsBitmask =
                                                    (bStr == "1" || bStr.Equals("true", ESearchCase::IgnoreCase));
                                            }
                                            else if (line.StartsWith("Entry: "))
                                            {
                                                TEArray<TEString> parts = line.Mid(7).Split('|');
                                                if (parts.Num() >= 2)
                                                {
                                                    TEString name = parts[0];
                                                    int64_t value = parts[1].ToInt64();
                                                    TEString display = parts.Num() >= 3 ? parts[2] : name;
                                                    m_Entries.Add(TEEnumEntry(name, value, display));
                                                }
                                            }
                                            return true;
                                        });
    if (ok)
        RegisterInReflection();
    return ok;
}

bool UserEnumAsset::SaveToFile(const TEString &path)
{
    m_SourcePath = path;
    TEString content;
    content += "UserEnum: " + m_Name + "\n";
    content += TEString("Bitmask: ") + (m_IsBitmask ? "1" : "0") + "\n";
    content += "EntryCount: " + TEString::FromInt(m_Entries.Num()) + "\n";
    for (size_t i = 0; i < m_Entries.Num(); ++i)
    {
        const TEEnumEntry &e = m_Entries[i];
        content += "Entry: " + e.Name + "|" + TEString::FromInt64(e.Value) + "|" + e.DisplayName + "\n";
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("UserEnumAsset: Failed to write file: {0}", path);
        return false;
    }

    RegisterInReflection();
    return true;
}

void UserEnumAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SaveToFile(path);
}
