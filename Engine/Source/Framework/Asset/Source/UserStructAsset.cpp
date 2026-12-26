#include "PreRequisites.h"
#include "UserStructAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

void UserStructAsset::RemoveField(size_t index)
{
    if (index < Fields.Num())
        Fields.RemoveAt(index);
}

void UserStructAsset::RegisterInReflection() const
{
    if (Name.IsEmpty())
        return;

    auto &reg = TEReflectionRegistry::Get();
    if (!SourcePath.IsEmpty())
        reg.UnregisterTypesBySourcePath(SourcePath);

    TEStruct st(Name, "", 0, TETypeSource::EditorAsset, SourcePath);
    for (size_t i = 0; i < Fields.Num(); ++i)
    {
        const UserStructField &f = Fields[i];
        TEProperty prop(f.Name, f.TypeName, 0, 0, nullptr, nullptr, f.Container, f.DefaultValue.ToString());
        if (f.RareSpec)
            prop.ApplySpec(*f.RareSpec, TEMemberModifiers::Public());
        st.AddProperty(prop);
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
    int32 braceDepth = 0;
    int32 bracketDepth = 0;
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

static TEString SerializeFieldSpecLine(size_t idx, const TEPropertySpec &spec)
{
    TEString out = "FieldSpec: " + TEString::FromInt(TECast<int32>(idx));
    if (!spec.DisplayName.IsEmpty())
        out += "\tdn=" + spec.DisplayName;
    if (!spec.Tooltip.IsEmpty())
        out += "\ttt=" + spec.Tooltip;
    if (!spec.Category.IsEmpty())
        out += "\tcat=" + spec.Category;
    if (spec.Editability == TEPropertyEditability::ReadOnly)
        out += "\tro=1";
    if (spec.Persistence != TEPropertyPersistence::Default)
        out += "\tpers=" + TEString::FromInt(TECast<int32>(spec.Persistence));
    if (spec.RepType != TEPropertyRepType::None)
        out += "\trt=" + TEString::FromInt(TECast<int32>(spec.RepType));
    if (spec.RepMethod != TEPropertyRepMethod::Everyone)
        out += "\trm=" + TEString::FromInt(TECast<int32>(spec.RepMethod));
    if (spec.InitialOnly)
        out += "\tinit=1";
    if (spec.Reliability == TENetReliability::Unreliable)
        out += "\tunrel=1";
    if (!spec.OnRepFunc.IsEmpty())
        out += "\tonrep=" + spec.OnRepFunc;
    if (!spec.EditCondition.IsEmpty())
        out += "\tcond=" + spec.EditCondition;
    if (spec.EditConditionHides)
        out += "\thides=1";
    out += "\n";
    return out;
}

static void ParseFieldSpecLine(const TEString &payload, TEArray<UserStructField> &fields)
{
    TEArray<TEString> parts = payload.Split("\t");
    if (parts.Num() < 2)
        return;
    int32 idx = parts[0].ToInt();
    if (idx < 0 || TECast<size_t>(idx) >= fields.Num())
        return;
    TEPropertySpec &spec = fields[TECast<size_t>(idx)].EnsureSpec();
    for (size_t p = 1; p < parts.Num(); ++p)
    {
        const TEString &kv = parts[p];
        if (kv.StartsWith("dn="))
            spec.DisplayName = kv.Mid(3);
        else if (kv.StartsWith("tt="))
            spec.Tooltip = kv.Mid(3);
        else if (kv.StartsWith("cat="))
            spec.Category = kv.Mid(4);
        else if (kv == "ro=1")
            spec.Editability = TEPropertyEditability::ReadOnly;
        else if (kv.StartsWith("pers="))
            spec.Persistence = TECast<TEPropertyPersistence>(kv.Mid(5).ToInt());
        else if (kv.StartsWith("rt="))
            spec.RepType = TECast<TEPropertyRepType>(kv.Mid(3).ToInt());
        else if (kv.StartsWith("rm="))
            spec.RepMethod = TECast<TEPropertyRepMethod>(kv.Mid(3).ToInt());
        else if (kv == "init=1")
            spec.InitialOnly = true;
        else if (kv == "unrel=1")
            spec.Reliability = TENetReliability::Unreliable;
        else if (kv.StartsWith("onrep="))
            spec.OnRepFunc = kv.Mid(6);
        else if (kv.StartsWith("cond="))
            spec.EditCondition = kv.Mid(5);
        else if (kv == "hides=1")
            spec.EditConditionHides = true;
    }
    fields[TECast<size_t>(idx)].TrimSpecIfDefault();
}

bool UserStructAsset::LoadFromFile(UserStructAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("UserStructAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    outAsset.SourcePath = path;
    outAsset.Fields.Clear();

    bool ok = TEFileSystem::ForEachLine(
        path,
        [&](const TEString &line)
        {
            if (line.StartsWith("UserStruct: "))
            {
                outAsset.Name = line.Mid(12).Trim();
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
                    outAsset.Fields.Add(field);
                }
            }
            else if (line.StartsWith("FieldSpec: "))
            {
                ParseFieldSpecLine(line.Mid(11), outAsset.Fields);
            }
            return true;
        });
    if (ok)
        outAsset.RegisterInReflection();
    return ok;
}

bool UserStructAsset::SaveToFile(UserStructAsset &asset, const TEString &path)
{
    asset.SourcePath = path;
    TEString content;
    content += "UserStruct: " + asset.Name + "\n";
    content += "FieldCount: " + TEString::FromInt(TECast<int32>(asset.Fields.Num())) + "\n";
    for (size_t i = 0; i < asset.Fields.Num(); ++i)
    {
        const UserStructField &f = asset.Fields[i];
        TEString containerStr = UserStructContainerToString(f.Container);
        content += "Field: " + f.Name + "|" + f.TypeName + "|" + containerStr + "|" + f.DefaultValue.ToString() + "\n";
        if (f.RareSpec && !f.RareSpec->IsDefault())
            content += SerializeFieldSpecLine(i, *f.RareSpec);
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("UserStructAsset: Failed to write file: {0}", path);
        return false;
    }

    asset.RegisterInReflection();
    return true;
}

static AssetTypeDescriptor MakeUserStructAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "UserStruct";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<UserStructAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/UserStructIcon.png";
    desc.DefaultHoverDescription = "User-defined reflected struct asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<UserStructAsset>(h);
        if (!data)
            data = w.AddData<UserStructAsset>(h);
        return data && UserStructAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<UserStructAsset>(h);
        if (!data)
            return false;
        UserStructAsset copy = *data;
        return UserStructAsset::SaveToFile(copy, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<UserStructAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<UserStructAsset>(dst);
        if (!dstData)
            dstData = w.AddData<UserStructAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<UserStructAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewStruct" : name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        UserStructAsset st;
        st.Name = path.GetStem();
        UserStructAsset::SaveToFile(st, path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(UserStruct, MakeUserStructAssetDescriptor())
