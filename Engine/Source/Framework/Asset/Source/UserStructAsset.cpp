#include "PreRequisites.h"
#include "UserStructAsset.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"
#include "AssetManager.hpp"

TE_REGISTER_ASSET(UserStructAsset);

UserStructAsset::UserStructAsset(const TEString &name) : m_Name(name) {}

TERef<Asset> UserStructAsset::Clone() const
{
    auto copy = CreateRef<UserStructAsset>(m_Name);
    copy->m_Fields = m_Fields;
    copy->m_SourcePath = m_SourcePath;
    return copy;
}

void UserStructAsset::RemoveField(size_t index)
{
    if (index < m_Fields.Num())
        m_Fields.RemoveAt(index);
}

void UserStructAsset::RegisterInReflection() const
{
    if (m_Name.IsEmpty())
        return;

    auto &reg = TEReflectionRegistry::Get();
    if (!m_SourcePath.IsEmpty())
        reg.UnregisterTypesBySourcePath(m_SourcePath);

    TEStruct st(m_Name, "", 0, TETypeSource::EditorAsset, m_SourcePath);
    for (size_t i = 0; i < m_Fields.Num(); ++i)
    {
        const UserStructField &f = m_Fields[i];
        st.AddProperty(TEProperty(f.Name, f.TypeName, 0, 0, nullptr, nullptr, f.Container, f.DefaultValue.ToString()));
    }
    reg.RegisterStruct(st);
}

static TEContainerKind UserStructContainerFromString(const TEString &s)
{
    if (s.Equals("Array", ESearchCase::IgnoreCase))
        return TEContainerKind::Array;
    if (s.Equals("Map", ESearchCase::IgnoreCase))
        return TEContainerKind::Map;
    if (s.Equals("Set", ESearchCase::IgnoreCase))
        return TEContainerKind::Set;
    return TEContainerKind::Single;
}

static TEString UserStructContainerToString(TEContainerKind c)
{
    switch (c)
    {
    case TEContainerKind::Array:
        return "Array";
    case TEContainerKind::Map:
        return "Map";
    case TEContainerKind::Set:
        return "Set";
    default:
        return "Single";
    }
}

static TEArray<TEString> SplitUserStructTopLevel(const TEString &str, char delim)
{
    TEArray<TEString> parts;
    const char *raw = str.c_str();
    size_t len = str.Len();
    int braceDepth = 0;
    int bracketDepth = 0;
    bool escaped = false;
    size_t start = 0;
    for (size_t i = 0; i < len; ++i)
    {
        char c = raw[i];
        if (escaped)
        {
            escaped = false;
            continue;
        }
        if (c == '\\')
        {
            escaped = true;
            continue;
        }
        if (c == '{')
            ++braceDepth;
        else if (c == '}' && braceDepth > 0)
            --braceDepth;
        else if (c == '[')
            ++bracketDepth;
        else if (c == ']' && bracketDepth > 0)
            --bracketDepth;
        else if (c == delim && braceDepth == 0 && bracketDepth == 0)
        {
            parts.Add(str.Substr(start, i - start));
            start = i + 1;
        }
    }
    if (start <= len)
    {
        TEString tail = str.Substr(start, len - start);
        if (!tail.IsEmpty() || !parts.IsEmpty())
            parts.Add(tail);
    }
    return parts;
}

bool UserStructAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("UserStructAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    m_SourcePath = path;
    m_Handle = AssetRegistry::RegisterPath(path);
    m_Fields.Clear();

    bool ok = TEFileSystem::ForEachLine(
        path,
        [this](const TEString &line)
        {
            if (line.StartsWith("UserStruct: "))
            {
                m_Name = line.Mid(12).Trim();
            }
            else if (line.StartsWith("Field: "))
            {
                TEArray<TEString> parts = SplitUserStructTopLevel(line.Mid(7), '|');
                if (parts.Num() >= 3)
                {
                    UserStructField field;
                    field.Name = parts[0];
                    field.TypeName = parts[1];
                    field.Container = UserStructContainerFromString(parts[2]);
                    if (parts.Num() >= 4)
                    {
                        EDataPropertyType t = DataPropertyValue::TypeFromTypeName(field.TypeName);
                        if (field.Container == TEContainerKind::Array)
                            t = EDataPropertyType::Array;
                        else if (field.Container == TEContainerKind::Map)
                            t = EDataPropertyType::Map;
                        else if (field.Container == TEContainerKind::Set)
                            t = EDataPropertyType::Set;
                        field.DefaultValue = DataPropertyValue::FromString(t, parts[3], field.TypeName);
                        field.DefaultValue.Container = field.Container;
                    }
                    else
                    {
                        field.DefaultValue = DataPropertyValue::CreateDefaultForType(field.TypeName, field.Container);
                    }
                    m_Fields.Add(field);
                }
            }
            return true;
        });
    if (ok)
        RegisterInReflection();
    return ok;
}

bool UserStructAsset::SaveToFile(const TEString &path)
{
    m_SourcePath = path;
    TEString content;
    content += "UserStruct: " + m_Name + "\n";
    content += "FieldCount: " + TEString::FromInt(m_Fields.Num()) + "\n";
    for (size_t i = 0; i < m_Fields.Num(); ++i)
    {
        const UserStructField &f = m_Fields[i];
        TEString containerStr = UserStructContainerToString(f.Container);
        content += "Field: " + f.Name + "|" + f.TypeName + "|" + containerStr + "|" + f.DefaultValue.ToString() + "\n";
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("UserStructAsset: Failed to write file: {0}", path);
        return false;
    }

    RegisterInReflection();
    return true;
}

void UserStructAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SaveToFile(path);
}
