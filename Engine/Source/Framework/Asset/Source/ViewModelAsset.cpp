#include "PreRequisites.h"
#include "ViewModelAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "TEViewModel.hpp"
#include "Utils/TEFileSystem.hpp"

static TScriptValue VMDataValueToScriptValue(const DataPropertyValue &dv)
{
    switch (dv.Type)
    {
    case EDataPropertyType::Bool:
        return TScriptValue::Bool(dv.BoolVal);
    case EDataPropertyType::Int:
        return TScriptValue::Number(static_cast<double>(dv.IntVal));
    case EDataPropertyType::Float:
        return TScriptValue::Number(static_cast<double>(dv.FloatVal));
    case EDataPropertyType::Double:
        return TScriptValue::Number(dv.DoubleVal);
    case EDataPropertyType::Vector2:
        return TScriptValue::Vec2(dv.Vec2Val);
    case EDataPropertyType::Vector3:
        return TScriptValue::Vec3(dv.Vec3Val);
    case EDataPropertyType::Vector4:
        return TScriptValue::Vec4(dv.Vec4Val);
    case EDataPropertyType::Color:
        return TScriptValue::Vec4(dv.ColorVal.ToVector4());
    case EDataPropertyType::Enum:
        return TScriptValue::Number(static_cast<double>(dv.EnumVal));
    case EDataPropertyType::String:
        return TScriptValue::String(dv.Complex ? dv.Complex->StringVal : TEString(""));
    default:
        return TScriptValue::String(dv.ToString());
    }
}

ViewModelAsset::ViewModelAsset() {}

ViewModelAsset::ViewModelAsset(const TEString &name) : m_Name(name) {}

TERef<Asset> ViewModelAsset::Clone() const
{
    auto clone = CreateRef<ViewModelAsset>(m_Name);
    clone->m_Handle = m_Handle;
    clone->m_Fields = m_Fields;
    return clone;
}

bool ViewModelAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    m_Handle = AssetRegistry::RegisterPath(path);
    m_Name = path.GetStem();
    m_Fields.Clear();

    return TEFileSystem::ForEachLine(path,
                                     [this](const TEString &line)
                                     {
                                         TEString trimmed = line.Trim();
                                         if (trimmed.IsEmpty() || trimmed.StartsWith("#"))
                                             return true;

                                         if (trimmed.StartsWith("Name: "))
                                         {
                                             m_Name = trimmed.Mid(6).Trim();
                                             return true;
                                         }
                                         if (trimmed.StartsWith("Field: "))
                                         {
                                             TEArray<TEString> parts = trimmed.Mid(7).Split("|");
                                             if (parts.Num() >= 3)
                                             {
                                                 ViewModelFieldDef f;
                                                 f.Name = parts[0];
                                                 f.Value = DataPropertyValue::FromString(
                                                     DataPropertyValue::TypeFromTypeName(parts[1]), parts[2], parts[1]);
                                                 if (parts.Num() >= 4)
                                                     f.ComputedExpr = parts[3];
                                                 m_Fields.Add(f);
                                             }
                                         }
                                         return true;
                                     });
}

bool ViewModelAsset::SaveToFile(const TEString &path)
{
    TEString out = "# TimeEngine ViewModel Asset (.tevm)\n";
    out += "Name: " + m_Name + "\n";
    for (size_t i = 0; i < m_Fields.Num(); ++i)
    {
        const auto &f = m_Fields[i];
        out += "Field: " + f.Name + "|" + f.Value.GetTypeName() + "|" + f.Value.ToString();
        if (!f.ComputedExpr.IsEmpty())
            out += "|" + f.ComputedExpr;
        out += "\n";
    }
    return TEFileSystem::WriteAllText(path, out);
}

void ViewModelAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    m_Fields.Clear();
    ViewModelFieldDef f;
    f.Name = "Value";
    f.Value.Type = EDataPropertyType::Float;
    f.Value.FloatVal = 1.0f;
    m_Fields.Add(f);
    SaveToFile(path);
}

TERef<TEViewModel> ViewModelAsset::CreateRuntimeViewModel() const
{
    auto vm = CreateRef<TEViewModel>();
    for (size_t i = 0; i < m_Fields.Num(); ++i)
    {
        vm->SetFieldValue(m_Fields[i].Name, VMDataValueToScriptValue(m_Fields[i].Value), false);
    }
    return vm;
}

TERef<TEViewModel> ViewModelAsset::CreateFromPath(const TEString &assetPath)
{
    ViewModelAsset asset;
    if (!asset.LoadFromFile(assetPath))
        return nullptr;
    return asset.CreateRuntimeViewModel();
}

TE_REGISTER_ASSET(ViewModelAsset);
