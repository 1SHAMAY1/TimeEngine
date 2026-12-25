#include "PreRequisites.h"
#include "Core.h"
#include "Reflection/TEReflection.hpp"

static thread_local int32 s_PluginRegistrationDepth = 0;
static thread_local TEString s_CurrentRegistrationOwner;

bool TEClass::IsChildOf(const TEString &parentClassName) const
{
    if (parentClassName.IsEmpty())
        return false;
    if (m_ParentName == parentClassName)
        return true;
    return TEReflectionRegistry::Get().IsTypeAssignableTo(m_Name, parentClassName);
}

TEReflectionRegistry &TEReflectionRegistry::Get()
{
    static TEReflectionRegistry s_Instance;
    return s_Instance;
}

void TEReflectionRegistry::SetRegistrationOwnerIsPlugin(bool isPlugin)
{
    if (isPlugin)
    {
        ++s_PluginRegistrationDepth;
    }
    else if (s_PluginRegistrationDepth > 0)
    {
        --s_PluginRegistrationDepth;
    }
}

bool TEReflectionRegistry::IsRegistrationOwnerPlugin() const { return s_PluginRegistrationDepth > 0; }

void TEReflectionRegistry::SetRegistrationOwner(const TEString &ownerName)
{
    s_CurrentRegistrationOwner = ownerName;
}

const TEString &TEReflectionRegistry::GetRegistrationOwner() const
{
    return s_CurrentRegistrationOwner;
}

TETypeId TEReflectionRegistry::InternTypeIdLocked(const TEString &typeName)
{
    if (m_Descriptors.Num() == 0)
    {
        TETypeDescriptor invalid;
        invalid.TypeId = TE_INVALID_TYPE_ID;
        invalid.Name = "";
        invalid.IsAssignableVariable = false;
        m_Descriptors.Add(invalid);
    }

    if (const TETypeId *existing = m_NameToTypeId.Find(typeName))
        return *existing;

    TETypeId newId = TE_INVALID_TYPE_ID;
    if (!m_FreeTypeIds.IsEmpty())
    {
        newId = m_FreeTypeIds[m_FreeTypeIds.Num() - 1];
        m_FreeTypeIds.RemoveAt(m_FreeTypeIds.Num() - 1);
        m_Descriptors[newId] = TETypeDescriptor{};
    }
    else
    {
        newId = static_cast<TETypeId>(m_Descriptors.Num());
        m_Descriptors.Add(TETypeDescriptor{});
    }

    TETypeDescriptor &desc = m_Descriptors[newId];
    desc.TypeId = newId;
    desc.Name = typeName;
    desc.DisplayName = typeName;
    desc.IsAssignableVariable = false;
    m_NameToTypeId[typeName] = newId;
    return newId;
}

TEFuncId TEReflectionRegistry::AllocFuncIdLocked()
{
    if (m_Functions.Num() == 0)
    {
        m_Functions.Add(TEFunctionDesc{});
    }
    if (!m_FreeFuncIds.IsEmpty())
    {
        TEFuncId reused = m_FreeFuncIds[m_FreeFuncIds.Num() - 1];
        m_FreeFuncIds.RemoveAt(m_FreeFuncIds.Num() - 1);
        m_Functions[reused] = TEFunctionDesc{};
        return reused;
    }
    TEFuncId id = static_cast<TEFuncId>(m_Functions.Num());
    m_Functions.Add(TEFunctionDesc{});
    return id;
}

TETypeId TEReflectionRegistry::InternTypeId(const TEString &typeName)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return InternTypeIdLocked(typeName);
}

TETypeId TEReflectionRegistry::FindTypeId(const TEString &typeName) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TETypeId *existing = m_NameToTypeId.Find(typeName))
        return *existing;
    return TE_INVALID_TYPE_ID;
}

const TEString &TEReflectionRegistry::GetTypeName(TETypeId typeId) const
{
    static const TEString s_Empty = "";
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId > 0 && typeId < m_Descriptors.Num())
        return m_Descriptors[typeId].Name;
    return s_Empty;
}

void TEReflectionRegistry::RebuildDescriptorAncestorsLocked(TETypeId typeId)
{
    if (typeId == TE_INVALID_TYPE_ID || typeId >= m_Descriptors.Num())
        return;

    TETypeDescriptor &desc = m_Descriptors[typeId];
    desc.AncestorIds.Clear();

    TETypeId current = desc.ParentTypeId;
    uint32_t guard = 0;
    while (current != TE_INVALID_TYPE_ID && current < m_Descriptors.Num() && guard < 64)
    {
        desc.AncestorIds.Add(current);
        current = m_Descriptors[current].ParentTypeId;
        ++guard;
    }
}

void TEReflectionRegistry::RebuildAllAncestorsLocked()
{
    for (size_t i = 1; i < m_Descriptors.Num(); ++i)
    {
        RebuildDescriptorAncestorsLocked(static_cast<TETypeId>(i));
    }
}

void TEReflectionRegistry::UpsertDescriptorLocked(const TETypeDescriptor &desc, const TEString &parentName)
{
    TETypeId id = InternTypeIdLocked(desc.Name);
    TETypeDescriptor &slot = m_Descriptors[id];
    slot = desc;
    slot.TypeId = id;
    slot.ParentTypeId = parentName.IsEmpty() ? TE_INVALID_TYPE_ID : InternTypeIdLocked(parentName);
    RebuildAllAncestorsLocked();
}

void TEReflectionRegistry::RemoveDescriptorLocked(const TEString &name)
{
    if (const TETypeId *idPtr = m_NameToTypeId.Find(name))
    {
        TETypeId id = *idPtr;
        m_NameToTypeId.Remove(name);
        if (id > 0 && id < m_Descriptors.Num())
        {
            m_Descriptors[id] = TETypeDescriptor{};
            if (id < m_NetSerializers.Num())
                m_NetSerializers[id] = TENetTypeSerializer{};
            m_FreeTypeIds.Add(id);
        }
    }
}

void TEReflectionRegistry::RegisterPrimitives()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_PrimitivesRegistered)
        return;

    const char *kPrimitives[] = {"Int",    "Int64",   "UInt",    "UInt64",  "Float", "Double", "Bool",
                                 "String", "Vector2", "Vector3", "Vector4", "Color", "Entity"};
    const size_t count = sizeof(kPrimitives) / sizeof(kPrimitives[0]);
    for (size_t i = 0; i < count; ++i)
    {
        TETypeDescriptor desc;
        desc.Name = kPrimitives[i];
        desc.DisplayName = kPrimitives[i];
        desc.Category = "Primitives";
        desc.Kind = TETypeKind::Primitive;
        desc.Source = TETypeSource::Native;
        desc.IsAssignableVariable = true;
        UpsertDescriptorLocked(desc, "");
    }
    m_PrimitivesRegistered = true;
    ++m_Generation;
}

void TEReflectionRegistry::RegisterType(const TEClass &cls)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEClass copy = cls;
    TETypeId id = InternTypeIdLocked(copy.GetName());
    copy.SetTypeId(id);

    if (IsRegistrationOwnerPlugin() && copy.GetSource() == TETypeSource::Native)
    {
        copy.SetSource(TETypeSource::Plugin);
        m_PluginOwnedClasses.Add(copy.GetName());
    }
    if (!s_CurrentRegistrationOwner.IsEmpty())
        m_ClassOwners[copy.GetName()] = s_CurrentRegistrationOwner;

    m_Classes[copy.GetName()] = copy;

    TETypeDescriptor desc;
    desc.Name = copy.GetName();
    desc.DisplayName = copy.GetName();
    desc.Category = "Classes";
    desc.Kind = TETypeKind::Class;
    desc.Source = copy.GetSource();
    desc.SourceAssetPath = copy.GetSourceAssetPath();
    desc.IsAssignableVariable = true;
    UpsertDescriptorLocked(desc, copy.GetParentName());
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterClass(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_Classes.Remove(name))
    {
        RemoveDescriptorLocked(name);
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::RegisterStruct(const TEStruct &st)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEStruct copy = st;
    TETypeId id = InternTypeIdLocked(copy.Name);
    copy.TypeId = id;

    if (IsRegistrationOwnerPlugin() && copy.Source == TETypeSource::Native)
    {
        copy.Source = TETypeSource::Plugin;
        m_PluginOwnedStructs.Add(copy.Name);
    }
    if (!s_CurrentRegistrationOwner.IsEmpty())
        m_StructOwners[copy.Name] = s_CurrentRegistrationOwner;

    m_Structs[copy.Name] = copy;

    TETypeDescriptor desc;
    desc.Name = copy.Name;
    desc.DisplayName = copy.Name;
    desc.Category = "Structs";
    desc.Kind = TETypeKind::Struct;
    desc.Source = copy.Source;
    desc.SourceAssetPath = copy.SourceAssetPath;
    desc.IsAssignableVariable = true;
    UpsertDescriptorLocked(desc, copy.ParentName);
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterStruct(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_Structs.Remove(name))
    {
        RemoveDescriptorLocked(name);
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::RegisterEnum(const TEReflectedEnum &en)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEReflectedEnum copy = en;
    TETypeId id = InternTypeIdLocked(copy.Name);
    copy.TypeId = id;

    if (IsRegistrationOwnerPlugin() && copy.Source == TETypeSource::Native)
    {
        copy.Source = TETypeSource::Plugin;
        m_PluginOwnedEnums.Add(copy.Name);
    }
    if (!s_CurrentRegistrationOwner.IsEmpty())
        m_EnumOwners[copy.Name] = s_CurrentRegistrationOwner;

    m_Enums[copy.Name] = copy;

    TETypeDescriptor desc;
    desc.Name = copy.Name;
    desc.DisplayName = copy.Name;
    desc.Category = "Enums";
    desc.Kind = TETypeKind::Enum;
    desc.Source = copy.Source;
    desc.SourceAssetPath = copy.SourceAssetPath;
    desc.IsAssignableVariable = true;
    desc.IsBitmask = copy.IsBitmask;
    UpsertDescriptorLocked(desc, "");
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterEnum(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_Enums.Remove(name))
    {
        RemoveDescriptorLocked(name);
        ++m_Generation;
    }
}

void TEReflectionRegistry::RegisterAssetType(const TEString &typeName, const TEArray<TEString> &extensions,
                                             const TEString &iconPath, const TEString &parentType, TETypeSource source,
                                             const TEString &sourceAssetPath)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEAssetTypeInfo info;
    auto *existing = m_AssetTypes.Find(typeName);
    if (existing)
    {
        info = *existing;
    }
    else
    {
        info.TypeId = InternTypeIdLocked(typeName);
        info.TypeName = typeName;
        info.ParentType = parentType;
        info.IconPath = iconPath;
        info.Source = IsRegistrationOwnerPlugin() && source == TETypeSource::Native ? TETypeSource::Plugin : source;
        info.SourceAssetPath = sourceAssetPath;
    }

    if (info.ParentType.IsEmpty() && !parentType.IsEmpty())
        info.ParentType = parentType;
    if (info.IconPath.IsEmpty() && !iconPath.IsEmpty())
        info.IconPath = iconPath;
    if (info.SourceAssetPath.IsEmpty() && !sourceAssetPath.IsEmpty())
        info.SourceAssetPath = sourceAssetPath;

    // Merge extensions without wiping previously registered aliases
    for (size_t i = 0; i < extensions.Num(); ++i)
    {
        const TEString &ext = extensions[i];
        if (ext.IsEmpty())
            continue;
        bool exists = false;
        for (size_t j = 0; j < info.Extensions.Num(); ++j)
        {
            if (info.Extensions[j].Equals(ext, ESearchCase::IgnoreCase))
            {
                exists = true;
                break;
            }
        }
        if (!exists)
            info.Extensions.Add(ext);
    }

    if (info.Source == TETypeSource::Plugin && !m_PluginOwnedAssetTypes.Contains(typeName))
        m_PluginOwnedAssetTypes.Add(typeName);
    if (!s_CurrentRegistrationOwner.IsEmpty())
        m_AssetTypeOwners[typeName] = s_CurrentRegistrationOwner;

    m_AssetTypes[typeName] = info;

    TETypeDescriptor desc;
    desc.Name = typeName;
    desc.DisplayName = typeName;
    desc.Category = "Assets";
    desc.Kind = TETypeKind::Asset;
    desc.Source = info.Source;
    desc.SourceAssetPath = info.SourceAssetPath;
    desc.AssetExtension = info.Extensions.Num() > 0 ? info.Extensions[0] : "";
    desc.IsAssignableVariable = true;
    UpsertDescriptorLocked(desc, info.ParentType);
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterAssetType(const TEString &typeName)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_AssetTypes.Remove(typeName))
    {
        RemoveDescriptorLocked(typeName);
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::UnregisterTypesBySourcePath(const TEString &assetPath)
{
    if (assetPath.IsEmpty())
        return;

    TELockGuard<TEMutex> lock(m_Mutex);
    bool changed = false;

    TEArray<TEString> removeClasses;
    for (const auto &kv : m_Classes)
    {
        if (kv.second.GetSourceAssetPath() == assetPath)
            removeClasses.Add(kv.first);
    }
    for (const auto &name : removeClasses)
    {
        m_Classes.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> removeStructs;
    for (const auto &kv : m_Structs)
    {
        if (kv.second.SourceAssetPath == assetPath)
            removeStructs.Add(kv.first);
    }
    for (const auto &name : removeStructs)
    {
        m_Structs.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> removeEnums;
    for (const auto &kv : m_Enums)
    {
        if (kv.second.SourceAssetPath == assetPath)
            removeEnums.Add(kv.first);
    }
    for (const auto &name : removeEnums)
    {
        m_Enums.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> removeAssets;
    for (const auto &kv : m_AssetTypes)
    {
        if (kv.second.SourceAssetPath == assetPath)
            removeAssets.Add(kv.first);
    }
    for (const auto &name : removeAssets)
    {
        m_AssetTypes.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    if (changed)
    {
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

const TEClass *TEReflectionRegistry::FindClass(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Classes.Find(name);
}

TEClass *TEReflectionRegistry::FindClassMutable(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Classes.Find(name);
}

const TEStruct *TEReflectionRegistry::FindStruct(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Structs.Find(name);
}

const TEReflectedEnum *TEReflectionRegistry::FindEnum(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Enums.Find(name);
}

const TEAssetTypeInfo *TEReflectionRegistry::FindAssetType(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_AssetTypes.Find(name);
}

const TETypeDescriptor *TEReflectionRegistry::FindDescriptor(TETypeId typeId) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId > 0 && typeId < m_Descriptors.Num() && m_Descriptors[typeId].TypeId != TE_INVALID_TYPE_ID)
        return &m_Descriptors[typeId];
    return nullptr;
}

const TETypeDescriptor *TEReflectionRegistry::FindDescriptor(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TETypeId *id = m_NameToTypeId.Find(name))
    {
        if (*id > 0 && *id < m_Descriptors.Num())
            return &m_Descriptors[*id];
    }
    return nullptr;
}

TEArray<TETypeDescriptor> TEReflectionRegistry::GetAssignableTypes(uint32_t filterFlags) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<TETypeDescriptor> result;
    for (size_t i = 1; i < m_Descriptors.Num(); ++i)
    {
        const TETypeDescriptor &desc = m_Descriptors[i];
        if (desc.TypeId != TE_INVALID_TYPE_ID && desc.IsAssignableVariable && desc.MatchesFilter(filterFlags))
        {
            result.Add(desc);
        }
    }
    return result;
}

TEArray<TEString> TEReflectionRegistry::GetExtensionsForAssetType(const TEString &typeName) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<TEString> result;
    TESet<TEString> seen;

    auto addExts = [&](const TEArray<TEString> &exts)
    {
        for (size_t i = 0; i < exts.Num(); ++i)
        {
            TEString e = exts[i];
            if (!e.IsEmpty() && !seen.Contains(e))
            {
                seen.Add(e);
                result.Add(e);
            }
        }
    };

    const TETypeId *baseIdPtr = m_NameToTypeId.Find(typeName);
    bool matchAllAssets = typeName.IsEmpty() || typeName == "Asset" || typeName == "Any";

    for (const auto &kv : m_AssetTypes)
    {
        const TEAssetTypeInfo &info = kv.second;
        if (matchAllAssets || info.TypeName == typeName)
        {
            addExts(info.Extensions);
            continue;
        }
        if (baseIdPtr && info.TypeId > 0 && info.TypeId < m_Descriptors.Num())
        {
            const TETypeDescriptor &desc = m_Descriptors[info.TypeId];
            for (size_t a = 0; a < desc.AncestorIds.Num(); ++a)
            {
                if (desc.AncestorIds[a] == *baseIdPtr)
                {
                    addExts(info.Extensions);
                    break;
                }
            }
        }
    }
    return result;
}

bool TEReflectionRegistry::IsTypeAssignableTo(TETypeId derivedType, TETypeId baseType) const
{
    if (derivedType == TE_INVALID_TYPE_ID || baseType == TE_INVALID_TYPE_ID)
        return false;
    if (derivedType == baseType)
        return true;

    TELockGuard<TEMutex> lock(m_Mutex);
    if (derivedType >= m_Descriptors.Num())
        return false;

    const TETypeDescriptor &desc = m_Descriptors[derivedType];
    for (size_t i = 0; i < desc.AncestorIds.Num(); ++i)
    {
        if (desc.AncestorIds[i] == baseType)
            return true;
    }
    return false;
}

bool TEReflectionRegistry::IsTypeAssignableTo(const TEString &derivedType, const TEString &baseType) const
{
    if (derivedType == baseType)
        return !derivedType.IsEmpty();

    TELockGuard<TEMutex> lock(m_Mutex);
    const TETypeId *dId = m_NameToTypeId.Find(derivedType);
    const TETypeId *bId = m_NameToTypeId.Find(baseType);
    if (!dId || !bId || *dId >= m_Descriptors.Num())
        return false;

    const TETypeDescriptor &desc = m_Descriptors[*dId];
    for (size_t i = 0; i < desc.AncestorIds.Num(); ++i)
    {
        if (desc.AncestorIds[i] == *bId)
            return true;
    }
    return false;
}

void TEReflectionRegistry::RegisterNetSerializer(TETypeId typeId, TENetTypeSerializer serializer)
{
    if (typeId == TE_INVALID_TYPE_ID)
        return;
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId >= m_NetSerializers.Num())
        m_NetSerializers.Resize(typeId + 1);
    m_NetSerializers[typeId] = TEMove(serializer);
}

const TENetTypeSerializer *TEReflectionRegistry::FindNetSerializer(TETypeId typeId) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId > 0 && typeId < m_NetSerializers.Num() &&
        (m_NetSerializers[typeId].SerializeFn || m_NetSerializers[typeId].DeserializeFn))
    {
        return &m_NetSerializers[typeId];
    }
    return nullptr;
}

TEFuncId TEReflectionRegistry::RegisterFunctionDesc(const TEFunctionDesc &desc)
{
    if (desc.Name.IsEmpty())
        return TE_INVALID_FUNC_ID;

    TELockGuard<TEMutex> lock(m_Mutex);
    TEFuncId id = TE_INVALID_FUNC_ID;
    if (const TEFuncId *existing = m_NameToFuncId.Find(desc.Name))
    {
        id = *existing;
    }
    else
    {
        id = AllocFuncIdLocked();
        m_NameToFuncId[desc.Name] = id;
    }

    TEFunctionDesc copy = desc;
    copy.FuncId = id;
    if (copy.DisplayName.IsEmpty())
        copy.DisplayName = copy.Name;
    m_Functions[id] = copy;

    if (copy.OwnerTypeId != TE_INVALID_TYPE_ID && copy.OwnerTypeId < m_Descriptors.Num())
    {
        const TEString &ownerName = m_Descriptors[copy.OwnerTypeId].Name;
        if (TEClass *cls = m_Classes.Find(ownerName))
        {
            bool replaced = false;
            auto &methods = const_cast<TEArray<TEFunctionDesc> &>(cls->GetMethods());
            for (size_t i = 0; i < methods.Num(); ++i)
            {
                if (methods[i].Name == copy.Name)
                {
                    methods[i] = copy;
                    replaced = true;
                    break;
                }
            }
            if (!replaced)
                cls->AddMethod(copy);
        }
    }

    if (IsRegistrationOwnerPlugin())
        m_PluginOwnedFunctions.Add(copy.Name);
    if (!s_CurrentRegistrationOwner.IsEmpty())
        m_FunctionOwners[copy.Name] = s_CurrentRegistrationOwner;
    ++m_Generation;
    return id;
}

void TEReflectionRegistry::RegisterFunction(const TEString &name, TEFunctionThunk fn, uint32_t flags)
{
    TEFunctionDesc desc;
    desc.Name = name;
    desc.DisplayName = name;
    desc.Flags = flags;
    desc.Thunk = TEMove(fn);
    RegisterFunctionDesc(desc);
}

void TEReflectionRegistry::UnregisterFunction(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TEFuncId *idPtr = m_NameToFuncId.Find(name))
    {
        TEFuncId id = *idPtr;
        m_NameToFuncId.Remove(name);
        if (id > 0 && id < m_Functions.Num())
        {
            m_Functions[id] = TEFunctionDesc{};
            m_FreeFuncIds.Add(id);
        }
        ++m_Generation;
    }
}

const TEFunctionDesc *TEReflectionRegistry::FindFunction(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TEFuncId *idPtr = m_NameToFuncId.Find(name))
    {
        if (*idPtr > 0 && *idPtr < m_Functions.Num())
            return &m_Functions[*idPtr];
    }
    return nullptr;
}

const TEFunctionDesc *TEReflectionRegistry::FindFunctionById(TEFuncId funcId) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (funcId > 0 && funcId < m_Functions.Num() && m_Functions[funcId].FuncId != TE_INVALID_FUNC_ID)
        return &m_Functions[funcId];
    return nullptr;
}

TEFuncId TEReflectionRegistry::FindFuncId(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TEFuncId *idPtr = m_NameToFuncId.Find(name))
        return *idPtr;
    return TE_INVALID_FUNC_ID;
}

TScriptValue TEReflectionRegistry::CallUnifiedFunction(const TEString &name, TESpan<const TScriptValue> args) const
{
    const TEFunctionDesc *fn = FindFunction(name);
    return fn ? fn->Call(args) : TScriptValue::Nil();
}

TScriptValue TEReflectionRegistry::CallFunctionById(TEFuncId funcId, void *instance,
                                                    TESpan<const TScriptValue> args) const
{
    const TEFunctionDesc *fn = FindFunctionById(funcId);
    return fn ? fn->CallOn(instance, args) : TScriptValue::Nil();
}

void TEReflectionRegistry::Clear()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_Classes.Clear();
    m_Structs.Clear();
    m_Enums.Clear();
    m_AssetTypes.Clear();
    m_Functions.Clear();
    m_NameToFuncId.Clear();
    m_FreeFuncIds.Clear();
    m_NetSerializers.Clear();
    m_PluginOwnedClasses.Clear();
    m_PluginOwnedStructs.Clear();
    m_PluginOwnedEnums.Clear();
    m_PluginOwnedAssetTypes.Clear();
    m_PluginOwnedFunctions.Clear();
    m_ClassOwners.Clear();
    m_StructOwners.Clear();
    m_EnumOwners.Clear();
    m_AssetTypeOwners.Clear();
    m_FunctionOwners.Clear();
    m_NameToTypeId.Clear();
    m_Descriptors.Clear();
    m_FreeTypeIds.Clear();
    m_PrimitivesRegistered = false;
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterByOwner(const TEString &ownerName)
{
    if (ownerName.IsEmpty())
        return;

    TELockGuard<TEMutex> lock(m_Mutex);
    bool changed = false;

    TEArray<TEString> remClasses;
    for (const auto &kv : m_ClassOwners)
    {
        if (kv.second == ownerName)
            remClasses.Add(kv.first);
    }
    for (const auto &name : remClasses)
    {
        m_Classes.Remove(name);
        m_ClassOwners.Remove(name);
        m_PluginOwnedClasses.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remStructs;
    for (const auto &kv : m_StructOwners)
    {
        if (kv.second == ownerName)
            remStructs.Add(kv.first);
    }
    for (const auto &name : remStructs)
    {
        m_Structs.Remove(name);
        m_StructOwners.Remove(name);
        m_PluginOwnedStructs.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remEnums;
    for (const auto &kv : m_EnumOwners)
    {
        if (kv.second == ownerName)
            remEnums.Add(kv.first);
    }
    for (const auto &name : remEnums)
    {
        m_Enums.Remove(name);
        m_EnumOwners.Remove(name);
        m_PluginOwnedEnums.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remAssets;
    for (const auto &kv : m_AssetTypeOwners)
    {
        if (kv.second == ownerName)
            remAssets.Add(kv.first);
    }
    for (const auto &name : remAssets)
    {
        m_AssetTypes.Remove(name);
        m_AssetTypeOwners.Remove(name);
        m_PluginOwnedAssetTypes.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remFuncs;
    for (const auto &kv : m_FunctionOwners)
    {
        if (kv.second == ownerName)
            remFuncs.Add(kv.first);
    }
    for (const auto &fnName : remFuncs)
    {
        if (const TEFuncId *idPtr = m_NameToFuncId.Find(fnName))
        {
            TEFuncId id = *idPtr;
            m_NameToFuncId.Remove(fnName);
            if (id > 0 && id < m_Functions.Num())
            {
                m_Functions[id] = TEFunctionDesc{};
                m_FreeFuncIds.Add(id);
            }
        }
        m_FunctionOwners.Remove(fnName);
        m_PluginOwnedFunctions.Remove(fnName);
        changed = true;
    }

    if (changed)
    {
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::ClearPluginRegistrations()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    for (const auto &clsName : m_PluginOwnedClasses)
    {
        m_Classes.Remove(clsName);
        RemoveDescriptorLocked(clsName);
    }
    for (const auto &stName : m_PluginOwnedStructs)
    {
        m_Structs.Remove(stName);
        RemoveDescriptorLocked(stName);
    }
    for (const auto &enName : m_PluginOwnedEnums)
    {
        m_Enums.Remove(enName);
        RemoveDescriptorLocked(enName);
    }
    for (const auto &atName : m_PluginOwnedAssetTypes)
    {
        m_AssetTypes.Remove(atName);
        RemoveDescriptorLocked(atName);
    }
    for (const auto &fnName : m_PluginOwnedFunctions)
    {
        if (const TEFuncId *idPtr = m_NameToFuncId.Find(fnName))
        {
            TEFuncId id = *idPtr;
            m_NameToFuncId.Remove(fnName);
            if (id > 0 && id < m_Functions.Num())
            {
                m_Functions[id] = TEFunctionDesc{};
                m_FreeFuncIds.Add(id);
            }
        }
    }
    m_PluginOwnedClasses.Clear();
    m_PluginOwnedStructs.Clear();
    m_PluginOwnedEnums.Clear();
    m_PluginOwnedAssetTypes.Clear();
    m_PluginOwnedFunctions.Clear();
    RebuildAllAncestorsLocked();
    ++m_Generation;
}
