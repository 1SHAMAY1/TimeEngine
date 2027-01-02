#pragma once

#include "PreRequisites.h"
#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "PropertyDrawers.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"
#include "Reflection/TEReflection.hpp"
#include "Utils/TEFileSystem.hpp"

enum class EDynamicPropType : uint8
{
    Int = 0,
    Int64 = 1,
    Float = 2,
    Double = 3,
    Bool = 4,
    String = 5,
    Vec2 = 6,
    Vec3 = 7,
    Vec4 = 8,
    Color = 9,
    Asset = 10,
    Entity = 11
};

struct DynamicPropSchema
{
    TEString Name;
    TEString DisplayName;
    TEString TypeName;
    EDynamicPropType Type = EDynamicPropType::String;
    TEContainerKind Container = TEContainerKind::Single;
    TEString DefaultValue;
    size_t Offset = 0;
    size_t Size = 0;
    size_t Alignment = 1;
    TEScope<TEPropertySpec> RareSpec;

    DynamicPropSchema() = default;
    DynamicPropSchema(const DynamicPropSchema &other)
        : Name(other.Name), DisplayName(other.DisplayName), TypeName(other.TypeName), Type(other.Type),
          Container(other.Container), DefaultValue(other.DefaultValue), Offset(other.Offset), Size(other.Size),
          Alignment(other.Alignment)
    {
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
    }

    DynamicPropSchema &operator=(const DynamicPropSchema &other)
    {
        if (this == &other)
            return *this;
        Name = other.Name;
        DisplayName = other.DisplayName;
        TypeName = other.TypeName;
        Type = other.Type;
        Container = other.Container;
        DefaultValue = other.DefaultValue;
        Offset = other.Offset;
        Size = other.Size;
        Alignment = other.Alignment;
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
        else
            RareSpec.Reset();
        return *this;
    }

    DynamicPropSchema(DynamicPropSchema &&) noexcept = default;
    DynamicPropSchema &operator=(DynamicPropSchema &&) noexcept = default;

    TEPropertySpec &EnsureSpec()
    {
        if (!RareSpec)
            RareSpec = CreateScope<TEPropertySpec>();
        return *RareSpec;
    }

    void TrimSpecIfDefault()
    {
        if (RareSpec && RareSpec->IsDefault())
            RareSpec.Reset();
    }
};

struct DynamicComponentSchema
{
    TEString ClassName;
    TEString DisplayName;
    TEString Category = "User Plugins";
    TEString OwnerPlugin;
    ComponentID ID = NullComponentID;
    size_t TotalSize = 1;
    size_t MaxAlignment = 1;
    EComponentFlags Flags = EComponentFlags::DynamicSchema | EComponentFlags::Simulation;
    TEArray<DynamicPropSchema> Properties;
    TEArray<uint8> DefaultBytes;
    TEArray<size_t> StringFieldOffsets;
};

// Flat packed runtime ComponentSchema compiler (zero slot cap, zero per-entity hash maps, zero RTTI typeid).
class TE_API DynamicSchemaCompiler
{
public:
    DynamicSchemaCompiler(const DynamicSchemaCompiler &) = delete;
    DynamicSchemaCompiler &operator=(const DynamicSchemaCompiler &) = delete;
    DynamicSchemaCompiler(DynamicSchemaCompiler &&) = delete;
    DynamicSchemaCompiler &operator=(DynamicSchemaCompiler &&) = delete;

    static DynamicSchemaCompiler &Get()
    {
        static DynamicSchemaCompiler s_Instance;
        return s_Instance;
    }

    bool RegisterSchemaFromFile(const TEString &filepath, const TEString &ownerPlugin = "")
    {
        if (!TEFileSystem::Exists(filepath))
            return false;
        return RegisterSchemaFromString(TEFileSystem::ReadAllText(filepath), ownerPlugin);
    }

    bool RegisterSchemaFromString(const TEString &schemaText, const TEString &ownerPlugin = "")
    {
        DynamicComponentSchema schema;
        schema.OwnerPlugin = ownerPlugin;

        TEArray<TEString> lines = schemaText.Split("\n");
        for (size_t i = 0; i < lines.Num(); ++i)
        {
            TEString line = lines[i].Trim();
            if (line.IsEmpty() || line.StartsWith("#"))
                continue;

            int32 colon = line.Find(":");
            if (colon < 0)
                continue;

            TEString key = line.Left(colon).Trim();
            TEString val = line.Mid(colon + 1).Trim();

            if (key == "Component" || key == "ComponentSchema")
                schema.ClassName = val;
            else if (key == "DisplayName")
                schema.DisplayName = val;
            else if (key == "Category")
                schema.Category = val;
            else if (key == "Prop" || key == "Field")
            {
                // Format: Prop: FieldName|type|Display Label|defaultValue[|Container]
                TEArray<TEString> parts = SplitTopLevelPipe(val);
                if (parts.Num() >= 2)
                {
                    DynamicPropSchema prop;
                    prop.Name = parts[0].Trim();
                    prop.TypeName = parts[1].Trim();
                    prop.DisplayName = (parts.Num() > 2 && !parts[2].Trim().IsEmpty()) ? parts[2].Trim() : prop.Name;
                    prop.DefaultValue = (parts.Num() > 3) ? parts[3].Trim() : "";
                    prop.Type = ParsePropType(prop.TypeName);
                    if (parts.Num() > 4)
                        prop.Container = ParseContainerKind(parts[4].Trim());

                    if (!prop.Name.IsEmpty())
                        schema.Properties.Add(TEMove(prop));
                }
            }
            else if (key == "PropSpec" || key == "FieldSpec")
            {
                ParsePropSpecLine(val, schema.Properties);
            }
        }

        if (schema.ClassName.IsEmpty())
            return false;
        if (schema.DisplayName.IsEmpty())
            schema.DisplayName = schema.ClassName;

        return RegisterSchema(TEMove(schema));
    }

    bool RegisterSchema(DynamicComponentSchema schema)
    {
        if (schema.ClassName.IsEmpty())
            return false;

        CompileFlatLayout(schema);

        TEScope<DynamicComponentSchema> &slot = m_Schemas[schema.ClassName];
        if (slot)
            m_RetiredSchemas.Add(TEMove(slot));
        slot = CreateScope<DynamicComponentSchema>(TEMove(schema));
        const DynamicComponentSchema *compiled = slot.Get();

        ComponentTypeInfo typeInfo = BuildTypeInfo(compiled);
        m_TypeInfos[compiled->ID] = typeInfo;
        RegisterInRegistries(compiled, typeInfo);
        return true;
    }

    bool MigrateEntitiesOnReload(EntityManager &em, const TEString &className, const TEString &newSchemaText,
                                 const TEString &ownerPlugin = "")
    {
        const DynamicComponentSchema *oldSchemaPtr = FindSchema(className);
        if (!oldSchemaPtr)
            return RegisterSchemaFromString(newSchemaText, ownerPlugin);

        DynamicComponentSchema oldCopy = *oldSchemaPtr;

        // Snapshot existing entity field values by name before recompiling
        TEArray<TEPair<EntityID, TEMap<TEString, TEString>>> snapshots;
        em.ForEachAliveEntity(
            [&](EntityID id)
            {
                void *raw = em.GetComponentRaw(id, oldCopy.ID);
                if (!raw)
                    return;
                TEMap<TEString, TEString> vals;
                for (size_t p = 0; p < oldCopy.Properties.Num(); ++p)
                {
                    vals[oldCopy.Properties[p].Name] = SerializeFieldValue(oldCopy.Properties[p], raw);
                }
                snapshots.Add({id, TEMove(vals)});
                em.RemoveComponentByID(id, oldCopy.ID);
            });

        if (!RegisterSchemaFromString(newSchemaText, ownerPlugin))
            return false;

        const DynamicComponentSchema *newSchema = FindSchema(className);
        if (!newSchema)
            return false;

        const ComponentTypeInfo *newTypeInfo = FindTypeInfo(newSchema->ID);
        if (newTypeInfo)
            em.RegisterComponentTypeInfo(*newTypeInfo);

        for (size_t i = 0; i < snapshots.Num(); ++i)
        {
            EntityID id = snapshots[i].Key;
            void *raw = em.AddComponentByID(id, newSchema->ID);
            if (!raw)
                continue;
            for (size_t p = 0; p < newSchema->Properties.Num(); ++p)
            {
                if (const TEString *saved = snapshots[i].Value.Find(newSchema->Properties[p].Name))
                {
                    DeserializeFieldValue(newSchema->Properties[p], raw, *saved);
                }
            }
        }
        return true;
    }

    void UnloadPluginSchemas(const TEString &ownerPlugin)
    {
        if (ownerPlugin.IsEmpty())
            return;

        ComponentRegistry::Get().UnregisterPlugin(ownerPlugin);

        TEArray<TEString> toRemove;
        for (const auto &pair : m_Schemas)
        {
            if (pair.second && pair.second->OwnerPlugin == ownerPlugin)
                toRemove.Add(pair.first);
        }
        for (size_t i = 0; i < toRemove.Num(); ++i)
        {
            if (TEScope<DynamicComponentSchema> *existing = m_Schemas.Find(toRemove[i]))
            {
                if (*existing)
                {
                    m_TypeInfos.Remove((*existing)->ID);
                    m_RetiredSchemas.Add(TEMove(*existing));
                }
            }
            m_Schemas.Remove(toRemove[i]);
        }
    }

    [[nodiscard]] const DynamicComponentSchema *FindSchema(const TEString &className) const
    {
        if (const TEScope<DynamicComponentSchema> *found = m_Schemas.Find(className))
            return found->Get();
        return nullptr;
    }

    [[nodiscard]] const ComponentTypeInfo *FindTypeInfo(ComponentID id) const { return m_TypeInfos.Find(id); }

    [[nodiscard]] size_t GetSchemaCount() const { return m_Schemas.Size(); }

private:
    DynamicSchemaCompiler() = default;

    static size_t AlignOffset(size_t offset, size_t alignment)
    {
        if (alignment <= 1)
            return offset;
        return (offset + (alignment - 1)) & ~(alignment - 1);
    }

    static TEArray<TEString> SplitTopLevelPipe(const TEString &str)
    {
        TEArray<TEString> parts;
        const char *raw = str.c_str();
        const size_t len = str.Len();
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
            else if (c == '|' && braceDepth == 0 && bracketDepth == 0)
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

    static EDynamicPropType ParsePropType(const TEString &typeStr)
    {
        if (typeStr.Equals("int", ESearchCase::IgnoreCase) || typeStr.Equals("int32", ESearchCase::IgnoreCase))
            return EDynamicPropType::Int;
        if (typeStr.Equals("int64", ESearchCase::IgnoreCase))
            return EDynamicPropType::Int64;
        if (typeStr.Equals("float", ESearchCase::IgnoreCase) || typeStr.Equals("float32", ESearchCase::IgnoreCase))
            return EDynamicPropType::Float;
        if (typeStr.Equals("double", ESearchCase::IgnoreCase) || typeStr.Equals("float64", ESearchCase::IgnoreCase))
            return EDynamicPropType::Double;
        if (typeStr.Equals("bool", ESearchCase::IgnoreCase))
            return EDynamicPropType::Bool;
        if (typeStr.Equals("vec2", ESearchCase::IgnoreCase) || typeStr.Equals("TEVector2", ESearchCase::IgnoreCase))
            return EDynamicPropType::Vec2;
        if (typeStr.Equals("vec3", ESearchCase::IgnoreCase) || typeStr.Equals("TEVector", ESearchCase::IgnoreCase))
            return EDynamicPropType::Vec3;
        if (typeStr.Equals("vec4", ESearchCase::IgnoreCase) || typeStr.Equals("TEVector4", ESearchCase::IgnoreCase))
            return EDynamicPropType::Vec4;
        if (typeStr.Equals("color", ESearchCase::IgnoreCase) || typeStr.Equals("TEColor", ESearchCase::IgnoreCase))
            return EDynamicPropType::Color;
        if (typeStr.Equals("asset", ESearchCase::IgnoreCase) || typeStr.Equals("AssetHandle", ESearchCase::IgnoreCase))
            return EDynamicPropType::Asset;
        if (typeStr.Equals("entity", ESearchCase::IgnoreCase) || typeStr.Equals("EntityID", ESearchCase::IgnoreCase))
            return EDynamicPropType::Entity;
        return EDynamicPropType::String;
    }

    static TEContainerKind ParseContainerKind(const TEString &s)
    {
        if (s.Equals("Array", ESearchCase::IgnoreCase))
            return TEContainerKind::Array;
        if (s.Equals("Map", ESearchCase::IgnoreCase))
            return TEContainerKind::Map;
        if (s.Equals("Set", ESearchCase::IgnoreCase))
            return TEContainerKind::Set;
        return TEContainerKind::Single;
    }

    static void ParsePropSpecLine(const TEString &payload, TEArray<DynamicPropSchema> &props)
    {
        TEArray<TEString> parts = payload.Split("\t");
        if (parts.Num() < 2)
            return;
        int32 idx = parts[0].ToInt();
        if (idx < 0 || TECast<size_t>(idx) >= props.Num())
            return;
        TEPropertySpec &spec = props[TECast<size_t>(idx)].EnsureSpec();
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
        props[TECast<size_t>(idx)].TrimSpecIfDefault();
    }

    static void GetFieldSizeAndAlign(EDynamicPropType type, size_t &outSize, size_t &outAlign)
    {
        switch (type)
        {
        case EDynamicPropType::Int:
            outSize = sizeof(int32);
            outAlign = alignof(int32);
            break;
        case EDynamicPropType::Int64:
            outSize = sizeof(int64);
            outAlign = alignof(int64);
            break;
        case EDynamicPropType::Float:
            outSize = sizeof(float32);
            outAlign = alignof(float32);
            break;
        case EDynamicPropType::Double:
            outSize = sizeof(float64);
            outAlign = alignof(float64);
            break;
        case EDynamicPropType::Bool:
            outSize = sizeof(bool);
            outAlign = alignof(bool);
            break;
        case EDynamicPropType::String:
            outSize = sizeof(TEString);
            outAlign = alignof(TEString);
            break;
        case EDynamicPropType::Vec2:
            outSize = sizeof(TEVector2);
            outAlign = alignof(TEVector2);
            break;
        case EDynamicPropType::Vec3:
            outSize = sizeof(TEVector);
            outAlign = alignof(TEVector);
            break;
        case EDynamicPropType::Vec4:
            outSize = sizeof(TEVector4);
            outAlign = alignof(TEVector4);
            break;
        case EDynamicPropType::Color:
            outSize = sizeof(TEColor);
            outAlign = alignof(TEColor);
            break;
        case EDynamicPropType::Asset:
            outSize = sizeof(AssetHandle);
            outAlign = alignof(AssetHandle);
            break;
        case EDynamicPropType::Entity:
            outSize = sizeof(EntityID);
            outAlign = alignof(EntityID);
            break;
        }
    }

    static void CompileFlatLayout(DynamicComponentSchema &schema)
    {
        schema.ID = ComponentTypeRegistry::Get().Intern(TEStringView(schema.ClassName.c_str(), schema.ClassName.Len()),
                                                        TEHashId(schema.ClassName));
        schema.StringFieldOffsets.Clear();

        size_t offset = 0;
        size_t maxAlign = 1;
        for (size_t i = 0; i < schema.Properties.Num(); ++i)
        {
            DynamicPropSchema &prop = schema.Properties[i];
            GetFieldSizeAndAlign(prop.Type, prop.Size, prop.Alignment);
            offset = AlignOffset(offset, prop.Alignment);
            prop.Offset = offset;
            offset += prop.Size;
            if (prop.Alignment > maxAlign)
                maxAlign = prop.Alignment;
            if (prop.Type == EDynamicPropType::String)
                schema.StringFieldOffsets.Add(prop.Offset);
        }

        schema.MaxAlignment = maxAlign;
        schema.TotalSize = offset > 0 ? AlignOffset(offset, maxAlign) : 1;
        schema.Flags = EComponentFlags::DynamicSchema | EComponentFlags::Simulation;
        if (schema.StringFieldOffsets.IsEmpty())
        {
            schema.Flags |= EComponentFlags::TriviallyCopyable | EComponentFlags::TriviallyRelocatable;
        }

        schema.DefaultBytes.SetNumUninitialized(schema.TotalSize);
        TEMemory::Set(schema.DefaultBytes.GetData(), 0, schema.TotalSize);

        for (size_t i = 0; i < schema.Properties.Num(); ++i)
        {
            const DynamicPropSchema &prop = schema.Properties[i];
            if (prop.Type == EDynamicPropType::String)
                continue; // Constructed in ConstructExFn
            uint8 *dst = schema.DefaultBytes.GetData() + prop.Offset;
            switch (prop.Type)
            {
            case EDynamicPropType::Int:
                *reinterpret_cast<int32 *>(dst) = prop.DefaultValue.IsEmpty() ? 0 : prop.DefaultValue.ToInt();
                break;
            case EDynamicPropType::Int64:
                *reinterpret_cast<int64 *>(dst) = prop.DefaultValue.IsEmpty() ? 0 : prop.DefaultValue.ToInt64();
                break;
            case EDynamicPropType::Float:
                *reinterpret_cast<float32 *>(dst) = prop.DefaultValue.IsEmpty() ? 0.0f : prop.DefaultValue.ToFloat();
                break;
            case EDynamicPropType::Double:
                *reinterpret_cast<float64 *>(dst) = prop.DefaultValue.IsEmpty() ? 0.0 : prop.DefaultValue.ToDouble();
                break;
            case EDynamicPropType::Bool:
                *reinterpret_cast<bool *>(dst) =
                    (prop.DefaultValue.Equals("true", ESearchCase::IgnoreCase) || prop.DefaultValue == "1");
                break;
            case EDynamicPropType::Vec2:
            {
                TEVector2 v(0.0f, 0.0f);
                if (!prop.DefaultValue.IsEmpty())
                    TEPropertyDrawer<TEVector2>::Deserialize(&v, prop.DefaultValue);
                *reinterpret_cast<TEVector2 *>(dst) = v;
                break;
            }
            case EDynamicPropType::Vec3:
            {
                TEVector v(0.0f, 0.0f, 0.0f);
                if (!prop.DefaultValue.IsEmpty())
                    TEPropertyDrawer<TEVector>::Deserialize(&v, prop.DefaultValue);
                *reinterpret_cast<TEVector *>(dst) = v;
                break;
            }
            case EDynamicPropType::Vec4:
            {
                TEVector4 v(0.0f, 0.0f, 0.0f, 0.0f);
                if (!prop.DefaultValue.IsEmpty())
                    TEPropertyDrawer<TEVector4>::Deserialize(&v, prop.DefaultValue);
                *reinterpret_cast<TEVector4 *>(dst) = v;
                break;
            }
            case EDynamicPropType::Color:
            {
                TEColor c = TEColor::White();
                if (!prop.DefaultValue.IsEmpty())
                    TEPropertyDrawer<TEColor>::Deserialize(&c, prop.DefaultValue);
                *reinterpret_cast<TEColor *>(dst) = c;
                break;
            }
            case EDynamicPropType::Asset:
                *reinterpret_cast<AssetHandle *>(dst) =
                    prop.DefaultValue.IsEmpty() ? TECast<AssetHandle>(0) : prop.DefaultValue.ToUInt64();
                break;
            case EDynamicPropType::Entity:
                *reinterpret_cast<EntityID *>(dst) =
                    prop.DefaultValue.IsEmpty() ? NullEntity : prop.DefaultValue.ToUInt64();
                break;
            case EDynamicPropType::String:
                break;
            }
        }
    }

    static void ConstructSchemaInstance(void *dest, const void *userData)
    {
        const auto *schema = reinterpret_cast<const DynamicComponentSchema *>(userData);
        if (!schema || !dest)
            return;
        TEMemory::Copy(dest, schema->DefaultBytes.GetData(), schema->TotalSize);
        for (size_t i = 0; i < schema->Properties.Num(); ++i)
        {
            if (schema->Properties[i].Type == EDynamicPropType::String)
            {
                uint8 *fieldAddr = reinterpret_cast<uint8 *>(dest) + schema->Properties[i].Offset;
                new (fieldAddr) TEString(schema->Properties[i].DefaultValue);
            }
        }
    }

    static void CopyConstructSchemaInstance(void *dest, const void *src, const void *userData)
    {
        const auto *schema = reinterpret_cast<const DynamicComponentSchema *>(userData);
        if (!schema || !dest || !src)
            return;
        TEMemory::Copy(dest, src, schema->TotalSize);
        for (size_t i = 0; i < schema->StringFieldOffsets.Num(); ++i)
        {
            size_t off = schema->StringFieldOffsets[i];
            const auto *srcStr = reinterpret_cast<const TEString *>(reinterpret_cast<const uint8 *>(src) + off);
            new (reinterpret_cast<uint8 *>(dest) + off) TEString(*srcStr);
        }
    }

    static void MoveConstructSchemaInstance(void *dest, void *src, const void *userData)
    {
        const auto *schema = reinterpret_cast<const DynamicComponentSchema *>(userData);
        if (!schema || !dest || !src)
            return;
        TEMemory::Copy(dest, src, schema->TotalSize);
        for (size_t i = 0; i < schema->StringFieldOffsets.Num(); ++i)
        {
            size_t off = schema->StringFieldOffsets[i];
            auto *srcStr = reinterpret_cast<TEString *>(reinterpret_cast<uint8 *>(src) + off);
            new (reinterpret_cast<uint8 *>(dest) + off) TEString(TEMove(*srcStr));
        }
    }

    static void DestructSchemaInstance(void *dest, const void *userData)
    {
        const auto *schema = reinterpret_cast<const DynamicComponentSchema *>(userData);
        if (!schema || !dest)
            return;
        for (size_t i = 0; i < schema->StringFieldOffsets.Num(); ++i)
        {
            size_t off = schema->StringFieldOffsets[i];
            reinterpret_cast<TEString *>(reinterpret_cast<uint8 *>(dest) + off)->~TEString();
        }
    }

    static ComponentTypeInfo BuildTypeInfo(const DynamicComponentSchema *schema)
    {
        ComponentTypeInfo info;
        info.ID = schema->ID;
        info.Size = schema->TotalSize;
        info.Alignment = schema->MaxAlignment;
        info.Flags = schema->Flags;
        info.UserData = schema;
        info.ConstructExFn = &ConstructSchemaInstance;
        info.CopyConstructExFn = &CopyConstructSchemaInstance;
        info.MoveConstructExFn = &MoveConstructSchemaInstance;
        info.DestructExFn = &DestructSchemaInstance;
        return info;
    }

    static TEString SerializeFieldValue(const DynamicPropSchema &prop, void *basePtr)
    {
        void *addr = reinterpret_cast<uint8 *>(basePtr) + prop.Offset;
        switch (prop.Type)
        {
        case EDynamicPropType::Int:
            return TEPropertyDrawer<int32>::Serialize(addr);
        case EDynamicPropType::Int64:
            return TEString::FromInt64(*reinterpret_cast<int64 *>(addr));
        case EDynamicPropType::Float:
            return TEPropertyDrawer<float32>::Serialize(addr);
        case EDynamicPropType::Double:
            return TEString::FromFloat(TECast<float32>(*reinterpret_cast<float64 *>(addr)));
        case EDynamicPropType::Bool:
            return TEPropertyDrawer<bool>::Serialize(addr);
        case EDynamicPropType::String:
            return TEPropertyDrawer<TEString>::Serialize(addr);
        case EDynamicPropType::Vec2:
            return TEPropertyDrawer<TEVector2>::Serialize(addr);
        case EDynamicPropType::Vec3:
            return TEPropertyDrawer<TEVector>::Serialize(addr);
        case EDynamicPropType::Vec4:
            return TEPropertyDrawer<TEVector4>::Serialize(addr);
        case EDynamicPropType::Color:
            return TEPropertyDrawer<TEColor>::Serialize(addr);
        case EDynamicPropType::Asset:
            return TEString::FromUInt64(*reinterpret_cast<AssetHandle *>(addr));
        case EDynamicPropType::Entity:
            return TEString::FromUInt64(*reinterpret_cast<EntityID *>(addr));
        }
        return "";
    }

    static void DeserializeFieldValue(const DynamicPropSchema &prop, void *basePtr, const TEString &val)
    {
        void *addr = reinterpret_cast<uint8 *>(basePtr) + prop.Offset;
        switch (prop.Type)
        {
        case EDynamicPropType::Int:
            TEPropertyDrawer<int32>::Deserialize(addr, val);
            break;
        case EDynamicPropType::Int64:
            *reinterpret_cast<int64 *>(addr) = val.ToInt64();
            break;
        case EDynamicPropType::Float:
            TEPropertyDrawer<float32>::Deserialize(addr, val);
            break;
        case EDynamicPropType::Double:
            *reinterpret_cast<float64 *>(addr) = val.ToDouble();
            break;
        case EDynamicPropType::Bool:
            TEPropertyDrawer<bool>::Deserialize(addr, val);
            break;
        case EDynamicPropType::String:
            TEPropertyDrawer<TEString>::Deserialize(addr, val);
            break;
        case EDynamicPropType::Vec2:
            TEPropertyDrawer<TEVector2>::Deserialize(addr, val);
            break;
        case EDynamicPropType::Vec3:
            TEPropertyDrawer<TEVector>::Deserialize(addr, val);
            break;
        case EDynamicPropType::Vec4:
            TEPropertyDrawer<TEVector4>::Deserialize(addr, val);
            break;
        case EDynamicPropType::Color:
            TEPropertyDrawer<TEColor>::Deserialize(addr, val);
            break;
        case EDynamicPropType::Asset:
            *reinterpret_cast<AssetHandle *>(addr) = val.ToUInt64();
            break;
        case EDynamicPropType::Entity:
            *reinterpret_cast<EntityID *>(addr) = val.ToUInt64();
            break;
        }
    }

    static void RegisterInRegistries(const DynamicComponentSchema *schema, const ComponentTypeInfo &typeInfo)
    {
        auto &reg = ComponentRegistry::Get();
        TEString prevOwner = reg.GetCurrentRegistrationPlugin();
        reg.SetCurrentRegistrationPlugin(schema->OwnerPlugin);

        ComponentID compID = schema->ID;
        reg.RegisterCustomComponent(
            schema->ClassName, schema->DisplayName,
            [compID, typeInfo](EntityManager *em, EntityID id) -> void *
            {
                if (!em)
                    return nullptr;
                em->RegisterComponentTypeInfo(typeInfo);
                return em->AddComponentByID(id, compID);
            },
            TEHashId(schema->ClassName), schema->OwnerPlugin, compID);

        TEBridgeRegisterComponent(schema->ClassName, schema->TotalSize, !schema->OwnerPlugin.IsEmpty());

        for (size_t p = 0; p < schema->Properties.Num(); ++p)
        {
            const DynamicPropSchema &prop = schema->Properties[p];
            size_t off = prop.Offset;
            auto getAddr = [off](void *inst) -> void * { return reinterpret_cast<uint8 *>(inst) + off; };

            switch (prop.Type)
            {
            case EDynamicPropType::Int:
                reg.RegisterProperty<uint8, int32>(schema->ClassName, prop.Name, prop.DisplayName, [getAddr](void *inst)
                                                   { return reinterpret_cast<int32 *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Int64:
                reg.RegisterProperty<uint8, int64>(schema->ClassName, prop.Name, prop.DisplayName, [getAddr](void *inst)
                                                   { return reinterpret_cast<int64 *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Float:
                reg.RegisterProperty<uint8, float32>(schema->ClassName, prop.Name, prop.DisplayName,
                                                     [getAddr](void *inst)
                                                     { return reinterpret_cast<float32 *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Double:
                reg.RegisterProperty<uint8, float64>(schema->ClassName, prop.Name, prop.DisplayName,
                                                     [getAddr](void *inst)
                                                     { return reinterpret_cast<float64 *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Bool:
                reg.RegisterProperty<uint8, bool>(schema->ClassName, prop.Name, prop.DisplayName, [getAddr](void *inst)
                                                  { return reinterpret_cast<bool *>(getAddr(inst)); });
                break;
            case EDynamicPropType::String:
                reg.RegisterProperty<uint8, TEString>(schema->ClassName, prop.Name, prop.DisplayName,
                                                      [getAddr](void *inst)
                                                      { return reinterpret_cast<TEString *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Vec2:
                reg.RegisterProperty<uint8, TEVector2>(schema->ClassName, prop.Name, prop.DisplayName,
                                                       [getAddr](void *inst)
                                                       { return reinterpret_cast<TEVector2 *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Vec3:
                reg.RegisterProperty<uint8, TEVector>(schema->ClassName, prop.Name, prop.DisplayName,
                                                      [getAddr](void *inst)
                                                      { return reinterpret_cast<TEVector *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Vec4:
                reg.RegisterProperty<uint8, TEVector4>(schema->ClassName, prop.Name, prop.DisplayName,
                                                       [getAddr](void *inst)
                                                       { return reinterpret_cast<TEVector4 *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Color:
                reg.RegisterProperty<uint8, TEColor>(schema->ClassName, prop.Name, prop.DisplayName,
                                                     [getAddr](void *inst)
                                                     { return reinterpret_cast<TEColor *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Asset:
                reg.RegisterProperty<uint8, AssetHandle>(schema->ClassName, prop.Name, prop.DisplayName,
                                                         [getAddr](void *inst)
                                                         { return reinterpret_cast<AssetHandle *>(getAddr(inst)); });
                break;
            case EDynamicPropType::Entity:
                reg.RegisterProperty<uint8, EntityID>(schema->ClassName, prop.Name, prop.DisplayName,
                                                      [getAddr](void *inst)
                                                      { return reinterpret_cast<EntityID *>(getAddr(inst)); });
                break;
            }

            if (prop.RareSpec)
            {
                if (TEClass *cls = TEReflectionRegistry::Get().FindClassMutable(schema->ClassName))
                {
                    if (auto *refProp = const_cast<TEProperty *>(cls->FindProperty(prop.Name)))
                        refProp->ApplySpec(*prop.RareSpec, TEMemberModifiers::Public());
                }
            }
        }

        if (!schema->Category.IsEmpty())
            reg.SetComponentCategory(schema->ClassName, schema->Category);

        reg.SetCurrentRegistrationPlugin(prevOwner);
    }

    TEMap<TEString, TEScope<DynamicComponentSchema>> m_Schemas;
    TEMap<ComponentID, ComponentTypeInfo> m_TypeInfos;
    TEArray<TEScope<DynamicComponentSchema>> m_RetiredSchemas;
};

using DynamicSchemaRegistry = DynamicSchemaCompiler;
