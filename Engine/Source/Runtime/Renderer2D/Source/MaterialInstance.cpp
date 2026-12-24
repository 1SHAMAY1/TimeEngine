#include "PreRequisites.h"
#include "MaterialInstance.hpp"
#include "AssetManager.hpp"
#include "MaterialSerializer.hpp"
#include "ShaderLibrary.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(MaterialInstance)

MaterialInstance::MaterialInstance() = default;

MaterialInstance::MaterialInstance(const TERef<Material> &baseMaterial) : m_BaseMaterial(baseMaterial) {}

MaterialParamEntry &MaterialInstance::FindOrAddOverride(const TEString &name, EMaterialParamType type)
{
    uint32 h = MaterialParamEntry::ComputeHash(name);
    for (size_t i = 0; i < m_Overrides.Num(); ++i)
    {
        if (m_Overrides[i].NameHash == h && m_Overrides[i].Name == name)
        {
            m_Overrides[i].Type = type;
            return m_Overrides[i];
        }
    }
    MaterialParamEntry entry;
    entry.Name = name;
    entry.NameHash = h;
    entry.Type = type;
    m_Overrides.Add(entry);
    return m_Overrides[m_Overrides.Num() - 1];
}

const MaterialParamEntry *MaterialInstance::FindOverride(const TEString &name) const
{
    uint32 h = MaterialParamEntry::ComputeHash(name);
    for (size_t i = 0; i < m_Overrides.Num(); ++i)
    {
        if (m_Overrides[i].NameHash == h && m_Overrides[i].Name == name)
            return &m_Overrides[i];
    }
    return nullptr;
}

void MaterialInstance::SetColor(const TEColor &color)
{
    m_OverrideColor = color;
    m_HasOverrideColor = true;
}

const TEColor &MaterialInstance::GetColor() const
{
    if (m_HasOverrideColor)
        return m_OverrideColor;
    if (m_BaseMaterial)
        return m_BaseMaterial->GetColor();
    return m_OverrideColor;
}

void MaterialInstance::SetFloat(const TEString &name, float32 value)
{
    FindOrAddOverride(name, EMaterialParamType::Float).FloatVal = value;
}

void MaterialInstance::SetInt(const TEString &name, int32 value)
{
    FindOrAddOverride(name, EMaterialParamType::Int).IntVal = value;
}

void MaterialInstance::SetBool(const TEString &name, bool value)
{
    FindOrAddOverride(name, EMaterialParamType::Bool).BoolVal = value;
}

void MaterialInstance::SetVec2(const TEString &name, const TEVector2 &value)
{
    FindOrAddOverride(name, EMaterialParamType::Vec2).Vec2Val = value;
}

void MaterialInstance::SetVec3(const TEString &name, const TEVector &value)
{
    FindOrAddOverride(name, EMaterialParamType::Vec3).Vec3Val = value;
}

void MaterialInstance::SetVec4(const TEString &name, const TEVector4 &value)
{
    FindOrAddOverride(name, EMaterialParamType::Vec4).Vec4Val = value;
}

void MaterialInstance::SetColorParam(const TEString &name, const TEColor &value)
{
    FindOrAddOverride(name, EMaterialParamType::Color).ColorVal = value;
}

void MaterialInstance::SetTexture(const TEString &name, const TEString &texturePath, int32 slot)
{
    auto &p = FindOrAddOverride(name, EMaterialParamType::Texture);
    p.TexturePath = texturePath;
    p.TextureSlot = slot;
}

float32 MaterialInstance::GetFloat(const TEString &name, float32 fallback) const
{
    if (const auto *p = FindOverride(name))
        return p->Type == EMaterialParamType::Float ? p->FloatVal : fallback;
    if (m_BaseMaterial)
        return m_BaseMaterial->GetFloat(name, fallback);
    return fallback;
}

TEColor MaterialInstance::GetColorParam(const TEString &name, const TEColor &fallback) const
{
    if (const auto *p = FindOverride(name))
        return p->Type == EMaterialParamType::Color ? p->ColorVal : fallback;
    if (m_BaseMaterial)
        return m_BaseMaterial->GetColorParam(name, fallback);
    return fallback;
}

bool MaterialInstance::HasOverride(const TEString &name) const { return FindOverride(name) != nullptr; }

void MaterialInstance::ResetParam(const TEString &name)
{
    uint32 h = MaterialParamEntry::ComputeHash(name);
    for (size_t i = 0; i < m_Overrides.Num(); ++i)
    {
        if (m_Overrides[i].NameHash == h && m_Overrides[i].Name == name)
        {
            m_Overrides.RemoveAt(i);
            return;
        }
    }
}

void MaterialInstance::ResetAll()
{
    m_Overrides.Empty();
    m_HasOverrideColor = false;
}

void MaterialInstance::ApplyUniforms(float32 timeSeconds)
{
    if (!m_BaseMaterial)
        return;

    // 1. Apply parent material defaults
    m_BaseMaterial->ApplyUniforms(timeSeconds);

    auto shader = m_BaseMaterial->GetShader();
    if (!shader)
        return;

    // 2. Overlay instance color if overridden
    if (m_HasOverrideColor)
        ShaderLibrary::SetColor(shader.get(), m_OverrideColor);

    // 3. Overlay flat instance parameter overrides (zero heap alloc)
    for (size_t i = 0; i < m_Overrides.Num(); ++i)
    {
        const auto &p = m_Overrides[i];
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
        default:
            break;
        }
    }
}

TERef<Asset> MaterialInstance::Clone() const
{
    auto copy = CreateRef<MaterialInstance>(m_BaseMaterial);
    copy->m_Name = m_Name;
    copy->m_ParentPath = m_ParentPath;
    copy->m_OverrideColor = m_OverrideColor;
    copy->m_HasOverrideColor = m_HasOverrideColor;
    copy->m_Overrides = m_Overrides;
    return copy;
}

bool MaterialInstance::LoadFromFile(const TEString &path)
{
    return MaterialSerializer::DeserializeInstance(path, *this);
}

void MaterialInstance::OnContentBrowserCreate(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "MI_NewInstance";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    MaterialInstance inst;
    inst.SetName(finalPath.GetStem());
    inst.SetParentPath("Resources/Assets/Materials/Mat_Sprite_Default.teasset");
    MaterialSerializer::SerializeInstance(finalPath, inst);
}
