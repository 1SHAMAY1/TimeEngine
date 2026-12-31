#include "PreRequisites.h"
#include "Material.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "MaterialLibrary.hpp"
#include "MaterialSerializer.hpp"
#include "ShaderLibrary.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Utils/TEFileSystem.hpp"

Material::Material() : m_Shader(nullptr), m_BaseColor(TEColor::White()) { RebuildSortKey(); }

Material::Material(const TERef<Shader> &shader) : m_Shader(shader), m_BaseColor(TEColor::White()) { RebuildSortKey(); }

Material::~Material() {}

static TERef<Material> s_DefaultMaterial = nullptr;

TERef<Material> Material::GetDefault()
{
    if (!s_DefaultMaterial)
    {
        s_DefaultMaterial = CreateRef<Material>(ShaderLibrary::CreateColorShader());
        s_DefaultMaterial->SetName("Default Material");
    }
    return s_DefaultMaterial;
}

void Material::ClearDefault() { s_DefaultMaterial.Reset(); }

void Material::SetColor(const TEColor &color)
{
    m_BaseColor = color;
    MarkAllDirty();
}

void Material::SetShader(const TERef<Shader> &shader)
{
    m_Shader = shader;
    RebuildSortKey();
    MarkAllDirty();
}

void Material::SetDomain(EMaterialDomain domain)
{
    m_Domain = domain;
    RebuildSortKey();
}

void Material::SetRenderState(const MaterialRenderState &state)
{
    m_RenderState = state;
    RebuildSortKey();
}

void Material::SetHandle(AssetHandle handle)
{
    m_Handle = handle;
    RebuildSortKey();
}

void Material::RebuildSortKey()
{
    uint64 domainBits = static_cast<uint64>(m_Domain) & 0xFFull;
    uint64 blendBits = static_cast<uint64>(m_RenderState.BlendMode) & 0xFFull;
    uint64 shaderBits = (reinterpret_cast<uint64>(m_Shader.get()) >> 4) & 0xFFFFull;
    uint64 idBits = static_cast<uint64>(m_Handle) & 0xFFFFFFFFull;
    m_SortKey = (domainBits << 56) | (blendBits << 48) | (shaderBits << 32) | idBits;
}

MaterialParamEntry &Material::FindOrAddParam(const TEString &name, EMaterialParamType type, size_t *outIndex)
{
    uint32 h = MaterialParamEntry::ComputeHash(name);
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        if (m_Params[i].NameHash == h && m_Params[i].Name == name)
        {
            m_Params[i].Type = type;
            if (outIndex)
                *outIndex = i;
            return m_Params[i];
        }
    }
    MaterialParamEntry entry;
    entry.Name = name;
    entry.NameHash = h;
    entry.Type = type;
    m_Params.Add(entry);
    size_t idx = m_Params.Num() - 1;
    if (outIndex)
        *outIndex = idx;
    return m_Params[idx];
}

const MaterialParamEntry *Material::FindParam(const TEString &name) const
{
    uint32 h = MaterialParamEntry::ComputeHash(name);
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        if (m_Params[i].NameHash == h && m_Params[i].Name == name)
            return &m_Params[i];
    }
    return nullptr;
}

void Material::SetFloat(const TEString &name, float32 value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Float, &idx).FloatVal = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetInt(const TEString &name, int32 value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Int, &idx).IntVal = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetBool(const TEString &name, bool value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Bool, &idx).BoolVal = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetVec2(const TEString &name, const TEVector2 &value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Vec2, &idx).Vec2Val = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetVec3(const TEString &name, const TEVector &value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Vec3, &idx).Vec3Val = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetVec4(const TEString &name, const TEVector4 &value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Vec4, &idx).Vec4Val = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetColorParam(const TEString &name, const TEColor &value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Color, &idx).ColorVal = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetMat4(const TEString &name, const TEMatrix4 &value)
{
    size_t idx = 0;
    FindOrAddParam(name, EMaterialParamType::Mat4, &idx).Mat4Val = value;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

void Material::SetTexture(const TEString &name, const TEString &texturePath, int32 slot)
{
    size_t idx = 0;
    auto &p = FindOrAddParam(name, EMaterialParamType::Texture, &idx);
    p.TexturePath = texturePath;
    p.TextureSlot = slot;
    p.CachedTexture.Reset();
    p.CachedTextureEpoch = 0;
    m_DirtyMask |= (idx < 64 ? (1ull << idx) : ~0ull);
}

float32 Material::GetFloat(const TEString &name, float32 fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Float) ? p->FloatVal : fallback;
}

int32 Material::GetInt(const TEString &name, int32 fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Int) ? p->IntVal : fallback;
}

bool Material::GetBool(const TEString &name, bool fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Bool) ? p->BoolVal : fallback;
}

TEVector2 Material::GetVec2(const TEString &name, const TEVector2 &fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Vec2) ? p->Vec2Val : fallback;
}

TEColor Material::GetColorParam(const TEString &name, const TEColor &fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Color) ? p->ColorVal : fallback;
}

TEString Material::GetTexturePath(const TEString &name) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Texture) ? p->TexturePath : "";
}

bool Material::HasParam(const TEString &name) const { return FindParam(name) != nullptr; }

void Material::ClearParams()
{
    m_Params.Empty();
    MarkAllDirty();
}

void Material::AddModule(const TEString &moduleNameOrPath)
{
    if (moduleNameOrPath.IsEmpty())
        return;
    for (size_t i = 0; i < m_ModulePaths.Num(); ++i)
    {
        if (m_ModulePaths[i] == moduleNameOrPath)
            return;
    }
    m_ModulePaths.Add(moduleNameOrPath);
    auto mod = MaterialModuleRegistry::GetModule(moduleNameOrPath);
    if (mod)
    {
        TEArray<MaterialParamEntry> defaults;
        mod->DeclareDefaultParams(defaults);
        for (size_t i = 0; i < defaults.Num(); ++i)
        {
            if (!HasParam(defaults[i].Name))
                m_Params.Add(defaults[i]);
        }
    }
    MarkAllDirty();
}

void Material::AddEmptyModuleSlot()
{
    m_ModulePaths.Add("");
    MarkAllDirty();
}

void Material::SetModulePath(size_t index, const TEString &moduleNameOrPath)
{
    if (index < m_ModulePaths.Num())
    {
        m_ModulePaths[index] = moduleNameOrPath;
        MarkAllDirty();
    }
}

void Material::RemoveModule(size_t index)
{
    if (index < m_ModulePaths.Num())
    {
        m_ModulePaths.RemoveAt(index);
        MarkAllDirty();
    }
}

void Material::RegisterModuleScript(const TEString &moduleName, const TERef<TScriptInstance> &script)
{
    if (!moduleName.IsEmpty() && script)
        m_ModuleScriptMap[moduleName] = script;
}

void Material::ClearModuleScripts()
{
    m_ModuleScriptMap.Clear();
}

bool Material::ReadyModule(const TEString &moduleName)
{
    if (moduleName.IsEmpty())
        return false;

    auto *found = m_ModuleScriptMap.Find(moduleName);
    if (!found || !(*found))
    {
        // Lazy-compile from attached m_ModulePaths by stem or full path match
        for (size_t i = 0; i < m_ModulePaths.Num(); ++i)
        {
            const TEString &mp = m_ModulePaths[i];
            if (mp.IsEmpty())
                continue;
            if (mp == moduleName || mp.GetStem() == moduleName)
            {
                if (TEFileSystem::Exists(mp))
                {
                    TEString text = TEFileSystem::ReadAllText(mp);
                    int64 tsPos = text.Find("---TSCRIPT---");
                    if (tsPos != -1)
                    {
                        TEString src = text.Substr(static_cast<size_t>(tsPos + 13));
                        int64 varPos = src.Find("---VARIABLES---");
                        if (varPos != -1)
                            src = src.Left(static_cast<size_t>(varPos));
                        src = src.Trim();
                        TScriptAsset asset(src);
                        if (asset.ASTValid)
                        {
                            auto inst = CreateRef<TScriptInstance>();
                            inst->LoadFromAsset(asset);
                            inst->BindObject(this, "Material");
                            m_ModuleScriptMap[moduleName] = inst;
                            found = m_ModuleScriptMap.Find(moduleName);
                        }
                    }
                }
                break;
            }
        }
    }

    if (!found || !(*found))
        return false;

    auto &inst = *found;
    inst->SetPropertyValue("time", TScriptValue(static_cast<double>(m_LiveTime)));
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        if (m_Params[i].Type == EMaterialParamType::Float)
            inst->SetPropertyValue(m_Params[i].Name, TScriptValue(static_cast<double>(m_Params[i].FloatVal)));
    }
    inst->DispatchReady();
    return true;
}

bool Material::UpdateModule(const TEString &moduleName, float32 dt)
{
    if (moduleName.IsEmpty())
        return false;

    auto *found = m_ModuleScriptMap.Find(moduleName);
    if (!found || !(*found))
    {
        if (!ReadyModule(moduleName))
            return false;
        found = m_ModuleScriptMap.Find(moduleName);
        if (!found || !(*found))
            return false;
    }

    auto &inst = *found;
    inst->SetPropertyValue("time", TScriptValue(static_cast<double>(m_LiveTime)));
    inst->DispatchUpdate(dt);

    // Merge module output values back into Material's live parameters
    static const char *s_SyncParams[] = {"live_intensity", "DissolveAmount", "EdgeWidth",
                                         "EmissiveStrength", "WaveSpeed", "RippleSpeed", "WindSpeed"};
    for (size_t i = 0; i < 7; ++i)
    {
        TScriptValue v = inst->GetPropertyValue(s_SyncParams[i]);
        if (v.type == EScriptValueType::Number)
            SetFloat(s_SyncParams[i], static_cast<float32>(v.numberVal));
    }
    return true;
}

void Material::BindCollection(const TEString &collectionPath)
{
    if (collectionPath.IsEmpty())
        return;
    for (size_t i = 0; i < m_CollectionPaths.Num(); ++i)
    {
        if (m_CollectionPaths[i] == collectionPath)
            return;
    }
    m_CollectionPaths.Add(collectionPath);
    MarkAllDirty();
}

void Material::AddEmptyCollectionSlot()
{
    m_CollectionPaths.Add("");
    MarkAllDirty();
}

void Material::SetCollectionPath(size_t index, const TEString &collectionPath)
{
    if (index < m_CollectionPaths.Num())
    {
        m_CollectionPaths[index] = collectionPath;
        MarkAllDirty();
    }
}

void Material::RemoveCollection(size_t index)
{
    if (index < m_CollectionPaths.Num())
    {
        m_CollectionPaths.RemoveAt(index);
        MarkAllDirty();
    }
}

void Material::ApplyUniforms(float32 timeSeconds)
{
    if (!m_Shader)
        return;

    ShaderLibrary::SetColor(m_Shader.get(), m_BaseColor);

    // 1. Apply bound MaterialParamCollections (O(1) shared globals)
    for (size_t i = 0; i < m_CollectionPaths.Num(); ++i)
    {
        auto col = MaterialLibrary::GetCollection(m_CollectionPaths[i]);
        if (col)
            col->ApplyToShader(m_Shader);
    }

    // 2. Apply flat local parameters (zero heap allocation)
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        const auto &p = m_Params[i];
        switch (p.Type)
        {
        case EMaterialParamType::Float:
            m_Shader->SetUniform1f(p.Name, p.FloatVal);
            break;
        case EMaterialParamType::Int:
            m_Shader->SetUniform1i(p.Name, p.IntVal);
            break;
        case EMaterialParamType::Bool:
            m_Shader->SetUniform1i(p.Name, p.BoolVal ? 1 : 0);
            break;
        case EMaterialParamType::Vec2:
            m_Shader->SetUniform2f(p.Name, p.Vec2Val);
            break;
        case EMaterialParamType::Vec3:
            m_Shader->SetUniform3f(p.Name, p.Vec3Val);
            break;
        case EMaterialParamType::Vec4:
            m_Shader->SetUniform4f(p.Name, p.Vec4Val);
            break;
        case EMaterialParamType::Color:
        {
            auto c = p.ColorVal.GetValue();
            m_Shader->SetUniform4f(p.Name, TEVector4(c.r, c.g, c.b, c.a));
            break;
        }
        case EMaterialParamType::Mat4:
            m_Shader->SetUniformMat4(p.Name, p.Mat4Val);
            break;
        case EMaterialParamType::Texture:
        {
            if (!p.TexturePath.IsEmpty())
            {
                const int32 slot = p.TextureSlot >= 0 ? p.TextureSlot : 0;
                const uint64 curEpoch = AssetManager::GetCacheEpoch();
                if (p.CachedTextureEpoch != curEpoch)
                {
                    AssetHandle h = AssetManager::LoadAsset(p.TexturePath);
                    p.CachedTexture = (h != 0) ? AssetManager::GetAsset<Texture>(h) : nullptr;
                    p.CachedTextureEpoch = curEpoch;
                }
                if (p.CachedTexture)
                {
                    p.CachedTexture->Bind(static_cast<uint32>(slot));
                    m_Shader->SetUniform1i(p.Name, slot);
                }
            }
            break;
        }
        default:
            break;
        }
    }

    // 3. Apply active MaterialModules (respecting quality tier for potato-PC safety)
    EMaterialQualityLevel activeQ = MaterialLibrary::GetEffectiveQualityLevel();
    for (size_t i = 0; i < m_ModulePaths.Num(); ++i)
    {
        auto mod = MaterialModuleRegistry::GetModule(m_ModulePaths[i]);
        if (mod && static_cast<uint8>(activeQ) >= static_cast<uint8>(mod->GetMinQuality()))
        {
            mod->Apply(*this, m_Shader, timeSeconds);
        }
    }

    m_DirtyMask = 0;
}

bool Material::LoadFromFile(const TEString &path)
{
    auto self = TERef<Material>(this, [](Material *) {});
    MaterialSerializer serializer(self);
    return serializer.Deserialize(path);
}

void Material::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "Mat_NewMaterial";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    auto newMaterial = CreateRef<Material>(nullptr);
    newMaterial->SetName(finalPath.GetStem());
    newMaterial->SetFloat("Roughness", 0.35f);
    newMaterial->SetFloat("Metallic", 0.0f);
    MaterialSerializer serializer(newMaterial);
    serializer.Serialize(finalPath);
}

static AssetTypeDescriptor MakeMaterialAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "Material";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<Material>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Core/MaterialIcon.png";
    desc.DefaultHoverDescription = "Core Material Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto mat = CreateRef<Material>();
        if (!mat->LoadFromFile(path))
            return false;
        mat->SetHandle(h);
        w.SetPayloadRef<Material>(h, mat);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto mat = w.GetPayloadRef<Material>(h);
        if (!mat)
            return false;
        MaterialSerializer serializer(mat);
        return serializer.Serialize(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcMat = w.GetPayloadRef<Material>(src);
        if (!srcMat)
            return false;
        auto copy = CreateRef<Material>(srcMat->GetShader());
        *copy = *srcMat;
        copy->SetHandle(dst);
        copy->MarkAllDirty();
        w.SetPayloadRef<Material>(dst, copy);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto mat = CreateRef<Material>(nullptr);
        mat->SetName(name.IsEmpty() ? "Unnamed Material" : name);
        mat->SetHandle(h);
        w.SetPayloadRef<Material>(h, mat);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        Material::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(Material, MakeMaterialAssetDescriptor())
