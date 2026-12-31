#include "PreRequisites.h"
#include "DataAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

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
    if (reg.FindAssetType(typeName) != nullptr)
        return EDataPropertyType::AssetHandle;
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

static TEString EscapeScalar(const TEString &in)
{
    TEString out;
    const char *raw = in.c_str();
    size_t len = in.Len();
    for (size_t i = 0; i < len; ++i)
    {
        char c = raw[i];
        if (c == '\\' || c == '|' || c == ';' || c == ':' || c == '=' || c == '{' || c == '}' || c == '[' || c == ']')
        {
            out += '\\';
        }
        out += c;
    }
    return out;
}

static TEString UnescapeScalar(const TEString &in)
{
    TEString out;
    const char *raw = in.c_str();
    size_t len = in.Len();
    for (size_t i = 0; i < len; ++i)
    {
        if (raw[i] == '\\' && i + 1 < len)
        {
            ++i;
            out += raw[i];
        }
        else
        {
            out += raw[i];
        }
    }
    return out;
}

static TEArray<TEString> SplitTopLevel(const TEString &str, char delim)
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

static int FindTopLevel(const TEString &str, char target)
{
    const char *raw = str.c_str();
    size_t len = str.Len();
    int braceDepth = 0;
    int bracketDepth = 0;
    bool escaped = false;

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
        else if (c == target && braceDepth == 0 && bracketDepth == 0)
            return TECast<int>(i);
    }
    return -1;
}

static TEString StripBalancedWrapper(const TEString &str, char openCh, char closeCh)
{
    size_t len = str.Len();
    if (len < 2 || str[0] != openCh || str[len - 1] != closeCh)
        return str;

    const char *raw = str.c_str();
    int depth = 0;
    bool escaped = false;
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
        if (c == openCh)
            ++depth;
        else if (c == closeCh)
        {
            --depth;
            if (depth == 0 && i < len - 1)
                return str; // Closes before end; not a single outer wrapper
        }
    }
    return (depth == 0) ? str.Substr(1, len - 2) : str;
}

static TEContainerKind ContainerFromString(const TEString &containerStr)
{
    if (containerStr.Equals("Array", ESearchCase::IgnoreCase))
        return TEContainerKind::Array;
    if (containerStr.Equals("Map", ESearchCase::IgnoreCase))
        return TEContainerKind::Map;
    if (containerStr.Equals("Set", ESearchCase::IgnoreCase))
        return TEContainerKind::Set;
    return TEContainerKind::Single;
}

static TEString EncodeFieldTypeSpec(const DataPropertyValue &val)
{
    if (val.Container == TEContainerKind::Array || val.Type == EDataPropertyType::Array)
        return "Array<" + val.GetTypeName() + ">";
    if (val.Container == TEContainerKind::Set || val.Type == EDataPropertyType::Set)
        return "Set<" + val.GetTypeName() + ">";
    if (val.Container == TEContainerKind::Map || val.Type == EDataPropertyType::Map)
        return "Map<" + val.GetKeyTypeName() + "," + val.GetTypeName() + ">";
    return val.GetTypeName();
}

static DataPropertyValue DecodeFieldValue(const TEString &typeSpec, const TEString &valStr)
{
    if (typeSpec.StartsWith("Array<") && typeSpec.EndsWith(">"))
    {
        TEString innerType = typeSpec.Substr(6, typeSpec.Len() - 7);
        return DataPropertyValue::FromString(EDataPropertyType::Array, valStr, innerType);
    }
    if (typeSpec.StartsWith("Set<") && typeSpec.EndsWith(">"))
    {
        TEString innerType = typeSpec.Substr(4, typeSpec.Len() - 5);
        return DataPropertyValue::FromString(EDataPropertyType::Set, valStr, innerType);
    }
    if (typeSpec.StartsWith("Map<") && typeSpec.EndsWith(">"))
    {
        TEString inner = typeSpec.Substr(4, typeSpec.Len() - 5);
        int comma = inner.Find(",");
        TEString keyType = (comma > 0) ? inner.Left(comma) : TEString("String");
        TEString valType = (comma > 0) ? inner.Mid(comma + 1) : inner;
        DataPropertyValue v = DataPropertyValue::FromString(EDataPropertyType::Map, valStr, valType);
        v.SetKeyTypeName(keyType);
        return v;
    }
    return DataPropertyValue::FromString(DataPropertyValue::TypeFromTypeName(typeSpec), valStr, typeSpec);
}

TEString DataPropertyValue::ToString() const
{
    if (Container == TEContainerKind::Array || Type == EDataPropertyType::Array)
    {
        TEString out = "[";
        if (const auto *elems = GetArrayElements())
        {
            for (size_t i = 0; i < elems->Num(); ++i)
            {
                if (i > 0)
                    out += ";";
                out += (*elems)[i].ToString();
            }
        }
        out += "]";
        return out;
    }

    if (Container == TEContainerKind::Map || Type == EDataPropertyType::Map)
    {
        TEString out = "{";
        if (const auto *entries = GetMapEntries())
        {
            for (size_t i = 0; i < entries->Num(); ++i)
            {
                if (i > 0)
                    out += ";";
                out += (*entries)[i].Key.ToString() + "=" + (*entries)[i].Value.ToString();
            }
        }
        out += "}";
        return out;
    }
    if (Container == TEContainerKind::Set || Type == EDataPropertyType::Set)
    {
        TEString out = "[";
        if (const auto *elems = GetSetElements())
        {
            for (size_t i = 0; i < elems->Num(); ++i)
            {
                if (i > 0)
                    out += ";";
                out += (*elems)[i].ToString();
            }
        }
        out += "]";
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
        return EscapeScalar(GetStringVal());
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
    {
        if (HandleVal != 0)
        {
            const TEString resolvedPath = AssetRegistry::GetPath(HandleVal);
            if (!resolvedPath.IsEmpty())
                return EscapeScalar(resolvedPath);
        }
        return TEString::FromUInt64(HandleVal);
    }
    case EDataPropertyType::ObjectRef:
        return TEString::FromUInt64(HandleVal);
    case EDataPropertyType::Enum:
    {
        if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(GetTypeName()))
        {
            if (en->IsBitmask)
                return en->FormatFlags(EnumVal);
            TEString resolved = en->FindNameByValue(EnumVal);
            if (!resolved.IsEmpty())
                return resolved;
        }
        return Complex && !Complex->EnumName.IsEmpty() ? Complex->EnumName : TEString::FromInt64(EnumVal);
    }
    case EDataPropertyType::ClassRef:
        return GetClassRefName();
    case EDataPropertyType::Struct:
    {
        TEString out = "{";
        if (const auto *fields = GetStructFields())
        {
            bool first = true;
            for (const auto &[fieldName, fieldVal] : *fields)
            {
                if (!first)
                    out += ";";
                out += EscapeScalar(fieldName) + ":" + EncodeFieldTypeSpec(fieldVal) + ":" + fieldVal.ToString();
                first = false;
            }
        }
        out += "}";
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
        val.SetStringVal(UnescapeScalar(str));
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
    {
        const TEString unescaped = UnescapeScalar(str).Trim();
        if (unescaped.IsEmpty() || unescaped == "0")
        {
            val.HandleVal = 0;
            break;
        }
        bool allDigits = true;
        for (size_t i = 0; i < unescaped.Length(); ++i)
        {
            if (unescaped[i] < '0' || unescaped[i] > '9')
            {
                allDigits = false;
                break;
            }
        }
        val.HandleVal = allDigits ? unescaped.ToUInt64() : AssetRegistry::RegisterPath(unescaped);
        break;
    }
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
        TEString inner = StripBalancedWrapper(str, '{', '}');
        if (!inner.IsEmpty())
        {
            TEArray<TEString> pairs = SplitTopLevel(inner, ';');
            for (size_t i = 0; i < pairs.Num(); ++i)
            {
                int c1 = FindTopLevel(pairs[i], ':');
                if (c1 < 0)
                    continue;
                TEString fieldName = UnescapeScalar(pairs[i].Left(c1));
                TEString rest = pairs[i].Mid(c1 + 1);
                int c2 = FindTopLevel(rest, ':');
                if (c2 < 0)
                    continue;
                TEString fieldType = rest.Left(c2);
                TEString fieldValStr = rest.Mid(c2 + 1);
                fields[fieldName] = DecodeFieldValue(fieldType, fieldValStr);
            }
        }
        break;
    }
    case EDataPropertyType::Array:
    {
        val.Container = TEContainerKind::Array;
        auto &elems = val.EnsureArrayElements();
        TEString inner = StripBalancedWrapper(str, '[', ']');
        if (!inner.IsEmpty())
        {
            TEArray<TEString> items = SplitTopLevel(inner, ';');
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
        TEString inner = StripBalancedWrapper(str, '{', '}');
        if (!inner.IsEmpty())
        {
            TEArray<TEString> items = SplitTopLevel(inner, ';');
            EDataPropertyType valType = TypeFromTypeName(typeName);
            for (size_t i = 0; i < items.Num(); ++i)
            {
                int eq = FindTopLevel(items[i], '=');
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
        TEString inner = StripBalancedWrapper(str, '[', ']');
        if (!inner.IsEmpty())
        {
            TEArray<TEString> items = SplitTopLevel(inner, ';');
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

bool DataAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("DataAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    m_Properties.Clear();

    bool firstNonEmpty = true;
    bool success = TEFileSystem::ForEachLine(
        path,
        [this, &firstNonEmpty](const TEString &line)
        {
            TEString trimmed = line.Trim();
            if (trimmed.IsEmpty())
                return true;

            if (firstNonEmpty)
            {
                firstNonEmpty = false;
                int32 colonIdx = trimmed.Find(":");
                if (colonIdx > 0 && !trimmed.StartsWith("Type:") && !trimmed.StartsWith("PropertyCount:") &&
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
                TEArray<TEString> parts = SplitTopLevel(content, '|');
                if (parts.Num() >= 4)
                {
                    // Format: name|TypeName|Container|Value
                    TEString typeName = parts[1];
                    TEContainerKind container = ContainerFromString(parts[2]);
                    EDataPropertyType type = DataPropertyValue::TypeFromTypeName(typeName);
                    if (container == TEContainerKind::Array)
                        type = EDataPropertyType::Array;
                    else if (container == TEContainerKind::Map)
                        type = EDataPropertyType::Map;
                    else if (container == TEContainerKind::Set)
                        type = EDataPropertyType::Set;

                    DataPropertyValue val = DataPropertyValue::FromString(type, parts[3], typeName);
                    val.Container = container;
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
        content += "Property: " + key + "|" + val.GetTypeName() + "|" + ContainerToString(val.Container) + "|" +
                   val.ToString() + "\n";
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("DataAsset: Failed to open file for writing: {0}", path);
        return false;
    }
    return true;
}

void DataAsset::CreateDefaultOnDisk(const TEString &path)
{
    DataAsset asset(path.GetStem());
    asset.SaveToFile(path);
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
    if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(found->GetTypeName()))
    {
        TEString resolved = en->IsBitmask ? en->FormatFlags(found->EnumVal) : en->FindNameByValue(found->EnumVal);
        if (!resolved.IsEmpty())
            return resolved;
    }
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
        result += EscapeScalar(key);
        result += "=";
        result += EncodeFieldTypeSpec(val);
        result += ":";
        result += val.ToString();
        first = false;
    }
    return result;
}

bool DataAsset::DeserializeRowString(const TEString &rowStr)
{
    m_Properties.Clear();
    auto parts = SplitTopLevel(rowStr, '|');
    for (const auto &item : parts)
    {
        int eqPos = FindTopLevel(item, '=');
        if (eqPos < 0)
            continue;

        TEString key = UnescapeScalar(item.Left(eqPos));
        TEString remainder = item.Mid(eqPos + 1);
        int colonPos = FindTopLevel(remainder, ':');
        if (colonPos < 0)
            continue;

        TEString typeStr = remainder.Left(colonPos);
        TEString valStr = remainder.Mid(colonPos + 1);

        m_Properties[key] = DecodeFieldValue(typeStr, valStr);
    }
    return true;
}

static AssetTypeDescriptor MakeDataAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "DataAsset";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<DataAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/DataAssetIcon.png";
    desc.DefaultHoverDescription = "Universal TimeEngine structured data asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<DataAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<DataAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<DataAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<DataAsset>(src);
        if (!srcAsset)
            return false;
        auto copy = CreateRef<DataAsset>(srcAsset->GetName(), srcAsset->GetDataAssetTypeName());
        copy->GetAllProperties() = srcAsset->GetAllProperties();
        w.SetPayloadRef<DataAsset>(dst, copy);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<DataAsset>(name.IsEmpty() ? "NewDataAsset" : name);
        w.SetPayloadRef<DataAsset>(h, asset);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        DataAsset::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(DataAsset, MakeDataAssetDescriptor())
