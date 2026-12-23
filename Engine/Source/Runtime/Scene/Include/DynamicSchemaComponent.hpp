#pragma once

#include "PreRequisites.h"
#include "Asset.hpp"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "PropertyDrawers.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "Utils/TEFileSystem.hpp"

enum class EDynamicPropType : uint8
{
    Int = 0,
    Float = 1,
    Bool = 2,
    String = 3,
    Vec2 = 4,
    Color = 5,
    Asset = 6
};

struct DynamicPropSchema
{
    TEString Name;
    TEString DisplayName;
    EDynamicPropType Type = EDynamicPropType::String;
    TEString DefaultValue;
};

struct DynamicComponentSchema
{
    TEString ClassName;
    TEString DisplayName;
    TEString Category = "User Plugins";
    TEString OwnerPlugin;
    size_t AssignedSlot = static_cast<size_t>(-1);
    TEArray<DynamicPropSchema> Properties;
};

class TE_API DynamicComponentData : public TComponent
{
public:
    TEMap<TEString, int> IntFields;
    TEMap<TEString, float> FloatFields;
    TEMap<TEString, bool> BoolFields;
    TEMap<TEString, TEString> StringFields;
    TEMap<TEString, TEVector2> Vec2Fields;
    TEMap<TEString, TEColor> ColorFields;
    TEMap<TEString, AssetHandle> AssetFields;

    void InitializeFromSchema(const DynamicComponentSchema &schema)
    {
        for (size_t i = 0; i < schema.Properties.Num(); ++i)
        {
            const DynamicPropSchema &p = schema.Properties[i];
            switch (p.Type)
            {
            case EDynamicPropType::Int:
                IntFields[p.Name] = p.DefaultValue.IsEmpty() ? 0 : p.DefaultValue.ToInt();
                break;
            case EDynamicPropType::Float:
                FloatFields[p.Name] = p.DefaultValue.IsEmpty() ? 0.0f : p.DefaultValue.ToFloat();
                break;
            case EDynamicPropType::Bool:
                BoolFields[p.Name] = (p.DefaultValue == "true" || p.DefaultValue == "1");
                break;
            case EDynamicPropType::String:
                StringFields[p.Name] = p.DefaultValue;
                break;
            case EDynamicPropType::Vec2:
            {
                TEVector2 v(0.0f, 0.0f);
                if (!p.DefaultValue.IsEmpty())
                    TEPropertyDrawer<TEVector2>::Deserialize(&v, p.DefaultValue);
                Vec2Fields[p.Name] = v;
                break;
            }
            case EDynamicPropType::Color:
            {
                TEColor c = TEColor::White();
                if (!p.DefaultValue.IsEmpty())
                    TEPropertyDrawer<TEColor>::Deserialize(&c, p.DefaultValue);
                ColorFields[p.Name] = c;
                break;
            }
            case EDynamicPropType::Asset:
                AssetFields[p.Name] = p.DefaultValue.IsEmpty() ? static_cast<AssetHandle>(0)
                                                               : static_cast<AssetHandle>(p.DefaultValue.ToInt64());
                break;
            }
        }
    }
};

template <size_t SlotIndex> class DynamicSchemaSlotComponent : public DynamicComponentData
{
public:
    inline static TEString s_AssignedClassName = "DynamicSchemaSlot";
    inline static DynamicComponentSchema s_Schema;

    DynamicSchemaSlotComponent() { InitializeFromSchema(s_Schema); }
    virtual ~DynamicSchemaSlotComponent() override = default;

    virtual TEString GetClassName() const override { return s_AssignedClassName; }
};

class TE_API DynamicSchemaRegistry
{
public:
    static constexpr size_t MaxDynamicSchemas = 32;

    static DynamicSchemaRegistry &Get()
    {
        static DynamicSchemaRegistry s_Instance;
        return s_Instance;
    }

    bool RegisterSchemaFromFile(const TEString &filepath, const TEString &ownerPlugin = "")
    {
        if (!TEFileSystem::Exists(filepath))
            return false;

        TEString content = TEFileSystem::ReadAllText(filepath);
        return RegisterSchemaFromString(content, ownerPlugin);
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

            int colon = line.Find(":");
            if (colon < 0)
                continue;

            TEString key = line.Left(colon).Trim();
            TEString val = line.Mid(colon + 1).Trim();

            if (key == "Component")
                schema.ClassName = val;
            else if (key == "DisplayName")
                schema.DisplayName = val;
            else if (key == "Category")
                schema.Category = val;
            else if (key == "Prop")
            {
                // Format: Prop: FieldName|type|Display Label|defaultValue
                TEArray<TEString> parts = val.Split("|");
                if (parts.Num() >= 2)
                {
                    DynamicPropSchema prop;
                    prop.Name = parts[0].Trim();
                    TEString typeStr = parts[1].Trim();
                    prop.DisplayName = (parts.Num() > 2 && !parts[2].Trim().IsEmpty()) ? parts[2].Trim() : prop.Name;
                    prop.DefaultValue = (parts.Num() > 3) ? parts[3].Trim() : "";

                    if (typeStr == "int")
                        prop.Type = EDynamicPropType::Int;
                    else if (typeStr == "float")
                        prop.Type = EDynamicPropType::Float;
                    else if (typeStr == "bool")
                        prop.Type = EDynamicPropType::Bool;
                    else if (typeStr == "vec2")
                        prop.Type = EDynamicPropType::Vec2;
                    else if (typeStr == "color")
                        prop.Type = EDynamicPropType::Color;
                    else if (typeStr == "asset")
                        prop.Type = EDynamicPropType::Asset;
                    else
                        prop.Type = EDynamicPropType::String;

                    if (!prop.Name.IsEmpty())
                        schema.Properties.Add(prop);
                }
            }
        }

        if (schema.ClassName.IsEmpty())
            return false;
        if (schema.DisplayName.IsEmpty())
            schema.DisplayName = schema.ClassName;

        return RegisterSchema(schema);
    }

    bool RegisterSchema(DynamicComponentSchema schema)
    {
        if (schema.ClassName.IsEmpty())
            return false;

        // Reuse existing slot if re-registering same class
        size_t slot = static_cast<size_t>(-1);
        if (const DynamicComponentSchema *existing = m_Schemas.Find(schema.ClassName))
        {
            slot = existing->AssignedSlot;
        }
        else
        {
            for (size_t i = 0; i < MaxDynamicSchemas; ++i)
            {
                if (!m_SlotUsed[i])
                {
                    slot = i;
                    m_SlotUsed[i] = true;
                    break;
                }
            }
        }

        if (slot >= MaxDynamicSchemas)
            return false;

        schema.AssignedSlot = slot;
        m_Schemas[schema.ClassName] = schema;
        return BindSlot<0>(slot, m_Schemas[schema.ClassName]);
    }

    void UnloadPluginSchemas(const TEString &ownerPlugin)
    {
        if (ownerPlugin.IsEmpty())
            return;

        ComponentRegistry::Get().UnregisterPlugin(ownerPlugin);

        TEArray<TEString> toRemove;
        for (const auto &pair : m_Schemas)
        {
            if (pair.second.OwnerPlugin == ownerPlugin)
            {
                if (pair.second.AssignedSlot < MaxDynamicSchemas)
                    m_SlotUsed[pair.second.AssignedSlot] = false;
                toRemove.Add(pair.first);
            }
        }
        for (size_t i = 0; i < toRemove.Num(); ++i)
        {
            m_Schemas.Remove(toRemove[i]);
        }
    }

    const DynamicComponentSchema *FindSchema(const TEString &className) const { return m_Schemas.Find(className); }

private:
    DynamicSchemaRegistry()
    {
        for (size_t i = 0; i < MaxDynamicSchemas; ++i)
            m_SlotUsed[i] = false;
    }

    template <size_t I> bool BindSlot(size_t targetSlot, const DynamicComponentSchema &schema)
    {
        if constexpr (I >= MaxDynamicSchemas)
        {
            return false;
        }
        else
        {
            if (I != targetSlot)
                return BindSlot<I + 1>(targetSlot, schema);

            using SlotComp = DynamicSchemaSlotComponent<I>;
            SlotComp::s_AssignedClassName = schema.ClassName;
            SlotComp::s_Schema = schema;

            auto &reg = ComponentRegistry::Get();
            TEString prevOwner = reg.GetCurrentRegistrationPlugin();
            reg.SetCurrentRegistrationPlugin(schema.OwnerPlugin);

            reg.RegisterCustomComponent(
                schema.ClassName, schema.DisplayName, [](EntityManager *em, EntityID id) -> TComponent *
                { return em ? em->AddComponent<SlotComp>(id) : nullptr; }, typeid(SlotComp).hash_code(),
                schema.OwnerPlugin);

            for (size_t p = 0; p < schema.Properties.Num(); ++p)
            {
                const DynamicPropSchema prop = schema.Properties[p];
                TEString propKey = prop.Name;
                switch (prop.Type)
                {
                case EDynamicPropType::Int:
                    reg.RegisterProperty<SlotComp, int>(schema.ClassName, prop.Name, prop.DisplayName,
                                                        [propKey](void *inst)
                                                        { return &static_cast<SlotComp *>(inst)->IntFields[propKey]; });
                    break;
                case EDynamicPropType::Float:
                    reg.RegisterProperty<SlotComp, float>(
                        schema.ClassName, prop.Name, prop.DisplayName,
                        [propKey](void *inst) { return &static_cast<SlotComp *>(inst)->FloatFields[propKey]; });
                    break;
                case EDynamicPropType::Bool:
                    reg.RegisterProperty<SlotComp, bool>(
                        schema.ClassName, prop.Name, prop.DisplayName,
                        [propKey](void *inst) { return &static_cast<SlotComp *>(inst)->BoolFields[propKey]; });
                    break;
                case EDynamicPropType::String:
                    reg.RegisterProperty<SlotComp, TEString>(
                        schema.ClassName, prop.Name, prop.DisplayName,
                        [propKey](void *inst) { return &static_cast<SlotComp *>(inst)->StringFields[propKey]; });
                    break;
                case EDynamicPropType::Vec2:
                    reg.RegisterProperty<SlotComp, TEVector2>(
                        schema.ClassName, prop.Name, prop.DisplayName,
                        [propKey](void *inst) { return &static_cast<SlotComp *>(inst)->Vec2Fields[propKey]; });
                    break;
                case EDynamicPropType::Color:
                    reg.RegisterProperty<SlotComp, TEColor>(
                        schema.ClassName, prop.Name, prop.DisplayName,
                        [propKey](void *inst) { return &static_cast<SlotComp *>(inst)->ColorFields[propKey]; });
                    break;
                case EDynamicPropType::Asset:
                    reg.RegisterProperty<SlotComp, AssetHandle>(
                        schema.ClassName, prop.Name, prop.DisplayName,
                        [propKey](void *inst) { return &static_cast<SlotComp *>(inst)->AssetFields[propKey]; });
                    break;
                }
            }

            if (!schema.Category.IsEmpty())
            {
                reg.RegisterEntityPreset(schema.DisplayName, schema.Category,
                                         [](EntityID id, EntityManager *em)
                                         {
                                             if (em)
                                                 em->AddComponent<SlotComp>(id);
                                         });
            }

            reg.SetCurrentRegistrationPlugin(prevOwner);
            return true;
        }
    }

    TEMap<TEString, DynamicComponentSchema> m_Schemas;
    bool m_SlotUsed[MaxDynamicSchemas];
};
