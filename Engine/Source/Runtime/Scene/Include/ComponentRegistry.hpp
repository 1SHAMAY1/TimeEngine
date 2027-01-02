#pragma once
#include "TimeGUI.hpp"
#include "MathUtils.hpp"
#include "TScriptMacros.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "ECS/ComponentTypeID.hpp"
#include "Reflection/TETypeIds.hpp"

// Out-of-line bridges into TEReflectionRegistry (defined in EntityManager.cpp) to avoid circular includes.
TE_API bool TEBridgeGetEnumMetadata(const TEString &name, TEArray<TEPair<TEString, int>> &outValues,
                                    bool &outIsBitmask);
TE_API void TEBridgeRegisterComponent(const TEString &className, size_t sizeBytes, bool isPlugin);
TE_API void TEBridgeRegisterComponentProperty(const TEString &className, const TEString &propName,
                                              const TEString &displayName, const TEString &typeName, size_t sizeBytes,
                                              uint32_t flags, TEContainerKind container,
                                              TEFunction<bool(void *)> condition,
                                              TEFunction<bool(void *, const TEString &)> drawFn,
                                              TEFunction<void(void *, const void *)> onRepFn);

template <typename T> struct TEPropertyDrawer;

class EntityManager;
class Renderer2D;
class Material;
using EntityID = uint64_t;

using PropertyDrawFunc = TEFunction<bool(void *, const TEString &)>;

struct PropertyMetadata
{
    TEString Name;
    TEString DisplayName;
    PropertyDrawFunc DrawFunc;
    size_t Offset;
    TEFunction<bool(void *)> Condition = nullptr; // Returns true if property should be visible
    TEString EnumName;                            // If set, this property is an enum
    TEFunction<TEString(void *)> SerializeFunc = nullptr;
    TEFunction<void(void *, const TEString &)> DeserializeFunc = nullptr;
};

using ComponentFactory = TEFunction<void *(EntityManager *, EntityID)>;
using InspectorDrawerFn = TEFunction<void(EntityManager *, EntityID, void *)>;
using PropertyChangedFn = TEFunction<void(EntityManager *, EntityID, void *, const TEString &)>;
using ComponentRenderFn = TEFunction<void(const void *, Renderer2D *, const TEMatrix4 &, const TERef<Material> &)>;
using ComponentTickFn = TEFunction<void(EntityManager *, EntityID, void *, float)>;

struct ComponentEditorAction
{
    TEString Label;
    TEString Category;
    TEString Tooltip;
    TEFunction<void(EntityManager *, EntityID, void *)> Invoke;
    bool ModifiesScene = true;
};

struct GeometryProviderOps
{
    TEFunction<TEArray<TEVector2>(const void *, const TEMatrix4 &)> GetWorldVertices;
    TEFunction<bool(const void *, const TEMatrix4 &, const TEVector2 &)> ContainsPoint;
    TEFunction<bool(const void *)> CastsOcclusionShadow;
};

struct SerializeHookOps
{
    TEFunction<void(const void *, TEString &)> CustomSerialize;
    TEFunction<void(void *, const TEArray<TEString> &)> CustomDeserialize;
};

struct LifecycleOps
{
    TEFunction<void(EntityManager *, EntityID, void *)> OnInit;
    TEFunction<void(EntityManager *, EntityID, void *)> OnAttach;
    TEFunction<void(EntityManager *, EntityID, void *)> OnDetach;
};

inline bool TEGeometryPolygonContainsPoint(const TEArray<TEVector2> &vertices, const TEVector2 &point)
{
    if (vertices.Num() < 3)
        return false;

    bool inside = false;
    const size_t n = vertices.Num();
    for (size_t i = 0, j = n - 1; i < n; j = i++)
    {
        const float xi = vertices[i].x, yi = vertices[i].y;
        const float xj = vertices[j].x, yj = vertices[j].y;

        const bool intersect =
            ((yi > point.y) != (yj > point.y)) && (point.x < (xj - xi) * (point.y - yi) / (yj - yi + 0.0000001f) + xi);
        if (intersect)
            inside = !inside;
    }
    return inside;
}

struct ComponentMetadata
{
    ComponentID ID = NullComponentID;
    TEString ClassName;
    TEString DisplayName;
    ComponentFactory Factory;
    TEArray<PropertyMetadata> Properties;
    uint64 TypeHash = 0;
    bool IsInternal = false; // If true, hidden from Hierarchy component tree (shown in Properties only)
    TEString Category = "General";
    TEString IconKey;
    TEString OwnerPlugin;

    // Pure-data ECS side-table callbacks (zero virtuals on component structs)
    InspectorDrawerFn InspectorDrawer;
    PropertyChangedFn OnPropertyChanged;
    GeometryProviderOps GeometryOps;
    SerializeHookOps SerializeHooks;
    LifecycleOps Lifecycle;
    ComponentRenderFn OnRender;
    ComponentTickFn OnTick;
    ComponentTickFn OnEditorTick;
    TEArray<ComponentEditorAction> EditorActions;
    TEArray<TEString> HiddenProperties;

    bool IsPropertyHidden(const TEString &propName) const
    {
        for (size_t i = 0; i < HiddenProperties.Num(); ++i)
        {
            if (HiddenProperties[i] == propName)
                return true;
        }
        return false;
    }
};

class ComponentInterfaceRegistry
{
public:
    template <typename InterfaceT, typename CompT> void Register(const InterfaceT *vtable)
    {
        const uint64 ifaceID = ComponentTypeID::GetTypeHash<InterfaceT>();
        const ComponentID compID = ComponentTypeID::Get<CompT>();
        m_Interfaces[ifaceID][compID] = static_cast<const void *>(vtable);
    }

    template <typename InterfaceT> [[nodiscard]] const InterfaceT *Find(ComponentID compID) const
    {
        const uint64 ifaceID = ComponentTypeID::GetTypeHash<InterfaceT>();
        const auto *byComp = m_Interfaces.Find(ifaceID);
        if (!byComp)
            return nullptr;
        const auto *entry = byComp->Find(compID);
        return entry ? static_cast<const InterfaceT *>(*entry) : nullptr;
    }

    void UnregisterComponent(ComponentID compID)
    {
        for (auto &pair : m_Interfaces)
            pair.second.Remove(compID);
    }

private:
    TEMap<uint64, TEMap<ComponentID, const void *>> m_Interfaces;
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
    TE_API static ComponentRegistry &Get();

    template <typename T> bool RegisterComponent(const TEString &className, const TEString &displayName);

    bool RegisterCustomComponent(const TEString &className, const TEString &displayName, ComponentFactory factory,
                                 uint64 typeHash = 0, const TEString &explicitOwnerPlugin = "",
                                 ComponentID explicitID = NullComponentID)
    {
        TEString owner = explicitOwnerPlugin.IsEmpty() ? m_CurrentOwnerPlugin : explicitOwnerPlugin;
        auto &meta = m_Components[className];
        meta.ClassName = className;
        meta.DisplayName = displayName;
        meta.Factory = TEMove(factory);
        if (explicitID != NullComponentID)
        {
            meta.ID = explicitID;
            m_IDToName[explicitID] = className;
        }
        else if (meta.ID == NullComponentID)
        {
            meta.ID = ComponentTypeID::Intern(TEStringView(className.c_str(), className.Length()));
            m_IDToName[meta.ID] = className;
        }
        if (typeHash != 0)
        {
            meta.TypeHash = typeHash;
            m_TypeToName[typeHash] = className;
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
            if (meta)
            {
                if (meta->TypeHash != 0)
                    m_TypeToName.Remove(meta->TypeHash);
                if (meta->ID != NullComponentID)
                {
                    m_IDToName.Remove(meta->ID);
                    m_Interfaces.UnregisterComponent(meta->ID);
                }
            }
            m_Components.Remove(toRemove[i]);
        }
    }

    void RegisterInspectorDrawer(const TEString &className, InspectorDrawerFn fn)
    {
        m_Components[className].InspectorDrawer = TEMove(fn);
    }

    void RegisterPropertyChanged(const TEString &className, PropertyChangedFn fn)
    {
        m_Components[className].OnPropertyChanged = TEMove(fn);
    }

    void RegisterGeometryOps(const TEString &className, GeometryProviderOps ops)
    {
        m_Components[className].GeometryOps = TEMove(ops);
    }

    void RegisterSerializeHooks(const TEString &className, SerializeHookOps ops)
    {
        m_Components[className].SerializeHooks = TEMove(ops);
    }

    void RegisterLifecycleOps(const TEString &className, LifecycleOps ops)
    {
        m_Components[className].Lifecycle = TEMove(ops);
    }

    void RegisterRenderFn(const TEString &className, ComponentRenderFn fn)
    {
        m_Components[className].OnRender = TEMove(fn);
    }

    void RegisterTickFn(const TEString &className, ComponentTickFn fn) { m_Components[className].OnTick = TEMove(fn); }

    void RegisterEditorTickFn(const TEString &className, ComponentTickFn fn)
    {
        m_Components[className].OnEditorTick = TEMove(fn);
    }

    void RegisterEditorAction(const TEString &className, ComponentEditorAction action)
    {
        m_Components[className].EditorActions.Add(TEMove(action));
    }

    template <typename CompT>
    void RegisterEditorAction(const TEString &className, const TEString &label,
                              TEFunction<void(EntityManager *, EntityID, CompT *)> invoke,
                              const TEString &category = "", const TEString &tooltip = "", bool modifiesScene = true)
    {
        ComponentEditorAction action;
        action.Label = label;
        action.Category = category;
        action.Tooltip = tooltip;
        action.ModifiesScene = modifiesScene;
        action.Invoke = [fn = TEMove(invoke)](EntityManager *em, EntityID id, void *ptr)
        {
            if (ptr && fn)
                fn(em, id, static_cast<CompT *>(ptr));
        };
        RegisterEditorAction(className, TEMove(action));
    }

    void RegisterHiddenProperty(const TEString &className, const TEString &propName)
    {
        auto &hidden = m_Components[className].HiddenProperties;
        for (size_t i = 0; i < hidden.Num(); ++i)
        {
            if (hidden[i] == propName)
                return;
        }
        hidden.Add(propName);
    }

    void TickComponents(EntityManager &em, float dt, bool isEditor) const;

    ComponentInterfaceRegistry &GetInterfaceRegistry() { return m_Interfaces; }
    const ComponentInterfaceRegistry &GetInterfaceRegistry() const { return m_Interfaces; }

    template <typename Class, typename Type>
    bool RegisterProperty(const TEString &className, const TEString &propName, const TEString &displayName,
                          const TEString &typeName, Type Class::*member, TEFunction<bool(void *)> condition = nullptr,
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
                TEArray<TEPair<TEString, int>> enumValues;
                bool enumIsBitmask = false;
                if (TEBridgeGetEnumMetadata(enumName, enumValues, enumIsBitmask))
                {
                    TEString imguiLabel = label + "###" + propName;
                    if (enumIsBitmask)
                    {
                        TEString preview;
                        if (*val == 0)
                        {
                            for (const auto &pair : enumValues)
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
                            for (const auto &pair : enumValues)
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
                            for (const auto &pair : enumValues)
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
                        for (const auto &pair : enumValues)
                        {
                            if (pair.Value == *val)
                            {
                                current = pair.Key.c_str();
                                break;
                            }
                        }
                        if (TimeGUI::BeginCombo(imguiLabel.c_str(), current))
                        {
                            for (const auto &pair : enumValues)
                            {
                                bool isSelected = (pair.Value == *val);
                                TEString selectableId = pair.Key + "###" + TEString::FromInt(pair.Value);
                                if (TimeGUI::Selectable(selectableId.c_str(), isSelected))
                                {
                                    *val = pair.Value;
                                    changed = true;
                                }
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

    const TEMap<TEString, ComponentMetadata> &GetComponents() const { return m_Components; }

    const ComponentMetadata *GetMetadata(const TEString &className) const { return m_Components.Find(className); }

    const ComponentMetadata *GetMetadataByID(ComponentID compID) const
    {
        const TEString *name = m_IDToName.Find(compID);
        return name ? GetMetadata(*name) : nullptr;
    }

    const ComponentMetadata *GetMetadataByHash(uint64 typeHash) const
    {
        const TEString *name = m_TypeToName.Find(typeHash);
        if (name)
            return GetMetadata(*name);
        return nullptr;
    }

    const ComponentMetadata *GetMetadata(uint64 typeHash) const { return GetMetadataByHash(typeHash); }

    TEMap<TEString, ComponentFactory> GetEntries() const
    {
        TEMap<TEString, ComponentFactory> entries;
        for (auto const &[name, meta] : m_Components)
        {
            entries[meta.DisplayName] = meta.Factory;
        }
        return entries;
    }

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

    bool SetComponentIconKey(const TEString &className, const TEString &iconKey)
    {
        auto *meta = m_Components.Find(className);
        if (meta)
            meta->IconKey = iconKey;
        return true;
    }

private:
    ComponentRegistry() : m_Components(), m_TypeToName(), m_IDToName() {}
    TEMap<TEString, ComponentMetadata> m_Components;
    TEMap<uint64, TEString> m_TypeToName;
    TEMap<ComponentID, TEString> m_IDToName;
    ComponentInterfaceRegistry m_Interfaces;
    TEString m_CurrentOwnerPlugin;
};

// Assign a category to a registered component (e.g., "UI", "Physics", "Audio")
struct TEComponentCategoryRegistrar
{
    TEComponentCategoryRegistrar(const char *className, const char *category)
    {
        ComponentRegistry::Get().SetComponentCategory(className, category);
    }
};

#include "PropertyDrawers.hpp"
#include "EntityManager.hpp"

template <typename T>
inline bool ComponentRegistry::RegisterComponent(const TEString &className, const TEString &displayName)
{
    auto &meta = m_Components[className];
    const ComponentID compID = ComponentTypeID::Get<T>();
    const uint64 typeHash = ComponentTypeID::GetTypeHash<T>();

    meta.ID = compID;
    meta.ClassName = className;
    meta.DisplayName = displayName;
    meta.TypeHash = typeHash;
    meta.Factory = [](EntityManager *em, EntityID id) -> void *
    { return static_cast<void *>(em->AddComponent<T>(id)); };
    meta.OwnerPlugin = m_CurrentOwnerPlugin;
    m_TypeToName[typeHash] = className;
    m_IDToName[compID] = className;

    // Auto-wire pure-data side-table hooks via C++20 requires (zero virtuals on T)
    if constexpr (requires(T &c, EntityManager *em, EntityID id, const TEString &prop) {
                      c.OnPropertyChanged(em, id, prop);
                  })
    {
        meta.OnPropertyChanged = [](EntityManager *em, EntityID id, void *ptr, const TEString &prop)
        {
            if (ptr)
                static_cast<T *>(ptr)->OnPropertyChanged(em, id, prop);
        };
    }
    else if constexpr (requires(T &c, const TEString &prop) { c.OnPropertyChanged(prop); })
    {
        meta.OnPropertyChanged = [](EntityManager *, EntityID, void *ptr, const TEString &prop)
        {
            if (ptr)
                static_cast<T *>(ptr)->OnPropertyChanged(prop);
        };
    }

    if constexpr (requires(T &c, EntityManager *em, EntityID id) { c.OnDrawInspector(em, id); })
    {
        meta.InspectorDrawer = [](EntityManager *em, EntityID id, void *ptr)
        {
            if (ptr)
                static_cast<T *>(ptr)->OnDrawInspector(em, id);
        };
    }
    else if constexpr (requires(T &c) { c.OnDrawInspector(); })
    {
        meta.InspectorDrawer = [](EntityManager *, EntityID, void *ptr)
        {
            if (ptr)
                static_cast<T *>(ptr)->OnDrawInspector();
        };
    }

    if constexpr (requires(const T &c, const TEMatrix4 &m) { c.GetWorldVertices(m); })
    {
        meta.GeometryOps.GetWorldVertices = [](const void *ptr, const TEMatrix4 &m) -> TEArray<TEVector2>
        { return ptr ? static_cast<const T *>(ptr)->GetWorldVertices(m) : TEArray<TEVector2>{}; };
    }

    if constexpr (requires(const T &c, const TEMatrix4 &m, const TEVector2 &pt) { c.ContainsPoint(m, pt); })
    {
        meta.GeometryOps.ContainsPoint = [](const void *ptr, const TEMatrix4 &m, const TEVector2 &pt) -> bool
        { return ptr ? static_cast<const T *>(ptr)->ContainsPoint(m, pt) : false; };
    }
    else if constexpr (requires(const T &c, const TEMatrix4 &m) { c.GetWorldVertices(m); })
    {
        meta.GeometryOps.ContainsPoint = [](const void *ptr, const TEMatrix4 &m, const TEVector2 &pt) -> bool
        {
            if (!ptr)
                return false;
            return TEGeometryPolygonContainsPoint(static_cast<const T *>(ptr)->GetWorldVertices(m), pt);
        };
    }

    if constexpr (requires(const T &c) { c.CastsOcclusionShadow(); })
    {
        meta.GeometryOps.CastsOcclusionShadow = [](const void *ptr) -> bool
        { return ptr ? static_cast<const T *>(ptr)->CastsOcclusionShadow() : false; };
    }

    if constexpr (requires(const T &c, Renderer2D *r, const TEMatrix4 &m, const TERef<Material> &mat) {
                      c.OnRender(r, m, mat);
                  })
    {
        meta.OnRender = [](const void *ptr, Renderer2D *r, const TEMatrix4 &m, const TERef<Material> &mat)
        {
            if (ptr)
                static_cast<const T *>(ptr)->OnRender(r, m, mat);
        };
    }

    if constexpr (requires(T &c, float dt, EntityManager *em, EntityID id) { c.Tick(dt, em, id); })
    {
        meta.OnTick = [](EntityManager *em, EntityID id, void *ptr, float dt)
        {
            if (ptr)
                static_cast<T *>(ptr)->Tick(dt, em, id);
        };
    }
    else if constexpr (requires(T &c, EntityManager *em, EntityID id, float dt) { c.Tick(em, id, dt); })
    {
        meta.OnTick = [](EntityManager *em, EntityID id, void *ptr, float dt)
        {
            if (ptr)
                static_cast<T *>(ptr)->Tick(em, id, dt);
        };
    }
    else if constexpr (requires(T &c, float dt) { c.Tick(dt); })
    {
        meta.OnTick = [](EntityManager *, EntityID, void *ptr, float dt)
        {
            if (ptr)
                static_cast<T *>(ptr)->Tick(dt);
        };
    }

    if constexpr (requires(T &c, EntityManager *em, EntityID id, float dt) { c.EditorTick(em, id, dt); })
    {
        meta.OnEditorTick = [](EntityManager *em, EntityID id, void *ptr, float dt)
        {
            if (ptr)
                static_cast<T *>(ptr)->EditorTick(em, id, dt);
        };
    }
    else if constexpr (requires(T &c, float dt) { c.EditorTick(dt); })
    {
        meta.OnEditorTick = [](EntityManager *, EntityID, void *ptr, float dt)
        {
            if (ptr)
                static_cast<T *>(ptr)->EditorTick(dt);
        };
    }
    else if constexpr (requires(T &c, float dt) {
                           static_cast<bool>(c.bPreviewInEditor);
                           c.Tick(dt);
                       })
    {
        meta.OnEditorTick = [](EntityManager *, EntityID, void *ptr, float dt)
        {
            if (ptr)
            {
                auto *comp = static_cast<T *>(ptr);
                if (comp->bPreviewInEditor)
                    comp->Tick(dt);
            }
        };
    }

    if constexpr (requires(T &c, EntityManager *em, EntityID id) { c.OnInitialize(em, id); })
    {
        meta.Lifecycle.OnInit = [](EntityManager *em, EntityID id, void *ptr)
        {
            if (ptr)
                static_cast<T *>(ptr)->OnInitialize(em, id);
        };
    }

    if constexpr (requires(T &c, EntityManager *em, EntityID id) { c.OnAttach(em, id); })
    {
        meta.Lifecycle.OnAttach = [](EntityManager *em, EntityID id, void *ptr)
        {
            if (ptr)
                static_cast<T *>(ptr)->OnAttach(em, id);
        };
    }

    if constexpr (requires(T &c, EntityManager *em, EntityID id) { c.OnDetach(em, id); })
    {
        meta.Lifecycle.OnDetach = [](EntityManager *em, EntityID id, void *ptr)
        {
            if (ptr)
                static_cast<T *>(ptr)->OnDetach(em, id);
        };
    }

    TEBridgeRegisterComponent(className, sizeof(T), !m_CurrentOwnerPlugin.IsEmpty());
    return true;
}

inline void ComponentRegistry::TickComponents(EntityManager &em, float dt, bool isEditor) const
{
    for (const auto &pair : m_Components)
    {
        const ComponentMetadata &meta = pair.second;
        const ComponentTickFn &fn = isEditor ? meta.OnEditorTick : meta.OnTick;
        if (!fn || meta.ID == NullComponentID)
            continue;

        ComponentMask mask;
        mask.Set(meta.ID);
        TEArray<Archetype *> archs = em.GetArchetypesMatching(mask);
        for (size_t a = 0; a < archs.Num(); ++a)
        {
            Archetype *arch = archs[a];
            if (!arch)
                continue;
            const size_t chunkCount = arch->GetChunkCount();
            for (size_t c = 0; c < chunkCount; ++c)
            {
                const ArchetypeChunk &chunk = arch->GetChunk(c);
                const EntityID *entities = chunk.GetEntityArray();
                for (uint32 e = 0; e < chunk.Count; ++e)
                {
                    EntityID id = entities[e];
                    void *comp = em.GetComponentRaw(id, meta.ID);
                    if (comp)
                        fn(&em, id, comp, dt);
                }
            }
        }
    }
}
