#include "PreRequisites.h"
#include "DataAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(DataAsset);

TEString DataPropertyValue::DefaultTypeName(EDataPropertyType type)
{
    switch (type)
    {
    case EDataPropertyType::Int:
        return "Int";
    case EDataPropertyType::Int64:
        return "Int64";
    case EDataPropertyType::Float:
        return "Float";
    case EDataPropertyType::Double:
        return "Double";
    case EDataPropertyType::Bool:
        return "Bool";
    case EDataPropertyType::String:
        return "String";
    case EDataPropertyType::Vector2:
        return "Vector2";
    case EDataPropertyType::Vector3:
        return "Vector3";
    case EDataPropertyType::Vector4:
        return "Vector4";
    case EDataPropertyType::Color:
        return "Color";
    case EDataPropertyType::AssetHandle:
        return "Asset";
    case EDataPropertyType::ObjectRef:
        return "Object";
    case EDataPropertyType::Enum:
        return "Enum";
    case EDataPropertyType::Struct:
        return "Struct";
    case EDataPropertyType::ClassRef:
        return "Class";
    case EDataPropertyType::Array:
        return "Array";
    case EDataPropertyType::Map:
        return "Map";
    case EDataPropertyType::Set:
        return "Set";
    }
    return "String";
}

EDataPropertyType DataPropertyValue::TypeFromTypeName(const TEString &typeName)
{
    if (typeName.Equals("Int", ESearchCase::IgnoreCase) || typeName.Equals("int32", ESearchCase::IgnoreCase))
        return EDataPropertyType::Int;
    if (typeName.Equals("Int64", ESearchCase::IgnoreCase))
        return EDataPropertyType::Int64;
    if (typeName.Equals("Float", ESearchCase::IgnoreCase) || typeName.Equals("float32", ESearchCase::IgnoreCase))
        return EDataPropertyType::Float;
    if (typeName.Equals("Double", ESearchCase::IgnoreCase) || typeName.Equals("float64", ESearchCase::IgnoreCase))
        return EDataPropertyType::Double;
    if (typeName.Equals("Bool", ESearchCase::IgnoreCase))
        return EDataPropertyType::Bool;
    if (typeName.Equals("String", ESearchCase::IgnoreCase) || typeName.Equals("TEString", ESearchCase::IgnoreCase))
        return EDataPropertyType::String;
    if (typeName.Equals("Vector2", ESearchCase::IgnoreCase) || typeName.Equals("TEVector2", ESearchCase::IgnoreCase))
        return EDataPropertyType::Vector2;
    if (typeName.Equals("Vector3", ESearchCase::IgnoreCase) || typeName.Equals("TEVector", ESearchCase::IgnoreCase))
        return EDataPropertyType::Vector3;
    if (typeName.Equals("Vector4", ESearchCase::IgnoreCase) || typeName.Equals("TEVector4", ESearchCase::IgnoreCase))
        return EDataPropertyType::Vector4;
    if (typeName.Equals("Color", ESearchCase::IgnoreCase) || typeName.Equals("TEColor", ESearchCase::IgnoreCase))
        return EDataPropertyType::Color;
    if (typeName.Equals("AssetHandle", ESearchCase::IgnoreCase))
        return EDataPropertyType::AssetHandle;
    if (typeName.Equals("Object", ESearchCase::IgnoreCase) || typeName.Equals("ObjectRef", ESearchCase::IgnoreCase))
        return EDataPropertyType::ObjectRef;

    auto &reg = TEReflectionRegistry::Get();
    if (const TETypeDescriptor *desc = reg.FindDescriptor(typeName))
    {
        switch (desc->Kind)
        {
        case TETypeKind::Enum:
            return EDataPropertyType::Enum;
        case TETypeKind::Struct:
            return EDataPropertyType::Struct;
        case TETypeKind::Asset:
            return EDataPropertyType::AssetHandle;
        case TETypeKind::Class:
            return EDataPropertyType::ClassRef;
        case TETypeKind::Primitive:
            return EDataPropertyType::String;
        }
    }

    return EDataPropertyType::String;
}

DataPropertyValue DataPropertyValue::CreateDefaultForType(const TEString &typeName, TEContainerKind container,
                                                          const TEString &keyTypeName)
{
    DataPropertyValue val;
    val.Container = container;
    if (container == TEContainerKind::Array)
    {
        val.Type = EDataPropertyType::Array;
        val.SetTypeName(typeName);
        val.EnsureArrayElements();
        return val;
    }
    if (container == TEContainerKind::Map)
    {
        val.Type = EDataPropertyType::Map;
        val.SetTypeName(typeName);
        val.SetKeyTypeName(keyTypeName.IsEmpty() ? TEString("String") : keyTypeName);
        val.EnsureMapEntries();
        return val;
    }
    if (container == TEContainerKind::Set)
    {
        val.Type = EDataPropertyType::Set;
        val.SetTypeName(typeName);
        val.EnsureSetElements();
        return val;
    }

    val.Type = TypeFromTypeName(typeName);
    val.TypeId = TEReflectionRegistry::Get().InternTypeId(typeName);

    switch (val.Type)
    {
    case EDataPropertyType::Int:
        val.IntVal = 0;
        break;
    case EDataPropertyType::Int64:
        val.Int64Val = 0;
        break;
    case EDataPropertyType::Float:
        val.FloatVal = 0.0f;
        break;
    case EDataPropertyType::Double:
        val.DoubleVal = 0.0;
        break;
    case EDataPropertyType::Bool:
        val.BoolVal = false;
        break;
    case EDataPropertyType::String:
        val.SetStringVal("");
        val.SetTypeName(typeName);
        break;
    case EDataPropertyType::Vector2:
        val.Vec2Val = TEVector2(0.0f, 0.0f);
        break;
    case EDataPropertyType::Vector3:
        val.Vec3Val = TEVector(0.0f, 0.0f, 0.0f);
        break;
    case EDataPropertyType::Vector4:
        val.Vec4Val = TEVector4(0.0f, 0.0f, 0.0f, 0.0f);
        break;
    case EDataPropertyType::Color:
        val.ColorVal = TEColor(1.0f, 1.0f, 1.0f, 1.0f);
        break;
    case EDataPropertyType::AssetHandle:
    case EDataPropertyType::ObjectRef:
        val.HandleVal = 0;
        val.SetTypeName(typeName);
        break;
    case EDataPropertyType::Enum:
    {
        val.EnumVal = 0;
        val.SetTypeName(typeName);
        if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(typeName))
        {
            if (en->Entries.Num() > 0)
            {
                val.EnumVal = en->Entries[0].Value;
                val.SetEnumName(en->Entries[0].Name);
            }
        }
        break;
    }
    case EDataPropertyType::Struct:
    {
        val.SetTypeName(typeName);
        auto &fields = val.EnsureStructFields();
        if (const TEStruct *st = TEReflectionRegistry::Get().FindStruct(typeName))
        {
            for (size_t i = 0; i < st->Properties.Num(); ++i)
            {
                const TEProperty &prop = st->Properties[i];
                fields[prop.GetName()] = CreateDefaultForType(prop.GetTypeName(), prop.GetContainerKind());
            }
        }
        break;
    }
    case EDataPropertyType::ClassRef:
        val.SetTypeName(typeName);
        val.SetClassRefName("");
        break;
    case EDataPropertyType::Array:
        val.SetTypeName(typeName);
        val.EnsureArrayElements();
        break;
    case EDataPropertyType::Map:
        val.SetTypeName(typeName);
        val.EnsureMapEntries();
        break;
    case EDataPropertyType::Set:
        val.SetTypeName(typeName);
        val.EnsureSetElements();
        break;
    }
    return val;
}

TEString DataPropertyValue::ToString() const
{
    if (Container == TEContainerKind::Array || Type == EDataPropertyType::Array)
    {
        TEString out;
        if (const auto *elems = GetArrayElements())
        {
            for (size_t i = 0; i < elems->Num(); ++i)
            {
                if (i > 0)
                    out += ";";
                out += (*elems)[i].ToString();
            }
        }
        return out;
    }

    if (Container == TEContainerKind::Map || Type == EDataPropertyType::Map)
    {
        TEString out;
        if (const auto *entries = GetMapEntries())
        {
            for (size_t i = 0; i < entries->Num(); ++i)
            {
                if (i > 0)
                    out += ";";
                out += (*entries)[i].Key.ToString() + "=" + (*entries)[i].Value.ToString();
            }
        }
        return out;
    }
    if (Container == TEContainerKind::Set || Type == EDataPropertyType::Set)
    {
        TEString out;
        if (const auto *elems = GetSetElements())
        {
            for (size_t i = 0; i < elems->Num(); ++i)
            {
                if (i > 0)
                    out += ";";
                out += (*elems)[i].ToString();
            }
        }
        return out;
    }

    switch (Type)
    {
    case EDataPropertyType::Int:
        return TEString::FromInt(IntVal);
    case EDataPropertyType::Int64:
        return TEString::FromInt64(Int64Val);
    case EDataPropertyType::Float:
        return TEString::FromFloat(FloatVal);
    case EDataPropertyType::Double:
        return TEString::FromDouble(DoubleVal);
    case EDataPropertyType::Bool:
        return BoolVal ? "true" : "false";
    case EDataPropertyType::String:
        return GetStringVal();
    case EDataPropertyType::Vector2:
        return TEString::FromFloat(Vec2Val.x) + " " + TEString::FromFloat(Vec2Val.y);
    case EDataPropertyType::Vector3:
        return TEString::FromFloat(Vec3Val.x) + " " + TEString::FromFloat(Vec3Val.y) + " " +
               TEString::FromFloat(Vec3Val.z);
    case EDataPropertyType::Vector4:
        return TEString::FromFloat(Vec4Val.x) + " " + TEString::FromFloat(Vec4Val.y) + " " +
               TEString::FromFloat(Vec4Val.z) + " " + TEString::FromFloat(Vec4Val.w);
    case EDataPropertyType::Color:
        return TEString::FromFloat(ColorVal.r) + " " + TEString::FromFloat(ColorVal.g) + " " +
               TEString::FromFloat(ColorVal.b) + " " + TEString::FromFloat(ColorVal.a);
    case EDataPropertyType::AssetHandle:
    case EDataPropertyType::ObjectRef:
        return TEString::FromUInt64(HandleVal);
    case EDataPropertyType::Enum:
        return Complex && !Complex->EnumName.IsEmpty()
                   ? Complex->EnumName
                   : TEString::FromInt64(EnumVal);
    case EDataPropertyType::ClassRef:
        return GetClassRefName();
    case EDataPropertyType::Struct:
    {
        TEString out;
        if (const auto *fields = GetStructFields())
        {
            bool first = true;
            for (const auto &[fieldName, fieldVal] : *fields)
            {
                if (!first)
                    out += ";";
                out += fieldName + ":" + fieldVal.GetTypeName() + ":" + fieldVal.ToString();
                first = false;
            }
        }
        return out;
    }
    default:
        return "";
    }
}

DataPropertyValue DataPropertyValue::FromString(EDataPropertyType type, const TEString &str, const TEString &typeName)
{
    DataPropertyValue val;
    val.Type = type;
    if (!typeName.IsEmpty())
        val.SetTypeName(typeName);

    switch (type)
    {
    case EDataPropertyType::Int:
        val.IntVal = str.ToInt();
        break;
    case EDataPropertyType::Int64:
        val.Int64Val = str.ToInt64();
        break;
    case EDataPropertyType::Float:
        val.FloatVal = str.ToFloat();
        break;
    case EDataPropertyType::Double:
        val.DoubleVal = str.ToDouble();
        break;
    case EDataPropertyType::Bool:
        val.BoolVal = (str == "true" || str == "1");
        break;
    case EDataPropertyType::String:
        val.SetStringVal(str);
        break;
    case EDataPropertyType::Vector2:
    {
        TEArray<TEString> parts = str.Split(' ');
        if (parts.Num() >= 2)
        {
            val.Vec2Val.x = parts[0].ToFloat();
            val.Vec2Val.y = parts[1].ToFloat();
        }
        break;
    }
    case EDataPropertyType::Vector3:
    {
        TEArray<TEString> parts = str.Split(' ');
        if (parts.Num() >= 3)
        {
            val.Vec3Val.x = parts[0].ToFloat();
            val.Vec3Val.y = parts[1].ToFloat();
            val.Vec3Val.z = parts[2].ToFloat();
        }
        break;
    }
    case EDataPropertyType::Vector4:
    {
        TEArray<TEString> parts = str.Split(' ');
        if (parts.Num() >= 4)
        {
            val.Vec4Val.x = parts[0].ToFloat();
            val.Vec4Val.y = parts[1].ToFloat();
            val.Vec4Val.z = parts[2].ToFloat();
            val.Vec4Val.w = parts[3].ToFloat();
        }
        break;
    }
    case EDataPropertyType::Color:
    {
        TEArray<TEString> parts = str.Split(' ');
        float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
        if (parts.Num() >= 4)
        {
            r = parts[0].ToFloat();
            g = parts[1].ToFloat();
            b = parts[2].ToFloat();
            a = parts[3].ToFloat();
        }
        val.ColorVal = TEColor(r, g, b, a);
        break;
    }
    case EDataPropertyType::AssetHandle:
    case EDataPropertyType::ObjectRef:
        val.HandleVal = str.ToUInt64();
        break;
    case EDataPropertyType::Enum:
    {
        val.EnumVal = 0;
        if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(typeName))
        {
            int64_t parsed = 0;
            if (en->FindValueByName(str, parsed))
            {
                val.EnumVal = parsed;
                val.SetEnumName(str);
                break;
            }
        }
        val.EnumVal = str.ToInt64();
        val.SetEnumName(str);
        break;
    }
    case EDataPropertyType::ClassRef:
        val.SetClassRefName(str);
        break;
    case EDataPropertyType::Struct:
    {
        auto &fields = val.EnsureStructFields();
        TEArray<TEString> pairs = str.Split(";");
        for (size_t i = 0; i < pairs.Num(); ++i)
        {
            int c1 = pairs[i].Find(":");
            if (c1 < 0)
                continue;
            TEString fieldName = pairs[i].Left(c1);
            TEString rest = pairs[i].Mid(c1 + 1);
            int c2 = rest.Find(":");
            if (c2 < 0)
                continue;
            TEString fieldType = rest.Left(c2);
            TEString fieldValStr = rest.Mid(c2 + 1);
            fields[fieldName] = FromString(TypeFromTypeName(fieldType), fieldValStr, fieldType);
        }
        break;
    }
    case EDataPropertyType::Array:
    {
        val.Container = TEContainerKind::Array;
        auto &elems = val.EnsureArrayElements();
        if (!str.IsEmpty())
        {
            TEArray<TEString> items = str.Split(';');
            EDataPropertyType elemType = TypeFromTypeName(typeName);
            for (size_t i = 0; i < items.Num(); ++i)
            {
                elems.Add(FromString(elemType, items[i], typeName));
            }
        }
        break;
    }
    case EDataPropertyType::Map:
    {
        val.Container = TEContainerKind::Map;
        auto &entries = val.EnsureMapEntries();
        if (!str.IsEmpty())
        {
            TEArray<TEString> items = str.Split(';');
            EDataPropertyType valType = TypeFromTypeName(typeName);
            for (size_t i = 0; i < items.Num(); ++i)
            {
                int eq = items[i].Find("=");
                if (eq < 0)
                    continue;
                TEString k = items[i].Left(static_cast<size_t>(eq));
                TEString v = items[i].Mid(static_cast<size_t>(eq + 1));
                entries.Add({FromString(EDataPropertyType::String, k, "String"), FromString(valType, v, typeName)});
            }
        }
        break;
    }
    case EDataPropertyType::Set:
    {
        val.Container = TEContainerKind::Set;
        auto &elems = val.EnsureSetElements();
        if (!str.IsEmpty())
        {
            TEArray<TEString> items = str.Split(';');
            EDataPropertyType elemType = TypeFromTypeName(typeName);
            for (size_t i = 0; i < items.Num(); ++i)
            {
                elems.Add(FromString(elemType, items[i], typeName));
            }
        }
        break;
    }
    }
    return val;
}

static TEString ContainerToString(TEContainerKind container)
{
    switch (container)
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

DataAsset::DataAsset() {}

DataAsset::DataAsset(const TEString &name, const TEString &typeName) : m_Name(name), m_DataAssetTypeName(typeName) {}

TERef<Asset> DataAsset::Clone() const
{
    auto copy = CreateRef<DataAsset>(m_Name, m_DataAssetTypeName);
    copy->m_Properties = m_Properties;
    return copy;
}

bool DataAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("DataAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    m_Handle = AssetRegistry::RegisterPath(path);
    m_Properties.Clear();

    bool firstNonEmpty = true;
    bool success = TEFileSystem::ForEachLine(path,
                                             [this, &firstNonEmpty](const TEString &line)
                                             {
                                                 TEString trimmed = line.Trim();
                                                 if (trimmed.IsEmpty())
                                                     return true;

                                                 if (firstNonEmpty)
                                                 {
                                                     firstNonEmpty = false;
                                                     int32 colonIdx = trimmed.Find(":");
                                                     if (colonIdx > 0 && !trimmed.StartsWith("Type:") &&
                                                         !trimmed.StartsWith("PropertyCount:") &&
                                                         !trimmed.StartsWith("Property:"))
                                                     {
                                                         m_DataAssetTypeName = trimmed.Substr(0, colonIdx).Trim();
                                                         m_Name = trimmed.Substr(colonIdx + 1).Trim();
                                                         return true;
                                                     }
                                                 }

                                                 if (line.StartsWith("DataAsset: "))
                                                 {
                                                     m_Name = line.Mid(11).Trim();
                                                 }
                                                 else if (line.StartsWith("Type: "))
                                                 {
                                                     m_DataAssetTypeName = line.Mid(6).Trim();
                                                 }
                                                 else if (line.StartsWith("Property: "))
                                                 {
                                                     TEString content = line.Mid(10);
                                                     TEArray<TEString> parts = content.Split('|');
                                                     if (parts.Num() >= 4)
                                                     {
                                                         // Format: name|TypeName|Container|Value
                                                         TEString typeName = parts[1];
                                                         bool isArray = parts[2].Equals("Array", ESearchCase::IgnoreCase);
                                                         EDataPropertyType type = isArray ? EDataPropertyType::Array : DataPropertyValue::TypeFromTypeName(typeName);
                                                         DataPropertyValue val = DataPropertyValue::FromString(type, parts[3], typeName);
                                                         val.Container = isArray ? TEContainerKind::Array : TEContainerKind::Single;
                                                         m_Properties[parts[0]] = val;
                                                     }
                                                     else if (parts.Num() == 3)
                                                     {
                                                         TEString typeName = parts[1];
                                                         EDataPropertyType type = DataPropertyValue::TypeFromTypeName(typeName);
                                                         DataPropertyValue val = DataPropertyValue::FromString(type, parts[2], typeName);
                                                         m_Properties[parts[0]] = val;
                                                     }
                                                 }
                                                 return true;
                                             });

    return success;
}

bool DataAsset::SaveToFile(const TEString &path)
{
    TEString headerType = m_DataAssetTypeName.IsEmpty() ? "DataAsset" : m_DataAssetTypeName;
    TEString content;
    content += headerType + ": " + m_Name + "\n";
    content += "Type: " + headerType + "\n";
    content += "PropertyCount: " + TEString::FromInt(m_Properties.Num()) + "\n";

    for (const auto &[key, val] : m_Properties)
    {
        content += "Property: " + key + "|" + val.GetTypeName() + "|" +
                   ContainerToString(val.Container) + "|" + val.ToString() + "\n";
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("DataAsset: Failed to open file for writing: {0}", path);
        return false;
    }
    return true;
}

void DataAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SaveToFile(path);
}

bool DataAsset::HasProperty(const TEString &propName) const { return m_Properties.Find(propName) != nullptr; }

void DataAsset::SetProperty(const TEString &propName, const DataPropertyValue &value)
{
    m_Properties[propName] = value;
}

DataPropertyValue DataAsset::GetProperty(const TEString &propName) const
{
    auto *found = m_Properties.Find(propName);
    if (found)
        return *found;
    return DataPropertyValue{};
}

void DataAsset::RemoveProperty(const TEString &propName) { m_Properties.Remove(propName); }

int DataAsset::GetInt(const TEString &propName, int defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->IntVal : defaultVal;
}

void DataAsset::SetInt(const TEString &propName, int val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Int;
    prop.IntVal = val;
    m_Properties[propName] = prop;
}

int64_t DataAsset::GetInt64(const TEString &propName, int64_t defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->Int64Val : defaultVal;
}

void DataAsset::SetInt64(const TEString &propName, int64_t val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Int64;
    prop.Int64Val = val;
    m_Properties[propName] = prop;
}

float DataAsset::GetFloat(const TEString &propName, float defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->FloatVal : defaultVal;
}

void DataAsset::SetFloat(const TEString &propName, float val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Float;
    prop.FloatVal = val;
    m_Properties[propName] = prop;
}

double DataAsset::GetDouble(const TEString &propName, double defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->DoubleVal : defaultVal;
}

void DataAsset::SetDouble(const TEString &propName, double val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Double;
    prop.DoubleVal = val;
    m_Properties[propName] = prop;
}

bool DataAsset::GetBool(const TEString &propName, bool defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->BoolVal : defaultVal;
}

void DataAsset::SetBool(const TEString &propName, bool val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Bool;
    prop.BoolVal = val;
    m_Properties[propName] = prop;
}

TEString DataAsset::GetString(const TEString &propName, const TEString &defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->GetStringVal() : defaultVal;
}

void DataAsset::SetString(const TEString &propName, const TEString &val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::String;
    prop.SetStringVal(val);
    m_Properties[propName] = prop;
}

TEVector2 DataAsset::GetVector2(const TEString &propName, const TEVector2 &defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->Vec2Val : defaultVal;
}

void DataAsset::SetVector2(const TEString &propName, const TEVector2 &val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Vector2;
    prop.Vec2Val = val;
    m_Properties[propName] = prop;
}

TEVector4 DataAsset::GetVector4(const TEString &propName, const TEVector4 &defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->Vec4Val : defaultVal;
}

void DataAsset::SetVector4(const TEString &propName, const TEVector4 &val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Vector4;
    prop.Vec4Val = val;
    m_Properties[propName] = prop;
}

TEColor DataAsset::GetColor(const TEString &propName, const TEColor &defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->ColorVal : defaultVal;
}

void DataAsset::SetColor(const TEString &propName, const TEColor &val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Color;
    prop.ColorVal = val;
    m_Properties[propName] = prop;
}

AssetHandle DataAsset::GetAssetHandle(const TEString &propName, AssetHandle defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return found ? found->HandleVal : defaultVal;
}

void DataAsset::SetAssetHandle(const TEString &propName, AssetHandle val)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::AssetHandle;
    prop.HandleVal = val;
    m_Properties[propName] = prop;
}

int64_t DataAsset::GetEnumValue(const TEString &propName, int64_t defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    return (found && found->Type == EDataPropertyType::Enum) ? found->EnumVal : defaultVal;
}

TEString DataAsset::GetEnumName(const TEString &propName, const TEString &defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    if (!found || found->Type != EDataPropertyType::Enum)
        return defaultVal;
    const TEString &name = found->GetEnumName();
    return name.IsEmpty() ? defaultVal : name;
}

void DataAsset::SetEnum(const TEString &propName, const TEString &enumTypeName, int64_t value,
                        const TEString &entryName)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Enum;
    prop.EnumVal = value;
    prop.SetTypeName(enumTypeName);
    if (!entryName.IsEmpty())
    {
        prop.SetEnumName(entryName);
    }
    else if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(enumTypeName))
    {
        TEString resolved = en->FindNameByValue(value);
        if (!resolved.IsEmpty())
            prop.SetEnumName(resolved);
    }
    m_Properties[propName] = prop;
}

const TEMap<TEString, DataPropertyValue> *DataAsset::GetStructFields(const TEString &propName) const
{
    auto *found = m_Properties.Find(propName);
    if (!found || found->Type != EDataPropertyType::Struct)
        return nullptr;
    return found->GetStructFields();
}

bool DataAsset::GetStructField(const TEString &propName, const TEString &fieldName, DataPropertyValue &outVal) const
{
    const auto *fields = GetStructFields(propName);
    if (!fields)
        return false;
    const auto *field = fields->Find(fieldName);
    if (!field)
        return false;
    outVal = *field;
    return true;
}

void DataAsset::SetStructField(const TEString &propName, const TEString &structTypeName, const TEString &fieldName,
                               const DataPropertyValue &val)
{
    auto *found = m_Properties.Find(propName);
    if (!found)
    {
        DataPropertyValue prop;
        prop.Type = EDataPropertyType::Struct;
        prop.SetTypeName(structTypeName);
        prop.EnsureStructFields().Add(fieldName, val);
        m_Properties[propName] = prop;
        return;
    }
    if (!structTypeName.IsEmpty())
        found->SetTypeName(structTypeName);
    found->EnsureStructFields()[fieldName] = val;
}

const TEArray<DataPropertyValue> *DataAsset::GetArray(const TEString &propName) const
{
    auto *found = m_Properties.Find(propName);
    if (!found)
        return nullptr;
    return found->GetArrayElements();
}

void DataAsset::SetArray(const TEString &propName, const TEString &elementTypeName,
                         const TEArray<DataPropertyValue> &elements)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::Array;
    prop.Container = TEContainerKind::Array;
    if (!elementTypeName.IsEmpty())
        prop.SetTypeName(elementTypeName);
    prop.EnsureArrayElements() = elements;
    m_Properties[propName] = prop;
}

TEString DataAsset::GetClassRefName(const TEString &propName, const TEString &defaultVal) const
{
    auto *found = m_Properties.Find(propName);
    if (!found || found->Type != EDataPropertyType::ClassRef)
        return defaultVal;
    const TEString &clsName = found->GetClassRefName();
    return clsName.IsEmpty() ? defaultVal : clsName;
}

void DataAsset::SetClassRef(const TEString &propName, const TEString &baseClassName, const TEString &selectedClassName)
{
    DataPropertyValue prop;
    prop.Type = EDataPropertyType::ClassRef;
    if (!baseClassName.IsEmpty())
        prop.SetTypeName(baseClassName);
    prop.SetClassRefName(selectedClassName);
    m_Properties[propName] = prop;
}

TEString DataAsset::SerializeRowString() const
{
    TEString result;
    bool first = true;
    for (const auto &[key, val] : m_Properties)
    {
        if (!first)
            result += "|";
        result += key;
        result += "=";
        result += val.GetTypeName();
        result += ":";
        result += val.ToString();
        first = false;
    }
    return result;
}

bool DataAsset::DeserializeRowString(const TEString &rowStr)
{
    m_Properties.Clear();
    auto parts = rowStr.Split("|");
    for (const auto &item : parts)
    {
        int eqPos = item.Find("=");
        if (eqPos < 0)
            continue;

        TEString key = item.Left(eqPos);
        TEString remainder = item.Mid(eqPos + 1);
        int colonPos = remainder.Find(":");
        if (colonPos < 0)
            continue;

        TEString typeStr = remainder.Left(colonPos);
        TEString valStr = remainder.Mid(colonPos + 1);

        EDataPropertyType type = DataPropertyValue::TypeFromTypeName(typeStr);
        DataPropertyValue val = DataPropertyValue::FromString(type, valStr, typeStr);
        m_Properties[key] = val;
    }
    return true;
}
