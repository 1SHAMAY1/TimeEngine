#include "PreRequisites.h"
#include "MaterialParamCollection.hpp"
#include "AssetManager.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "MaterialSerializer.hpp"
#include "Texture.hpp"
#include "Utils/TEFileSystem.hpp"

MaterialParamCollection::MaterialParamCollection() = default;

MaterialParamEntry &MaterialParamCollection::FindOrAddParam(const TEString &name, EMaterialParamType type)
{
    uint32 h = MaterialParamEntry::ComputeHash(name);
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        if (m_Params[i].NameHash == h && m_Params[i].Name == name)
        {
            m_Params[i].Type = type;
            return m_Params[i];
        }
    }
    MaterialParamEntry entry;
    entry.Name = name;
    entry.NameHash = h;
    entry.Type = type;
    m_Params.Add(entry);
    return m_Params[m_Params.Num() - 1];
}

const MaterialParamEntry *MaterialParamCollection::FindParam(const TEString &name) const
{
    uint32 h = MaterialParamEntry::ComputeHash(name);
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        if (m_Params[i].NameHash == h && m_Params[i].Name == name)
            return &m_Params[i];
    }
    return nullptr;
}

void MaterialParamCollection::SetFloat(const TEString &name, float32 value)
{
    FindOrAddParam(name, EMaterialParamType::Float).FloatVal = value;
    m_Version++;
}

void MaterialParamCollection::SetInt(const TEString &name, int32 value)
{
    FindOrAddParam(name, EMaterialParamType::Int).IntVal = value;
    m_Version++;
}

void MaterialParamCollection::SetBool(const TEString &name, bool value)
{
    FindOrAddParam(name, EMaterialParamType::Bool).BoolVal = value;
    m_Version++;
}

void MaterialParamCollection::SetVec2(const TEString &name, const TEVector2 &value)
{
    FindOrAddParam(name, EMaterialParamType::Vec2).Vec2Val = value;
    m_Version++;
}

void MaterialParamCollection::SetVec3(const TEString &name, const TEVector &value)
{
    FindOrAddParam(name, EMaterialParamType::Vec3).Vec3Val = value;
    m_Version++;
}

void MaterialParamCollection::SetVec4(const TEString &name, const TEVector4 &value)
{
    FindOrAddParam(name, EMaterialParamType::Vec4).Vec4Val = value;
    m_Version++;
}

void MaterialParamCollection::SetColor(const TEString &name, const TEColor &value)
{
    FindOrAddParam(name, EMaterialParamType::Color).ColorVal = value;
    m_Version++;
}

void MaterialParamCollection::SetMat4(const TEString &name, const TEMatrix4 &value)
{
    FindOrAddParam(name, EMaterialParamType::Mat4).Mat4Val = value;
    m_Version++;
}

void MaterialParamCollection::SetTexture(const TEString &name, const TEString &texturePath, int32 slot)
{
    MaterialParamEntry &entry = FindOrAddParam(name, EMaterialParamType::Texture);
    entry.TexturePath = texturePath;
    entry.TextureSlot = slot;
    m_Version++;
}

float32 MaterialParamCollection::GetFloat(const TEString &name, float32 fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Float) ? p->FloatVal : fallback;
}

int32 MaterialParamCollection::GetInt(const TEString &name, int32 fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Int) ? p->IntVal : fallback;
}

bool MaterialParamCollection::GetBool(const TEString &name, bool fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Bool) ? p->BoolVal : fallback;
}

TEVector2 MaterialParamCollection::GetVec2(const TEString &name, const TEVector2 &fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Vec2) ? p->Vec2Val : fallback;
}

TEVector MaterialParamCollection::GetVec3(const TEString &name, const TEVector &fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Vec3) ? p->Vec3Val : fallback;
}

TEVector4 MaterialParamCollection::GetVec4(const TEString &name, const TEVector4 &fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Vec4) ? p->Vec4Val : fallback;
}

TEColor MaterialParamCollection::GetColor(const TEString &name, const TEColor &fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Color) ? p->ColorVal : fallback;
}

TEMatrix4 MaterialParamCollection::GetMat4(const TEString &name, const TEMatrix4 &fallback) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Mat4) ? p->Mat4Val : fallback;
}

TEString MaterialParamCollection::GetTexturePath(const TEString &name) const
{
    const auto *p = FindParam(name);
    return (p && p->Type == EMaterialParamType::Texture) ? p->TexturePath : TEString("");
}

bool MaterialParamCollection::HasParam(const TEString &name) const { return FindParam(name) != nullptr; }

void MaterialParamCollection::ApplyToShader(const TERef<Shader> &shader) const
{
    if (!shader)
        return;

    int32 nextAutoTextureSlot = 0;
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        const auto &p = m_Params[i];
        switch (p.Type)
        {
        case EMaterialParamType::Float:
            shader->SetUniform1f(p.Name, p.FloatVal);
            break;
        case EMaterialParamType::Int:
            shader->SetUniform1i(p.Name, p.IntVal);
            break;
        case EMaterialParamType::Bool:
            shader->SetUniform1i(p.Name, p.BoolVal ? 1 : 0);
            break;
        case EMaterialParamType::Vec2:
            shader->SetUniform2f(p.Name, p.Vec2Val);
            break;
        case EMaterialParamType::Vec3:
            shader->SetUniform3f(p.Name, p.Vec3Val);
            break;
        case EMaterialParamType::Vec4:
            shader->SetUniform4f(p.Name, p.Vec4Val);
            break;
        case EMaterialParamType::Color:
        {
            auto c = p.ColorVal.GetValue();
            shader->SetUniform4f(p.Name, TEVector4(c.r, c.g, c.b, c.a));
            break;
        }
        case EMaterialParamType::Mat4:
            shader->SetUniformMat4(p.Name, p.Mat4Val);
            break;
        case EMaterialParamType::Texture:
        {
            if (!p.TexturePath.IsEmpty())
            {
                const int32 slot = (p.TextureSlot >= 0) ? p.TextureSlot : nextAutoTextureSlot++;
                const AssetHandle h = AssetManager::LoadAsset(p.TexturePath);
                const TERef<Texture> tex = (h != 0) ? AssetManager::GetAsset<Texture>(h) : nullptr;
                if (tex)
                {
                    tex->Bind(static_cast<uint32>(slot));
                    shader->SetUniform1i(p.Name, slot);
                }
            }
            break;
        }
        default:
            break;
        }
    }
}

bool MaterialParamCollection::LoadFromFile(const TEString &path)
{
    return MaterialSerializer::DeserializeCollection(path, *this);
}

void MaterialParamCollection::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "MPC_NewCollection";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    MaterialParamCollection col;
    col.SetName(finalPath.GetStem());
    col.SetFloat("GlobalIntensity", 1.0f);
    col.SetColor("GlobalTint", TEColor::White());
    MaterialSerializer::SerializeCollection(finalPath, col);
}

static AssetTypeDescriptor MakeMaterialParamCollectionAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "MaterialParamCollection";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<MaterialParamCollection>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Core/MaterialIcon.png";
    desc.DefaultHoverDescription = "Shared Material Parameter Collection (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto col = CreateRef<MaterialParamCollection>();
        if (!col->LoadFromFile(path))
            return false;
        w.SetPayloadRef<MaterialParamCollection>(h, col);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto col = w.GetPayloadRef<MaterialParamCollection>(h);
        return col && MaterialSerializer::SerializeCollection(path, *col);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcCol = w.GetPayloadRef<MaterialParamCollection>(src);
        if (!srcCol)
            return false;
        auto copy = CreateRef<MaterialParamCollection>();
        *copy = *srcCol;
        w.SetPayloadRef<MaterialParamCollection>(dst, copy);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto col = CreateRef<MaterialParamCollection>();
        col->SetName(name.IsEmpty() ? "NewParamCollection" : name);
        w.SetPayloadRef<MaterialParamCollection>(h, col);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        MaterialParamCollection::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(MaterialParamCollection, MakeMaterialParamCollectionAssetDescriptor())
