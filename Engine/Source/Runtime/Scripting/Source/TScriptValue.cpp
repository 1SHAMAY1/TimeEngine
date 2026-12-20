#include "PreRequisites.h"
#include "TScriptValue.hpp"
#include "Reflection/TEReflection.hpp"

TScriptValue TScriptValue::Array(TETypeId elemTypeId)
{
    TScriptValue v;
    v.type = EScriptValueType::Array;
    v.EnsureComplex().elementTypeId = elemTypeId;
    return v;
}

TScriptValue TScriptValue::Map(TETypeId keyTypeId, TETypeId valTypeId)
{
    TScriptValue v;
    v.type = EScriptValueType::Map;
    auto &c = v.EnsureComplex();
    c.keyTypeId = keyTypeId;
    c.elementTypeId = valTypeId;
    return v;
}

TScriptValue TScriptValue::Set(TETypeId elemTypeId)
{
    TScriptValue v;
    v.type = EScriptValueType::Set;
    v.EnsureComplex().elementTypeId = elemTypeId;
    return v;
}

TScriptValue TScriptValue::Struct(TETypeId structTypeId)
{
    TScriptValue v;
    v.type = EScriptValueType::Struct;
    v.EnsureComplex().elementTypeId = structTypeId;
    return v;
}

bool TScriptValue::MapContains(const TScriptValue &key) const
{
    return MapFind(key) != nullptr;
}

const TScriptValue *TScriptValue::MapFind(const TScriptValue &key) const
{
    if (!IsMap() || !complex)
        return nullptr;
    for (size_t i = 0; i < complex->mapEntries.Num(); ++i)
    {
        if (complex->mapEntries[i].Key == key)
            return &complex->mapEntries[i].Value;
    }
    return nullptr;
}

void TScriptValue::MapSet(const TScriptValue &key, const TScriptValue &value)
{
    if (!IsMap())
    {
        type = EScriptValueType::Map;
    }
    auto &entries = EnsureComplex().mapEntries;
    for (size_t i = 0; i < entries.Num(); ++i)
    {
        if (entries[i].Key == key)
        {
            entries[i].Value = value;
            return;
        }
    }
    entries.Add({key, value});
}

bool TScriptValue::MapRemove(const TScriptValue &key)
{
    if (!IsMap() || !complex)
        return false;
    auto &entries = complex->mapEntries;
    for (size_t i = 0; i < entries.Num(); ++i)
    {
        if (entries[i].Key == key)
        {
            entries.RemoveAt(i);
            return true;
        }
    }
    return false;
}

bool TScriptValue::SetContains(const TScriptValue &elem) const
{
    if (!IsSet() || !complex)
        return false;
    for (size_t i = 0; i < complex->setElements.Num(); ++i)
    {
        if (complex->setElements[i] == elem)
            return true;
    }
    return false;
}

bool TScriptValue::SetAdd(const TScriptValue &elem)
{
    if (!IsSet())
    {
        type = EScriptValueType::Set;
    }
    if (SetContains(elem))
        return false;
    EnsureComplex().setElements.Add(elem);
    return true;
}

bool TScriptValue::SetRemove(const TScriptValue &elem)
{
    if (!IsSet() || !complex)
        return false;
    auto &elems = complex->setElements;
    for (size_t i = 0; i < elems.Num(); ++i)
    {
        if (elems[i] == elem)
        {
            elems.RemoveAt(i);
            return true;
        }
    }
    return false;
}

bool TScriptValue::IsTruthy() const
{
    switch (type)
    {
    case EScriptValueType::Nil:
        return false;
    case EScriptValueType::Bool:
        return boolVal;
    case EScriptValueType::Number:
        return numberVal != 0.0;
    case EScriptValueType::String:
        return !stringVal.IsEmpty();
    case EScriptValueType::Vec2:
        return vec2Val.x != 0.0f || vec2Val.y != 0.0f;
    case EScriptValueType::Vec3:
        return vec3Val.x != 0.0f || vec3Val.y != 0.0f || vec3Val.z != 0.0f;
    case EScriptValueType::Vec4:
    case EScriptValueType::Color:
        return vec4Val.x != 0.0f || vec4Val.y != 0.0f || vec4Val.z != 0.0f || vec4Val.w != 0.0f;
    case EScriptValueType::Entity:
        return entityVal.entityID != 0;
    case EScriptValueType::AssetRef:
    case EScriptValueType::ObjectRef:
        return handleVal.id != 0;
    case EScriptValueType::Array:
        return complex && !complex->arrayVal.IsEmpty();
    case EScriptValueType::Map:
        return complex && !complex->mapEntries.IsEmpty();
    case EScriptValueType::Set:
        return complex && !complex->setElements.IsEmpty();
    case EScriptValueType::Struct:
        return complex && !complex->structFields.IsEmpty();
    }
    return false;
}

TEString TScriptValue::ToString() const
{
    switch (type)
    {
    case EScriptValueType::Nil:
        return "nil";
    case EScriptValueType::Bool:
        return boolVal ? "true" : "false";
    case EScriptValueType::Number:
        if (numberVal == static_cast<double>(static_cast<int64_t>(numberVal)))
            return TEString::FromInt64(static_cast<int64_t>(numberVal));
        return TEString::FromDouble(numberVal, 4);
    case EScriptValueType::String:
        return stringVal;
    case EScriptValueType::Vec2:
        return "(" + TEString::FromFloat(vec2Val.x) + ", " + TEString::FromFloat(vec2Val.y) + ")";
    case EScriptValueType::Vec3:
        return "(" + TEString::FromFloat(vec3Val.x) + ", " + TEString::FromFloat(vec3Val.y) + ", " +
               TEString::FromFloat(vec3Val.z) + ")";
    case EScriptValueType::Vec4:
    case EScriptValueType::Color:
        return "(" + TEString::FromFloat(vec4Val.x) + ", " + TEString::FromFloat(vec4Val.y) + ", " +
               TEString::FromFloat(vec4Val.z) + ", " + TEString::FromFloat(vec4Val.w) + ")";
    case EScriptValueType::Entity:
        return "Entity(" + TEString::FromInt64(static_cast<int64_t>(entityVal.entityID)) + ")";
    case EScriptValueType::AssetRef:
        return "Asset(" + TEString::FromUInt64(handleVal.id) + ")";
    case EScriptValueType::ObjectRef:
        return "Object(" + TEString::FromUInt64(handleVal.id) + ")";
    case EScriptValueType::Array:
    {
        TEString out = "[";
        if (complex)
        {
            for (size_t i = 0; i < complex->arrayVal.Num(); ++i)
            {
                if (i > 0)
                    out += ", ";
                out += complex->arrayVal[i].ToString();
            }
        }
        out += "]";
        return out;
    }
    case EScriptValueType::Map:
    {
        TEString out = "{";
        if (complex)
        {
            for (size_t i = 0; i < complex->mapEntries.Num(); ++i)
            {
                if (i > 0)
                    out += ", ";
                out += complex->mapEntries[i].Key.ToString() + ": " + complex->mapEntries[i].Value.ToString();
            }
        }
        out += "}";
        return out;
    }
    case EScriptValueType::Set:
    {
        TEString out = "{";
        if (complex)
        {
            for (size_t i = 0; i < complex->setElements.Num(); ++i)
            {
                if (i > 0)
                    out += ", ";
                out += complex->setElements[i].ToString();
            }
        }
        out += "}";
        return out;
    }
    case EScriptValueType::Struct:
    {
        TEString out = "{";
        if (complex)
        {
            bool first = true;
            complex->structFields.ForEach(
                [&](const TEString &k, const TScriptValue &v)
                {
                    if (!first)
                        out += ", ";
                    out += k + "=" + v.ToString();
                    first = false;
                });
        }
        out += "}";
        return out;
    }
    }
    return "nil";
}

bool TScriptValue::operator==(const TScriptValue &other) const
{
    if (type != other.type)
        return false;
    switch (type)
    {
    case EScriptValueType::Nil:
        return true;
    case EScriptValueType::Bool:
        return boolVal == other.boolVal;
    case EScriptValueType::Number:
        return numberVal == other.numberVal;
    case EScriptValueType::String:
        return stringVal == other.stringVal;
    case EScriptValueType::Vec2:
        return vec2Val.x == other.vec2Val.x && vec2Val.y == other.vec2Val.y;
    case EScriptValueType::Vec3:
        return vec3Val.x == other.vec3Val.x && vec3Val.y == other.vec3Val.y && vec3Val.z == other.vec3Val.z;
    case EScriptValueType::Vec4:
    case EScriptValueType::Color:
        return vec4Val.x == other.vec4Val.x && vec4Val.y == other.vec4Val.y && vec4Val.z == other.vec4Val.z &&
               vec4Val.w == other.vec4Val.w;
    case EScriptValueType::Entity:
        return entityVal == other.entityVal;
    case EScriptValueType::AssetRef:
    case EScriptValueType::ObjectRef:
        return handleVal == other.handleVal;
    case EScriptValueType::Array:
    {
        if (complex.get() == other.complex.get())
            return true;
        if (!complex || !other.complex || complex->arrayVal.Num() != other.complex->arrayVal.Num())
            return false;
        for (size_t i = 0; i < complex->arrayVal.Num(); ++i)
        {
            if (complex->arrayVal[i] != other.complex->arrayVal[i])
                return false;
        }
        return true;
    }
    case EScriptValueType::Map:
    {
        if (complex.get() == other.complex.get())
            return true;
        if (!complex || !other.complex || complex->mapEntries.Num() != other.complex->mapEntries.Num())
            return false;
        for (size_t i = 0; i < complex->mapEntries.Num(); ++i)
        {
            const TScriptValue *otherVal = other.MapFind(complex->mapEntries[i].Key);
            if (!otherVal || *otherVal != complex->mapEntries[i].Value)
                return false;
        }
        return true;
    }
    case EScriptValueType::Set:
    {
        if (complex.get() == other.complex.get())
            return true;
        if (!complex || !other.complex || complex->setElements.Num() != other.complex->setElements.Num())
            return false;
        for (size_t i = 0; i < complex->setElements.Num(); ++i)
        {
            if (!other.SetContains(complex->setElements[i]))
                return false;
        }
        return true;
    }
    case EScriptValueType::Struct:
    {
        if (complex.get() == other.complex.get())
            return true;
        if (!complex || !other.complex || complex->elementTypeId != other.complex->elementTypeId ||
            complex->structFields.Num() != other.complex->structFields.Num())
            return false;
        bool equal = true;
        complex->structFields.ForEach(
            [&](const TEString &k, const TScriptValue &v)
            {
                if (!equal)
                    return;
                const TScriptValue *ov = other.complex->structFields.Find(k);
                if (!ov || *ov != v)
                    equal = false;
            });
        return equal;
    }
    }
    return false;
}

// -----------------------------------------------------------------------------
// TScript Engine Container & Value Constructors / Helpers (Zero-Alloc TESpan)
// -----------------------------------------------------------------------------
TE_FUNCTION("Vec3.New",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                float x = args.size() > 0 ? static_cast<float>(args[0].AsNumber()) : 0.0f;
                float y = args.size() > 1 ? static_cast<float>(args[1].AsNumber()) : 0.0f;
                float z = args.size() > 2 ? static_cast<float>(args[2].AsNumber()) : 0.0f;
                return TScriptValue::Vec3(TEVector(x, y, z));
            });

TE_FUNCTION("Color.New",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                float r = args.size() > 0 ? static_cast<float>(args[0].AsNumber()) : 1.0f;
                float g = args.size() > 1 ? static_cast<float>(args[1].AsNumber()) : 1.0f;
                float b = args.size() > 2 ? static_cast<float>(args[2].AsNumber()) : 1.0f;
                float a = args.size() > 3 ? static_cast<float>(args[3].AsNumber()) : 1.0f;
                return TScriptValue::Color(TEVector4(r, g, b, a));
            });

TE_FUNCTION("Array.New",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                TScriptValue arr = TScriptValue::Array();
                auto *elems = arr.GetArray();
                for (size_t i = 0; i < args.size(); ++i)
                    elems->Add(args[i]);
                return arr;
            });

TE_FUNCTION("Array.Num",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 1 || !args[0].GetArray())
                    return TScriptValue::Number(0);
                return TScriptValue::Number(static_cast<double>(args[0].GetArray()->Num()));
            });

TE_FUNCTION("Array.Add",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2)
                    return TScriptValue::Nil();
                TScriptValue copy = args[0];
                if (!copy.IsArray())
                    copy = TScriptValue::Array();
                copy.EnsureComplex().arrayVal.Add(args[1]);
                return copy;
            });

TE_FUNCTION("Array.Get",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2 || !args[0].GetArray())
                    return TScriptValue::Nil();
                int idx = static_cast<int>(args[1].AsNumber());
                const auto *elems = args[0].GetArray();
                if (idx < 0 || static_cast<size_t>(idx) >= elems->Num())
                    return TScriptValue::Nil();
                return (*elems)[static_cast<size_t>(idx)];
            });

TE_FUNCTION("Array.Set",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 3 || !args[0].IsArray())
                    return args.size() > 0 ? args[0] : TScriptValue::Nil();
                TScriptValue copy = args[0];
                int idx = static_cast<int>(args[1].AsNumber());
                if (idx >= 0 && static_cast<size_t>(idx) < copy.EnsureComplex().arrayVal.Num())
                    copy.EnsureComplex().arrayVal[static_cast<size_t>(idx)] = args[2];
                return copy;
            });

TE_FUNCTION("Array.RemoveAt",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2 || !args[0].IsArray())
                    return args.size() > 0 ? args[0] : TScriptValue::Nil();
                TScriptValue copy = args[0];
                int idx = static_cast<int>(args[1].AsNumber());
                if (idx >= 0 && static_cast<size_t>(idx) < copy.EnsureComplex().arrayVal.Num())
                    copy.EnsureComplex().arrayVal.RemoveAt(static_cast<size_t>(idx));
                return copy;
            });

TE_FUNCTION("Array.Clear",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 1 || !args[0].IsArray())
                    return TScriptValue::Array();
                TScriptValue copy = args[0];
                copy.EnsureComplex().arrayVal.Clear();
                return copy;
            });

TE_FUNCTION("Map.New", [](TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue::Map(); });

TE_FUNCTION("Map.Num",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 1 || !args[0].GetMapEntries())
                    return TScriptValue::Number(0);
                return TScriptValue::Number(static_cast<double>(args[0].GetMapEntries()->Num()));
            });

TE_FUNCTION("Map.Add",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 3)
                    return args.size() > 0 ? args[0] : TScriptValue::Map();
                TScriptValue copy = args[0];
                copy.MapSet(args[1], args[2]);
                return copy;
            });

TE_FUNCTION("Map.Find",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2)
                    return TScriptValue::Nil();
                const TScriptValue *found = args[0].MapFind(args[1]);
                return found ? *found : TScriptValue::Nil();
            });

TE_FUNCTION("Map.Contains",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2)
                    return TScriptValue::Bool(false);
                return TScriptValue::Bool(args[0].MapContains(args[1]));
            });

TE_FUNCTION("Map.Remove",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2 || !args[0].IsMap())
                    return args.size() > 0 ? args[0] : TScriptValue::Map();
                TScriptValue copy = args[0];
                copy.MapRemove(args[1]);
                return copy;
            });

TE_FUNCTION("Map.Clear",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 1 || !args[0].IsMap())
                    return TScriptValue::Map();
                TScriptValue copy = args[0];
                copy.EnsureComplex().mapEntries.Clear();
                return copy;
            });

TE_FUNCTION("Set.New", [](TESpan<const TScriptValue>) -> TScriptValue { return TScriptValue::Set(); });

TE_FUNCTION("Set.Num",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 1 || !args[0].GetSetElements())
                    return TScriptValue::Number(0);
                return TScriptValue::Number(static_cast<double>(args[0].GetSetElements()->Num()));
            });

TE_FUNCTION("Set.Add",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2)
                    return args.size() > 0 ? args[0] : TScriptValue::Set();
                TScriptValue copy = args[0];
                copy.SetAdd(args[1]);
                return copy;
            });

TE_FUNCTION("Set.Contains",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2)
                    return TScriptValue::Bool(false);
                return TScriptValue::Bool(args[0].SetContains(args[1]));
            });

TE_FUNCTION("Set.Remove",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2 || !args[0].IsSet())
                    return args.size() > 0 ? args[0] : TScriptValue::Set();
                TScriptValue copy = args[0];
                copy.SetRemove(args[1]);
                return copy;
            });

TE_FUNCTION("Set.Clear",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 1 || !args[0].IsSet())
                    return TScriptValue::Set();
                TScriptValue copy = args[0];
                copy.EnsureComplex().setElements.Clear();
                return copy;
            });

TE_FUNCTION("Struct.New",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                TETypeId tid = TE_INVALID_TYPE_ID;
                if (args.size() > 0 && args[0].IsString())
                    tid = TEReflectionRegistry::Get().InternTypeId(args[0].AsString());
                TScriptValue st = TScriptValue::Struct(tid);
                if (tid != TE_INVALID_TYPE_ID)
                {
                    if (const TEStruct *desc = TEReflectionRegistry::Get().FindStruct(args[0].AsString()))
                    {
                        auto &fields = st.EnsureComplex().structFields;
                        for (size_t i = 0; i < desc->Properties.Num(); ++i)
                            fields[desc->Properties[i].GetName()] = TScriptValue::Nil();
                    }
                }
                return st;
            });

TE_FUNCTION("Struct.Get",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 2 || !args[0].GetStructFields())
                    return TScriptValue::Nil();
                const TScriptValue *found = args[0].GetStructFields()->Find(args[1].ToString());
                return found ? *found : TScriptValue::Nil();
            });

TE_FUNCTION("Struct.Set",
            [](TESpan<const TScriptValue> args) -> TScriptValue
            {
                if (args.size() < 3 || !args[0].IsStruct())
                    return args.size() > 0 ? args[0] : TScriptValue::Nil();
                TScriptValue copy = args[0];
                copy.EnsureComplex().structFields[args[1].ToString()] = args[2];
                return copy;
            });
