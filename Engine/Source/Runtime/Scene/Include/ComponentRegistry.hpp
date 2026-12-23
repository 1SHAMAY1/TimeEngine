#pragma once
#include "TimeGUI.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "Reflection/TETypeIds.hpp"

// Out-of-line bridges into TEReflectionRegistry (defined in EntityManager.cpp) to avoid circular includes.
TE_API void TEBridgeRegisterEnum(const TEString &name, const TEArray<TEPair<TEString, int>> &values, bool isBitmask,
                                 bool isPlugin);
TE_API void TEBridgeRegisterComponent(const TEString &className, size_t sizeBytes, bool isPlugin);
TE_API void TEBridgeRegisterComponentProperty(const TEString &className, const TEString &propName,
                                              const TEString &displayName, const TEString &typeName, size_t sizeBytes,
                                              uint32_t flags, TEContainerKind container,
                                              TEFunction<bool(void *)> condition,
                                              TEFunction<bool(void *, const TEString &)> drawFn,
                                              TEFunction<void(void *, const void *)> onRepFn);

template <typename T> struct TEPropertyDrawer;

class TComponent;
class EntityManager;
using EntityID = uint64_t;

using PropertyDrawFunc = TEFunction<bool(void *, const TEString &)>;

struct PropertyMetadata
{
    TEString Name;
    TEString DisplayName;
    PropertyDrawFunc DrawFunc;
    size_t Offset;
    TEFunction<bool(void *)> Condition = nullptr; // Returns true if property should be visible
    TEString EnumName;                               // If set, this property is an enum
    TEFunction<TEString(void *)> SerializeFunc = nullptr;
    TEFunction<void(void *, const TEString &)> DeserializeFunc = nullptr;
};

using ComponentFactory = TEFunction<TComponent *(EntityManager *, EntityID)>;

// Factory that is given the newly created entity and can add / configure any components
using EntityPresetFactory = TEFunction<void(EntityID, EntityManager *)>;

struct EntityPreset
{
    TEString Name;     // Display name in the menu (e.g. "Point Light")
    TEString Category; // Optional category header (e.g. "Lights", "Shapes")
    EntityPresetFactory Create;
    TEString OwnerPlugin;
};

struct ComponentMetadata
{
    TEString ClassName;
    TEString DisplayName;
    ComponentFactory Factory;
    TEArray<PropertyMetadata> Properties;
    size_t TypeHashCode = typeid(void).hash_code();
    bool IsInternal = false; // If true, hidden from Hierarchy component tree (shown in Properties only)
    TEString Category = "General";
    TEString OwnerPlugin;
};

struct EnumMetadata
{
    TEString Name;
    TEArray<TEPair<TEString, int>> Values;
    bool IsBitmask = false;
};

class ComponentRegistry
{
public:
    static ComponentRegistry &Get()
    {
        static ComponentRegistry instance;
        return instance;
    }

    template <typename T> bool RegisterComponent(const TEString &className, const TEString &displayName);

    bool RegisterCustomComponent(const TEString &className, const TEString &displayName, ComponentFactory factory,
                                 size_t typeHashCode = 0, const TEString &explicitOwnerPlugin = "")
    {
        TEString owner = explicitOwnerPlugin.IsEmpty() ? m_CurrentOwnerPlugin : explicitOwnerPlugin;
        auto &meta = m_Components[className];
        meta.ClassName = className;
        meta.DisplayName = displayName;
        meta.Factory = TEMove(factory);
        if (typeHashCode != 0)
        {
            meta.TypeHashCode = typeHashCode;
            m_TypeToName[typeHashCode] = className;
        }
        meta.OwnerPlugin = owner;
        return true;
    }

    void SetCurrentRegistrationPlugin(const TEString &pluginName) { m_CurrentOwnerPlugin = pluginName; }
    const TEString &GetCurrentRegistrationPlugin() const { return m_CurrentOwnerPlugin; }

    void UnregisterPlugin(const TEString &pluginName)
    {
        if (pluginName.IsEmpty())
            return;

        TEArray<TEString> toRemove;
        for (const auto &pair : m_Components)
        {
            if (pair.second.OwnerPlugin == pluginName)
            {
                toRemove.Add(pair.first);
            }
        }
        for (size_t i = 0; i < toRemove.Num(); ++i)
        {
            const ComponentMetadata *meta = m_Components.Find(toRemove[i]);
            if (meta && meta->TypeHashCode != 0)
            {
                m_TypeToName.Remove(meta->TypeHashCode);
            }
            m_Components.Remove(toRemove[i]);
        }

        for (size_t i = m_EntityPresets.Num(); i > 0; --i)
        {
            if (m_EntityPresets[i - 1].OwnerPlugin == pluginName)
            {
                m_EntityPresets.RemoveAt(i - 1);
            }
        }
    }

    template <typename Class, typename Type>
    bool RegisterProperty(const TEString &className, const TEString &propName, const TEString &displayName,
                          const TEString &typeName, Type Class::*member,
                          TEFunction<bool(void *)> condition = nullptr,
                          uint32_t flags = TEProp_EditAnywhere | TEProp_ScriptReadWrite,
                          TEFunction<void(void *, const void *)> onRepFn = nullptr)
    {
        auto &meta = m_Components[className];
        for (const auto &p : meta.Properties)
        {
            if (p.Name == propName)
                return true;
        }

        PropertyDrawFunc drawFn;
        TEFunction<TEString(void *)> serFn;
        TEFunction<void(void *, const TEString &)> deserFn;
        TEString enumName;

        if constexpr (TEIsEnum_v<Type>)
        {
            enumName = typeName;
            drawFn = [member, enumName, propName](void *instance, const TEString &label) -> bool
            {
                bool changed = false;
                Type *valPtr = &(static_cast<Class *>(instance)->*member);
                int *val = reinterpret_cast<int *>(valPtr);
                auto enumMeta = ComponentRegistry::Get().GetEnumMetadata(enumName);
                if (enumMeta)
                {
                    TEString imguiLabel = label + "###" + propName;
                    if (enumMeta->IsBitmask)
                    {
                        TEString preview;
                        if (*val == 0)
                        {
                            for (const auto &pair : enumMeta->Values)
                            {
                                if (pair.Value == 0)
                                {
                                    preview = pair.Key;
                                    break;
                                }
                            }
                            if (preview.IsEmpty())
                                preview = "None";
                        }
                        else
                        {
                            for (const auto &pair : enumMeta->Values)
                            {
                                if (pair.Value != 0 && (*val & pair.Value) == pair.Value)
                                {
                                    if (!preview.IsEmpty())
                                        preview += " | ";
                                    preview += pair.Key;
                                }
                            }
                            if (preview.IsEmpty())
                                preview = TEString::FromInt(*val);
                        }

                        if (TimeGUI::BeginCombo(imguiLabel.c_str(), preview.c_str()))
                        {
                            if (TimeGUI::Selectable("None (Clear)", *val == 0))
                            {
                                *val = 0;
                                changed = true;
                            }
                            TimeGUI::Separator();
                            for (const auto &pair : enumMeta->Values)
                            {
                                if (pair.Value == 0)
                                    continue;
                                bool hasFlag = (*val & pair.Value) == pair.Value;
                                TEString checkLabel = pair.Key + "###flag_" + TEString::FromInt(pair.Value);
                                if (TimeGUI::Checkbox(checkLabel.c_str(), &hasFlag))
                                {
                                    if (hasFlag)
                                        *val |= pair.Value;
                                    else
                                        *val &= ~pair.Value;
                                    changed = true;
                                }
                            }
                            TimeGUI::EndCombo();
                        }
                    }
                    else
                    {
                        const char *current = "Unknown";
                        for (const auto &pair : enumMeta->Values)
                        {
                            if (pair.Value == *val)
                            {
                                current = pair.Key.c_str();
                                break;
                            }
                        }
                        if (TimeGUI::BeginCombo(imguiLabel.c_str(), current))
                        {
                            for (const auto &pair : enumMeta->Values)
                            {
                                bool isSelected = (pair.Value == *val);
                                TEString selectableId = pair.Key + "###" + TEString::FromInt(pair.Value);
                                if (TimeGUI::Selectable(selectableId.c_str(), isSelected))
                                {
                                    *val = pair.Value;
                                    changed = true;
                                }
                                if (isSelected)
                                    TimeGUI::SetItemDefaultFocus();
                            }
                            TimeGUI::EndCombo();
                        }
                    }
                }
                else
                {
                    TimeGUI::Text(TEString::Format("%s: Enum %s not found", label.c_str(), enumName.c_str()));
                }
                return changed;
            };
            serFn = [member](void *instance) -> TEString
            {
                Type *valPtr = &(static_cast<Class *>(instance)->*member);
                return TEString::FromInt(static_cast<int>(*valPtr));
            };
            deserFn = [member](void *instance, const TEString &data)
            {
                if (data.IsEmpty())
                    return;
                Type *valPtr = &(static_cast<Class *>(instance)->*member);
                *valPtr = static_cast<Type>(data.ToInt());
            };
        }
        else
        {
            drawFn = [member, propName](void *instance, const TEString &label) -> bool
            {
                TEString uiLabel = label + "###" + propName;
                Type *ptr = &(static_cast<Class *>(instance)->*member);
                return TEPropertyDrawer<Type>::Draw(ptr, uiLabel);
            };
            serFn = [member](void *instance) -> TEString
            {
                Type *ptr = &(static_cast<Class *>(instance)->*member);
                return TEPropertyDrawer<Type>::Serialize(ptr);
            };
            deserFn = [member](void *instance, const TEString &data)
            {
                Type *ptr = &(static_cast<Class *>(instance)->*member);
                TEPropertyDrawer<Type>::Deserialize(ptr, data);
            };
        }

        meta.Properties.Add({propName, displayName, drawFn, 0, condition, enumName, serFn, deserFn});
        TEBridgeRegisterComponentProperty(className, propName, displayName, typeName, sizeof(Type), flags,
                                          TEContainerKind::Single, condition, drawFn, onRepFn);
        return true;
    }

    template <typename Class, typename Type>
    bool RegisterProperty(const TEString &className, const TEString &propName, const TEString &displayName,
                          const TEString &typeName, Type Class::*member, uint32_t flags,
                          TEFunction<bool(void *)> condition = nullptr,
                          TEFunction<void(void *, const void *)> onRepFn = nullptr)
    {
        return RegisterProperty<Class, Type>(className, propName, displayName, typeName, member, condition, flags,
                                             onRepFn);
    }

    template <typename Class, typename Type>
    bool RegisterProperty(const TEString &className, const TEString &propName, const TEString &displayName,
                          Type Class::*member, TEFunction<bool(void *)> condition = nullptr)
    {
        return RegisterProperty<Class, Type>(className, propName, displayName, "", member, condition);
    }

    template <typename Class, typename Type>
    bool RegisterProperty(const TEString &className, const TEString &propName, const TEString &displayName,
                          TEFunction<Type *(void *)> getPtr, TEFunction<bool(void *)> condition = nullptr)
    {
        auto &meta = m_Components[className];
        for (const auto &p : meta.Properties)
        {
            if (p.Name == propName)
                return true;
        }
        meta.Properties.Add({propName, displayName,
                             [getPtr, propName](void *instance, const TEString &label) -> bool
                             {
                                 TEString uiLabel = label + "###" + propName;
                                 Type *ptr = getPtr(instance);
                                 if (ptr)
                                     return TEPropertyDrawer<Type>::Draw(ptr, uiLabel);
                                 return false;
                             },
                             0, condition, "",
                             [getPtr](void *instance) -> TEString
                             {
                                 Type *ptr = getPtr(instance);
                                 return ptr ? TEPropertyDrawer<Type>::Serialize(ptr) : "";
                             },
                             [getPtr](void *instance, const TEString &data)
                             {
                                 Type *ptr = getPtr(instance);
                                 if (ptr)
                                     TEPropertyDrawer<Type>::Deserialize(ptr, data);
                             }});
        return true;
    }

    template <typename E>
    bool RegisterEnum(const TEString &name, const TEArray<TEPair<TEString, E>> &values, bool isBitmask = false)
    {
        auto &meta = m_Enums[name];
        if (!meta.Values.IsEmpty())
            return true; // Already registered

        meta.Name = name;
        meta.IsBitmask = isBitmask;
        for (const auto &[vName, value] : values)
        {
            meta.Values.Add({vName, (int)value});
        }
        TEBridgeRegisterEnum(name, meta.Values, isBitmask, !m_CurrentOwnerPlugin.IsEmpty());
        return true;
    }

    const TEMap<TEString, ComponentMetadata> &GetComponents() const { return m_Components; }

    const ComponentMetadata *GetMetadata(const TEString &className) const
    {
        return m_Components.Find(className);
    }

    const ComponentMetadata *GetMetadata(size_t typeHashCode) const
    {
        const TEString *name = m_TypeToName.Find(typeHashCode);
        if (name)
            return GetMetadata(*name);
        return nullptr;
    }

    const EnumMetadata *GetEnumMetadata(const TEString &name) const
    {
        return m_Enums.Find(name);
    }

    TEMap<TEString, ComponentFactory> GetEntries() const
    {
        TEMap<TEString, ComponentFactory> entries;
        for (auto const &[name, meta] : m_Components)
        {
            entries[meta.DisplayName] = meta.Factory;
        }
        return entries;
    }

    bool RegisterEntityPreset(const TEString &name, const TEString &category, EntityPresetFactory factory)
    {
        // Check for duplicates (occurs if headers are included in multiple DLL/EXE modules)
        for (const auto &p : m_EntityPresets)
        {
            if (p.Name == name)
                return true;
        }

        m_EntityPresets.Add({name, category, TEMove(factory), m_CurrentOwnerPlugin});

        // Sort by category then name for clean grouping in the UI
        m_EntityPresets.Sort(
            [](const EntityPreset &a, const EntityPreset &b)
            {
                if (a.Category != b.Category)
                    return a.Category < b.Category;
                return a.Name < b.Name;
            });

        return true;
    }

    const TEArray<EntityPreset> &GetEntityPresets() const { return m_EntityPresets; }

    bool MarkInternal(const TEString &className)
    {
        ComponentMetadata *meta = m_Components.Find(className);
        if (meta)
            meta->IsInternal = true;
        return true;
    }

    bool SetComponentCategory(const TEString &className, const TEString &category)
    {
        auto *meta = m_Components.Find(className);
        if (meta)
            meta->Category = category;
        return true;
    }

private:
    ComponentRegistry() : m_Components(), m_TypeToName(), m_Enums() {}
    TEMap<TEString, ComponentMetadata> m_Components;
    TEMap<size_t, TEString> m_TypeToName;
    TEMap<TEString, EnumMetadata> m_Enums;
    TEArray<EntityPreset> m_EntityPresets;
    TEString m_CurrentOwnerPlugin;
};

// Mark a component as internal (hidden from Scene Hierarchy component tree)
struct TEComponentInternalRegistrar
{
    TEComponentInternalRegistrar(const char *className) { ComponentRegistry::Get().MarkInternal(className); }
};

// Assign a category to a registered component (e.g., "UI", "Physics", "Audio")
struct TEComponentCategoryRegistrar
{
    TEComponentCategoryRegistrar(const char *className, const char *category)
    {
        ComponentRegistry::Get().SetComponentCategory(className, category);
    }
};

// Self-registering preset helper - registers once at startup
struct TEPresetRegistrar
{
    TEPresetRegistrar(const char *displayName, const TEString &category, EntityPresetFactory factory)
    {
        ComponentRegistry::Get().RegisterEntityPreset(displayName, category, TEMove(factory));
    }
};

// Canonical unified registration macros (all bridged straight into TEReflectionRegistry)
#define TE_REGISTER_COMPONENT(Class, DisplayName)                                                                      \
    inline static bool s_##Class##_Reg = ComponentRegistry::Get().RegisterComponent<Class>(#Class, DisplayName);

#define TE_REGISTER_PROPERTY(Class, Type, Var, DName, ...)                                                             \
    inline static bool s_##Class##_##Var##_Reg =                                                                       \
        ComponentRegistry::Get().RegisterProperty<Class, Type>(#Class, #Var, DName, #Type, &Class::Var, ##__VA_ARGS__);

#define TE_REGISTER_ENUM(EnumType, ...)                                                                                \
    inline static bool EnumType##_Reg = ComponentRegistry::Get().RegisterEnum<EnumType>(#EnumType, {__VA_ARGS__});

#define TE_REGISTER_ENUM_BITMASK(EnumType, ...)                                                                        \
    inline static bool EnumType##_Reg =                                                                                \
        ComponentRegistry::Get().RegisterEnum<EnumType>(#EnumType, {__VA_ARGS__}, true);

#define TE_COMPONENT_INTERNAL(Class) inline static TEComponentInternalRegistrar s_##Class##_InternalReg(#Class);

#define TE_COMPONENT_CATEGORY(Class, Category)                                                                         \
    inline static TEComponentCategoryRegistrar s_##Class##_CategoryReg(#Class, Category);

#define TE_REGISTER_PRESET(UniqueName, DisplayName, Category, ...)                                                     \
    inline static TEPresetRegistrar s_preset_##UniqueName##_Reg(DisplayName, Category, __VA_ARGS__);

#include "PropertyDrawers.hpp"
#include "EntityManager.hpp"
