#include "PreRequisites.h"
#include "ViewModelAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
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

static TEString SerializeVMFieldSpecLine(size_t idx, const TEPropertySpec &spec)
{
    TEString out = "FieldSpec: " + TEString::FromInt(static_cast<int>(idx));
    if (!spec.DisplayName.IsEmpty())
        out += "\tdn=" + spec.DisplayName;
    if (!spec.Tooltip.IsEmpty())
        out += "\ttt=" + spec.Tooltip;
    if (!spec.Category.IsEmpty())
        out += "\tcat=" + spec.Category;
    if (spec.Editability == TEPropertyEditability::ReadOnly)
        out += "\tro=1";
    if (spec.Persistence != TEPropertyPersistence::Default)
        out += "\tpers=" + TEString::FromInt(static_cast<int>(spec.Persistence));
    if (spec.RepType != TEPropertyRepType::None)
        out += "\trt=" + TEString::FromInt(static_cast<int>(spec.RepType));
    if (spec.RepMethod != TEPropertyRepMethod::Everyone)
        out += "\trm=" + TEString::FromInt(static_cast<int>(spec.RepMethod));
    if (spec.InitialOnly)
        out += "\tinit=1";
    if (spec.Reliability == TENetReliability::Unreliable)
        out += "\tunrel=1";
    if (!spec.OnRepFunc.IsEmpty())
        out += "\tonrep=" + spec.OnRepFunc;
    if (!spec.EditCondition.IsEmpty())
        out += "\tcond=" + spec.EditCondition;
    if (spec.EditConditionHides)
        out += "\thides=1";
    out += "\n";
    return out;
}

static void ParseVMFieldSpecLine(const TEString &payload, TEArray<ViewModelFieldDef> &fields)
{
    TEArray<TEString> parts = payload.Split("\t");
    if (parts.Num() < 2)
        return;
    int idx = parts[0].ToInt();
    if (idx < 0 || static_cast<size_t>(idx) >= fields.Num())
        return;
    TEPropertySpec &spec = fields[static_cast<size_t>(idx)].EnsureSpec();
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
            spec.Persistence = static_cast<TEPropertyPersistence>(kv.Mid(5).ToInt());
        else if (kv.StartsWith("rt="))
            spec.RepType = static_cast<TEPropertyRepType>(kv.Mid(3).ToInt());
        else if (kv.StartsWith("rm="))
            spec.RepMethod = static_cast<TEPropertyRepMethod>(kv.Mid(3).ToInt());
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
    fields[static_cast<size_t>(idx)].TrimSpecIfDefault();
}

bool ViewModelAsset::LoadFromFile(ViewModelAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    outAsset.Name = path.GetStem();
    outAsset.Fields.Clear();

    return TEFileSystem::ForEachLine(path,
                                     [&outAsset](const TEString &line)
                                     {
                                         TEString trimmed = line.Trim();
                                         if (trimmed.IsEmpty() || trimmed.StartsWith("#"))
                                             return true;

                                         if (trimmed.StartsWith("Name: "))
                                         {
                                             outAsset.Name = trimmed.Mid(6).Trim();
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
                                                 outAsset.Fields.Add(f);
                                             }
                                         }
                                         else if (trimmed.StartsWith("FieldSpec: "))
                                         {
                                             ParseVMFieldSpecLine(trimmed.Mid(11), outAsset.Fields);
                                         }
                                         return true;
                                     });
}

bool ViewModelAsset::SaveToFile(const ViewModelAsset &asset, const TEString &path)
{
    TEString out = "ViewModelAsset: " + asset.Name + "\n";
    out += "Name: " + asset.Name + "\n";
    for (size_t i = 0; i < asset.Fields.Num(); ++i)
    {
        const auto &f = asset.Fields[i];
        out += "Field: " + f.Name + "|" + f.Value.GetTypeName() + "|" + f.Value.ToString();
        if (!f.ComputedExpr.IsEmpty())
            out += "|" + f.ComputedExpr;
        out += "\n";
        if (f.RareSpec && !f.RareSpec->IsDefault())
            out += SerializeVMFieldSpecLine(i, *f.RareSpec);
    }
    return TEFileSystem::WriteAllText(path, out);
}

TERef<TEViewModel> ViewModelAsset::CreateRuntimeViewModel() const
{
    auto vm = CreateRef<TEViewModel>();
    for (size_t i = 0; i < Fields.Num(); ++i)
    {
        vm->SetFieldValue(Fields[i].Name, VMDataValueToScriptValue(Fields[i].Value), false);
    }
    return vm;
}

TERef<TEViewModel> ViewModelAsset::CreateFromPath(const TEString &assetPath)
{
    ViewModelAsset asset;
    if (!LoadFromFile(asset, assetPath))
        return nullptr;
    return asset.CreateRuntimeViewModel();
}

static AssetTypeDescriptor MakeViewModelAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "ViewModelAsset";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<ViewModelAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/DataAssetIcon.png";
    desc.DefaultHoverDescription = "TimeEngine Reusable MVVM ViewModel Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<ViewModelAsset>(h);
        if (!data)
            data = w.AddData<ViewModelAsset>(h);
        return data && ViewModelAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<ViewModelAsset>(h);
        return data && ViewModelAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<ViewModelAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<ViewModelAsset>(dst);
        if (!dstData)
            dstData = w.AddData<ViewModelAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<ViewModelAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewViewModel" : name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        ViewModelAsset asset(path.GetStem());
        ViewModelFieldDef f;
        f.Name = "Value";
        f.Value.Type = EDataPropertyType::Float;
        f.Value.FloatVal = 1.0f;
        asset.Fields.Add(f);
        ViewModelAsset::SaveToFile(asset, path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(ViewModelAsset, MakeViewModelAssetDescriptor())
