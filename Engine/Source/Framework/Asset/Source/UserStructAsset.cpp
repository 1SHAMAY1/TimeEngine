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

    bool ok = TEFileSystem::ForEachLine(path,
                                        [this](const TEString &line)
                                        {
                                            if (line.StartsWith("UserStruct: "))
                                            {
                                                m_Name = line.Mid(12).Trim();
                                            }
                                            else if (line.StartsWith("Field: "))
                                            {
                                                TEArray<TEString> parts = line.Mid(7).Split('|');
                                                if (parts.Num() >= 3)
                                                {
                                                    UserStructField field;
                                                    field.Name = parts[0];
                                                    field.TypeName = parts[1];
                                                    field.Container = parts[2].Equals("Array", ESearchCase::IgnoreCase)
                                                                          ? TEContainerKind::Array
                                                                          : TEContainerKind::Single;
                                                    if (parts.Num() >= 4)
                                                    {
                                                        EDataPropertyType t = field.Container == TEContainerKind::Array
                                                                                  ? EDataPropertyType::Array
                                                                                  : DataPropertyValue::TypeFromTypeName(field.TypeName);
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
        TEString containerStr = f.Container == TEContainerKind::Array ? "Array" : "Single";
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
