#include "PreRequisites.h"
#include "MaterialSerializer.hpp"
#include "AssetRegistry.hpp"
#include "DataAsset.hpp"
#include "Log.h"
#include "MaterialLibrary.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
TEString DomainToString(EMaterialDomain d)
{
    switch (d)
    {
    case EMaterialDomain::Surface3D:
        return "Surface3D";
    case EMaterialDomain::UI:
        return "UI";
    case EMaterialDomain::PostProcess:
        return "PostProcess";
    case EMaterialDomain::Particle:
        return "Particle";
    default:
        return "Surface2D";
    }
}

EMaterialDomain StringToDomain(const TEString &s)
{
    if (s == "Surface3D")
        return EMaterialDomain::Surface3D;
    if (s == "UI")
        return EMaterialDomain::UI;
    if (s == "PostProcess")
        return EMaterialDomain::PostProcess;
    if (s == "Particle")
        return EMaterialDomain::Particle;
    return EMaterialDomain::Surface2D;
}

TEString EvalModeToString(EMaterialEvalMode m)
{
    switch (m)
    {
    case EMaterialEvalMode::GPU:
        return "GPU";
    case EMaterialEvalMode::CPU:
        return "CPU";
    case EMaterialEvalMode::Hybrid:
        return "Hybrid";
    default:
        return "Auto";
    }
}

EMaterialEvalMode StringToEvalMode(const TEString &s)
{
    if (s == "GPU")
        return EMaterialEvalMode::GPU;
    if (s == "CPU")
        return EMaterialEvalMode::CPU;
    if (s == "Hybrid")
        return EMaterialEvalMode::Hybrid;
    return EMaterialEvalMode::Auto;
}

TEString BlendModeToString(EMaterialBlendMode b)
{
    switch (b)
    {
    case EMaterialBlendMode::Opaque:
        return "Opaque";
    case EMaterialBlendMode::Additive:
        return "Additive";
    case EMaterialBlendMode::Multiply:
        return "Multiply";
    case EMaterialBlendMode::PremultipliedAlpha:
        return "PremultipliedAlpha";
    default:
        return "AlphaBlend";
    }
}

EMaterialBlendMode StringToBlendMode(const TEString &s)
{
    if (s == "Opaque")
        return EMaterialBlendMode::Opaque;
    if (s == "Additive")
        return EMaterialBlendMode::Additive;
    if (s == "Multiply")
        return EMaterialBlendMode::Multiply;
    if (s == "PremultipliedAlpha")
        return EMaterialBlendMode::PremultipliedAlpha;
    return EMaterialBlendMode::AlphaBlend;
}

TEString CullModeToString(EMaterialCullMode c)
{
    switch (c)
    {
    case EMaterialCullMode::Back:
        return "Back";
    case EMaterialCullMode::Front:
        return "Front";
    default:
        return "None";
    }
}

EMaterialCullMode StringToCullMode(const TEString &s)
{
    if (s == "Back")
        return EMaterialCullMode::Back;
    if (s == "Front")
        return EMaterialCullMode::Front;
    return EMaterialCullMode::None;
}

TEString ColorToString(const TEColor &color)
{
    auto c = color.GetValue();
    return TEString::FromFloat(c.r) + " " + TEString::FromFloat(c.g) + " " + TEString::FromFloat(c.b) + " " +
           TEString::FromFloat(c.a);
}

TEColor StringToColor(const TEString &s)
{
    TEArray<TEString> parts = s.Split(' ');
    float32 r = parts.Num() > 0 ? parts[0].ToFloat() : 1.0f;
    float32 g = parts.Num() > 1 ? parts[1].ToFloat() : 1.0f;
    float32 b = parts.Num() > 2 ? parts[2].ToFloat() : 1.0f;
    float32 a = parts.Num() > 3 ? parts[3].ToFloat() : 1.0f;
    return TEColor(r, g, b, a);
}
TEString Mat4ToString(const TEMatrix4 &mat)
{
    TEString out;
    for (int col = 0; col < 4; ++col)
    {
        if (col > 0)
            out += " ";
        out += TEString::FromFloat(mat[col].x) + " " + TEString::FromFloat(mat[col].y) + " " +
               TEString::FromFloat(mat[col].z) + " " + TEString::FromFloat(mat[col].w);
    }
    return out;
}

TEMatrix4 StringToMat4(const TEString &s)
{
    TEMatrix4 mat(1.0f);
    TEArray<TEString> parts = s.Split(' ');
    if (parts.Num() < 16)
        return mat;
    for (int col = 0; col < 4; ++col)
    {
        const size_t base = static_cast<size_t>(col) * 4u;
        mat[col].x = parts[base + 0].ToFloat();
        mat[col].y = parts[base + 1].ToFloat();
        mat[col].z = parts[base + 2].ToFloat();
        mat[col].w = parts[base + 3].ToFloat();
    }
    return mat;
}
} // namespace

MaterialSerializer::MaterialSerializer(const TERef<Material> &material) : m_Material(material) {}

TEString MaterialSerializer::FormatParamLine(const MaterialParamEntry &p)
{
    TEString line = "Param: " + p.Name + "|" + MaterialParamEntry::TypeToString(p.Type) + "|";
    switch (p.Type)
    {
    case EMaterialParamType::Float:
        line += TEString::FromFloat(p.FloatVal);
        break;
    case EMaterialParamType::Int:
        line += TEString::FromInt(p.IntVal);
        break;
    case EMaterialParamType::Bool:
        line += p.BoolVal ? "true" : "false";
        break;
    case EMaterialParamType::Vec2:
        line += TEString::FromFloat(p.Vec2Val.x) + " " + TEString::FromFloat(p.Vec2Val.y);
        break;
    case EMaterialParamType::Vec3:
        line += TEString::FromFloat(p.Vec3Val.x) + " " + TEString::FromFloat(p.Vec3Val.y) + " " +
                TEString::FromFloat(p.Vec3Val.z);
        break;
    case EMaterialParamType::Vec4:
        line += TEString::FromFloat(p.Vec4Val.x) + " " + TEString::FromFloat(p.Vec4Val.y) + " " +
                TEString::FromFloat(p.Vec4Val.z) + " " + TEString::FromFloat(p.Vec4Val.w);
        break;
    case EMaterialParamType::Color:
        line += ColorToString(p.ColorVal);
        break;
    case EMaterialParamType::Mat4:
        line += Mat4ToString(p.Mat4Val);
        break;
    case EMaterialParamType::Texture:
        line += p.TexturePath + "|" + TEString::FromInt(p.TextureSlot);
        break;
    default:
        line += "0";
        break;
    }
    return line;
}

bool MaterialSerializer::ParseParamLine(const TEString &line, MaterialParamEntry &outParam)
{
    TEString body = line.StartsWith("Param: ") ? line.Substr(7) : line;
    TEArray<TEString> parts = body.Split('|');
    if (parts.Num() < 3)
        return false;

    outParam.Name = parts[0].Trim();
    outParam.NameHash = MaterialParamEntry::ComputeHash(outParam.Name);
    outParam.Type = MaterialParamEntry::StringToType(parts[1].Trim());
    TEString val = parts[2].Trim();

    switch (outParam.Type)
    {
    case EMaterialParamType::Float:
        outParam.FloatVal = val.ToFloat();
        break;
    case EMaterialParamType::Int:
        outParam.IntVal = static_cast<int32>(val.ToInt64());
        break;
    case EMaterialParamType::Bool:
        outParam.BoolVal = (val == "true" || val == "1");
        break;
    case EMaterialParamType::Vec2:
    {
        auto v = val.Split(' ');
        outParam.Vec2Val.x = v.Num() > 0 ? v[0].ToFloat() : 0.0f;
        outParam.Vec2Val.y = v.Num() > 1 ? v[1].ToFloat() : 0.0f;
        break;
    }
    case EMaterialParamType::Vec3:
    {
        auto v = val.Split(' ');
        outParam.Vec3Val.x = v.Num() > 0 ? v[0].ToFloat() : 0.0f;
        outParam.Vec3Val.y = v.Num() > 1 ? v[1].ToFloat() : 0.0f;
        outParam.Vec3Val.z = v.Num() > 2 ? v[2].ToFloat() : 0.0f;
        break;
    }
    case EMaterialParamType::Vec4:
    {
        auto v = val.Split(' ');
        outParam.Vec4Val.x = v.Num() > 0 ? v[0].ToFloat() : 0.0f;
        outParam.Vec4Val.y = v.Num() > 1 ? v[1].ToFloat() : 0.0f;
        outParam.Vec4Val.z = v.Num() > 2 ? v[2].ToFloat() : 0.0f;
        outParam.Vec4Val.w = v.Num() > 3 ? v[3].ToFloat() : 1.0f;
        break;
    }
    case EMaterialParamType::Color:
        outParam.ColorVal = StringToColor(val);
        break;
    case EMaterialParamType::Mat4:
        outParam.Mat4Val = StringToMat4(val);
        break;
    case EMaterialParamType::Texture:
        outParam.TexturePath = val;
        outParam.TextureSlot = parts.Num() > 3 ? static_cast<int32>(parts[3].ToInt64()) : 0;
        break;
    default:
        break;
    }
    return true;
}

bool MaterialSerializer::Serialize(const TEString &filepath)
{
    if (!m_Material)
        return false;

    TEString content;
    content += "Material: " + m_Material->GetName() + "\n";
    content += "Domain: " + DomainToString(m_Material->GetDomain()) + "\n";
    content += "EvalMode: " + EvalModeToString(m_Material->GetEvalMode()) + "\n";
    if (!m_Material->GetShaderPath().IsEmpty())
        content += "Shader: " + m_Material->GetShaderPath() + "\n";

    const auto &rs = m_Material->GetRenderState();
    content += "BlendMode: " + BlendModeToString(rs.BlendMode) + "\n";
    content += "CullMode: " + CullModeToString(rs.CullMode) + "\n";
    content += "DepthTest: " + TEString(rs.DepthTest ? "true" : "false") + "\n";
    content += "DepthWrite: " + TEString(rs.DepthWrite ? "true" : "false") + "\n";
    content += "BaseColor: " + ColorToString(m_Material->GetColor()) + "\n";

    for (const auto &mod : m_Material->GetModulePaths())
        content += "Module: " + mod + "\n";
    for (const auto &col : m_Material->GetCollectionPaths())
        content += "Collection: " + col + "\n";
    for (const auto &p : m_Material->GetParams())
        content += FormatParamLine(p) + "\n";

    if (m_Material->HasActiveScript())
    {
        content += "---TSCRIPT---\n";
        content += m_Material->GetTScriptSource();
        if (!m_Material->GetTScriptSource().EndsWith("\n"))
            content += "\n";
    }

    return TEFileSystem::WriteAllText(filepath, content);
}

bool MaterialSerializer::Deserialize(const TEString &filepath)
{
    if (!m_Material || !TEFileSystem::Exists(filepath))
        return false;

    m_Material->ClearParams();
    bool inScript = false;
    TEString scriptBuf;

    TEFileSystem::ForEachLine(filepath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  if (inScript)
                                  {
                                      scriptBuf += rawLine + "\n";
                                      return true;
                                  }
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty())
                                      return true;
                                  if (line == "---TSCRIPT---")
                                  {
                                      inScript = true;
                                      return true;
                                  }

                                  if (line.StartsWith("Material: "))
                                      m_Material->SetName(line.Substr(10).Trim());
                                  else if (line.StartsWith("Domain: "))
                                      m_Material->SetDomain(StringToDomain(line.Substr(8).Trim()));
                                  else if (line.StartsWith("EvalMode: "))
                                      m_Material->SetEvalMode(StringToEvalMode(line.Substr(10).Trim()));
                                  else if (line.StartsWith("Shader: "))
                                      m_Material->SetShaderPath(line.Substr(8).Trim());
                                  else if (line.StartsWith("BlendMode: "))
                                      m_Material->GetRenderState().BlendMode =
                                          StringToBlendMode(line.Substr(11).Trim());
                                  else if (line.StartsWith("CullMode: "))
                                      m_Material->GetRenderState().CullMode = StringToCullMode(line.Substr(10).Trim());
                                  else if (line.StartsWith("DepthTest: "))
                                      m_Material->GetRenderState().DepthTest = (line.Substr(11).Trim() == "true");
                                  else if (line.StartsWith("DepthWrite: "))
                                      m_Material->GetRenderState().DepthWrite = (line.Substr(12).Trim() == "true");
                                  else if (line.StartsWith("BaseColor: "))
                                      m_Material->SetColor(StringToColor(line.Substr(11).Trim()));
                                  else if (line.StartsWith("Module: "))
                                      m_Material->AddModule(line.Substr(8).Trim());
                                  else if (line.StartsWith("Collection: "))
                                      m_Material->BindCollection(line.Substr(12).Trim());
                                  else if (line.StartsWith("Param: "))
                                  {
                                      MaterialParamEntry p;
                                      if (ParseParamLine(line, p))
                                          m_Material->GetParams().Add(p);
                                  }
                                  return true;
                              });

    m_Material->SetTScriptSource(scriptBuf);
    m_Material->MarkAllDirty();
    return true;
}

bool MaterialSerializer::SerializeInstance(const TEString &filepath, const MaterialInstance &instance)
{
    TEString content;
    content += "MaterialInstance: " + instance.GetName() + "\n";
    if (!instance.GetParentPath().IsEmpty())
        content += "Parent: " + instance.GetParentPath() + "\n";
    content += "BaseColor: " + ColorToString(instance.GetColor()) + "\n";
    for (const auto &p : instance.GetOverrides())
        content += FormatParamLine(p) + "\n";
    return TEFileSystem::WriteAllText(filepath, content);
}

bool MaterialSerializer::DeserializeInstance(const TEString &filepath, MaterialInstance &outInstance)
{
    if (!TEFileSystem::Exists(filepath))
        return false;

    outInstance.ResetAll();
    TEFileSystem::ForEachLine(filepath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty())
                                      return true;
                                  if (line.StartsWith("MaterialInstance: "))
                                      outInstance.SetName(line.Substr(18).Trim());
                                  else if (line.StartsWith("Parent: "))
                                  {
                                      TEString parentPath = line.Substr(8).Trim();
                                      outInstance.SetParentPath(parentPath);
                                      auto parent = MaterialLibrary::Get(parentPath);
                                      if (parent)
                                          outInstance.SetBaseMaterial(parent);
                                  }
                                  else if (line.StartsWith("BaseColor: "))
                                      outInstance.SetColor(StringToColor(line.Substr(11).Trim()));
                                  else if (line.StartsWith("Param: "))
                                  {
                                      MaterialParamEntry p;
                                      if (ParseParamLine(line, p))
                                          outInstance.GetOverrides().Add(p);
                                  }
                                  return true;
                              });
    return true;
}

bool MaterialSerializer::SerializeCollection(const TEString &filepath, const MaterialParamCollection &collection)
{
    DataAsset dataAsset(collection.GetName(), "MaterialParamCollection");
    for (const auto &p : collection.GetParams())
    {
        switch (p.Type)
        {
        case EMaterialParamType::Float:
            dataAsset.SetFloat(p.Name, p.FloatVal);
            break;
        case EMaterialParamType::Int:
            dataAsset.SetInt(p.Name, p.IntVal);
            break;
        case EMaterialParamType::Bool:
            dataAsset.SetBool(p.Name, p.BoolVal);
            break;
        case EMaterialParamType::Vec2:
            dataAsset.SetVector2(p.Name, p.Vec2Val);
            break;
        case EMaterialParamType::Vec3:
        {
            DataPropertyValue v;
            v.Type = EDataPropertyType::Vector3;
            v.Vec3Val = p.Vec3Val;
            dataAsset.SetProperty(p.Name, v);
            break;
        }
        case EMaterialParamType::Vec4:
            dataAsset.SetVector4(p.Name, p.Vec4Val);
            break;
        case EMaterialParamType::Color:
            dataAsset.SetColor(p.Name, p.ColorVal);
            break;
        case EMaterialParamType::Mat4:
        {
            DataPropertyValue v;
            v.Type = EDataPropertyType::String;
            v.SetTypeName("TEMatrix4");
            v.SetStringVal(Mat4ToString(p.Mat4Val));
            dataAsset.SetProperty(p.Name, v);
            break;
        }
        case EMaterialParamType::Texture:
        {
            DataPropertyValue v;
            v.Type = EDataPropertyType::AssetHandle;
            v.SetTypeName("Texture2D");
            v.HandleVal = p.TexturePath.IsEmpty() ? 0 : AssetRegistry::RegisterPath(p.TexturePath);
            dataAsset.SetProperty(p.Name, v);
            break;
        }
        }
    }
    return dataAsset.SaveToFile(filepath);
}

bool MaterialSerializer::DeserializeCollection(const TEString &filepath, MaterialParamCollection &outCollection)
{
    DataAsset dataAsset;
    if (!dataAsset.LoadFromFile(filepath))
        return false;

    outCollection.ClearParams();
    outCollection.SetName(dataAsset.GetName());

    for (const auto &[key, val] : dataAsset.GetAllProperties())
    {
        const TEString typeName = val.GetTypeName();
        if (typeName.Equals("TEMatrix4", ESearchCase::IgnoreCase))
        {
            outCollection.SetMat4(key, StringToMat4(val.GetStringVal()));
            continue;
        }

        switch (val.Type)
        {
        case EDataPropertyType::Float:
            outCollection.SetFloat(key, val.FloatVal);
            break;
        case EDataPropertyType::Double:
            outCollection.SetFloat(key, static_cast<float32>(val.DoubleVal));
            break;
        case EDataPropertyType::Int:
            outCollection.SetInt(key, val.IntVal);
            break;
        case EDataPropertyType::Int64:
            outCollection.SetInt(key, static_cast<int32>(val.Int64Val));
            break;
        case EDataPropertyType::Bool:
            outCollection.SetBool(key, val.BoolVal);
            break;
        case EDataPropertyType::Vector2:
            outCollection.SetVec2(key, val.Vec2Val);
            break;
        case EDataPropertyType::Vector3:
            outCollection.SetVec3(key, val.Vec3Val);
            break;
        case EDataPropertyType::Vector4:
            outCollection.SetVec4(key, val.Vec4Val);
            break;
        case EDataPropertyType::Color:
            outCollection.SetColor(key, val.ColorVal);
            break;
        case EDataPropertyType::AssetHandle:
        {
            const TEString texPath = (val.HandleVal != 0) ? AssetRegistry::GetPath(val.HandleVal) : TEString("");
            outCollection.SetTexture(key, texPath);
            break;
        }
        default:
            break;
        }
    }
    return true;
}

bool MaterialSerializer::SerializeModule(const TEString &filepath, const MaterialModuleAsset &moduleAsset)
{
    TEString content;
    content += "MaterialModule: " + moduleAsset.GetName() + "\n";
    content += "Category: " + moduleAsset.GetCategory() + "\n";
    for (const auto &v : moduleAsset.GetVariables())
        content += FormatParamLine(v) + "\n";
    if (!moduleAsset.GetTScriptSource().IsEmpty())
    {
        content += "---TSCRIPT---\n";
        content += moduleAsset.GetTScriptSource();
        if (!moduleAsset.GetTScriptSource().EndsWith("\n"))
            content += "\n";
    }
    return TEFileSystem::WriteAllText(filepath, content);
}

bool MaterialSerializer::DeserializeModule(const TEString &filepath, MaterialModuleAsset &outModule)
{
    if (!TEFileSystem::Exists(filepath))
        return false;

    outModule.GetVariables().Empty();
    bool inScript = false;
    TEString scriptBuf;

    TEFileSystem::ForEachLine(filepath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  if (inScript)
                                  {
                                      scriptBuf += rawLine + "\n";
                                      return true;
                                  }
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty())
                                      return true;
                                  if (line == "---TSCRIPT---")
                                  {
                                      inScript = true;
                                      return true;
                                  }
                                  if (line.StartsWith("MaterialModule: "))
                                      outModule.SetName(line.Substr(16).Trim());
                                  else if (line.StartsWith("Category: "))
                                      outModule.SetCategory(line.Substr(10).Trim());
                                  else if (line.StartsWith("Param: "))
                                  {
                                      MaterialParamEntry p;
                                      if (ParseParamLine(line, p))
                                          outModule.GetVariables().Add(p);
                                  }
                                  return true;
                              });
    outModule.SetTScriptSource(scriptBuf);
    return true;
}
