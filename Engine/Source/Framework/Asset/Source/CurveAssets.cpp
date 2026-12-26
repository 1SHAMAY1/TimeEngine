#include "PreRequisites.h"
#include "CurveFloatAsset.hpp"
#include "CurveVectorAsset.hpp"
#include "CurveColorAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"

static AssetTypeDescriptor MakeCurveFloatAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "CurveFloat";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<CurveFloatAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/CurveFloatIcon.png";
    desc.DefaultHoverDescription = "Standalone 1D Float Curve Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<CurveFloatAsset>(h);
        if (!data)
            data = w.AddData<CurveFloatAsset>(h);
        return data && CurveFloatAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<CurveFloatAsset>(h);
        return data && CurveFloatAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<CurveFloatAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<CurveFloatAsset>(dst);
        if (!dstData)
            dstData = w.AddData<CurveFloatAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<CurveFloatAsset>(h);
        if (!data)
            return false;
        data->CurveData.Name = name.IsEmpty() ? "CurveFloat" : name;
        data->CurveData.Curve.AddKey(0.0f, 0.0f, ECurveInterpMode::CubicBezier, 0.0f, 1.5f);
        data->CurveData.Curve.AddKey(0.5f, 0.75f, ECurveInterpMode::CubicBezier, 0.5f, 0.5f);
        data->CurveData.Curve.AddKey(1.0f, 1.0f, ECurveInterpMode::CubicBezier, 0.0f, 0.0f);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeCurveVectorAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "CurveVector";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<CurveVectorAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/CurveVectorIcon.png";
    desc.DefaultHoverDescription = "Standalone 3D Vector Curve Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<CurveVectorAsset>(h);
        if (!data)
            data = w.AddData<CurveVectorAsset>(h);
        return data && CurveVectorAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<CurveVectorAsset>(h);
        return data && CurveVectorAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<CurveVectorAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<CurveVectorAsset>(dst);
        if (!dstData)
            dstData = w.AddData<CurveVectorAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<CurveVectorAsset>(h);
        if (!data)
            return false;
        data->CurveData.Name = name.IsEmpty() ? "CurveVector" : name;
        data->CurveData.Curve.AddKey(0.0f, TEVector(0.0f, 0.0f, 0.0f), ECurveInterpMode::Linear);
        data->CurveData.Curve.AddKey(0.5f, TEVector(0.75f, 0.35f, 0.9f), ECurveInterpMode::Linear);
        data->CurveData.Curve.AddKey(1.0f, TEVector(1.0f, 1.0f, 0.5f), ECurveInterpMode::Linear);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeCurveColorAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "CurveColor";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<CurveColorAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/CurveColorIcon.png";
    desc.DefaultHoverDescription = "Standalone RGBA Color Gradient Curve Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<CurveColorAsset>(h);
        if (!data)
            data = w.AddData<CurveColorAsset>(h);
        return data && CurveColorAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<CurveColorAsset>(h);
        return data && CurveColorAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<CurveColorAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<CurveColorAsset>(dst);
        if (!dstData)
            dstData = w.AddData<CurveColorAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<CurveColorAsset>(h);
        if (!data)
            return false;
        data->CurveData.Name = name.IsEmpty() ? "CurveColor" : name;
        data->CurveData.Curve.AddKey(0.0f, TEColor(1.0f, 0.8f, 0.2f, 1.0f), ECurveInterpMode::Linear);
        data->CurveData.Curve.AddKey(1.0f, TEColor(1.0f, 0.15f, 0.15f, 0.0f), ECurveInterpMode::Linear);
        return true;
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(CurveFloat, MakeCurveFloatAssetDescriptor())
TE_REGISTER_ASSET_TYPE(CurveVector, MakeCurveVectorAssetDescriptor())
TE_REGISTER_ASSET_TYPE(CurveColor, MakeCurveColorAssetDescriptor())
