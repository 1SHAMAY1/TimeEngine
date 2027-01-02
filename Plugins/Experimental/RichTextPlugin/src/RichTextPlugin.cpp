#include "RichTextPlugin.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "RichTextDataAsset.hpp"
#include "RichTextTable.hpp"

void RichTextPlugin::OnLoad()
{
    TE_CORE_INFO("[RichTextPlugin] Initializing...");

    AssetTypeDescriptor tableDesc;
    tableDesc.TypeName = "RichTextTable";
    tableDesc.OwnerModule = "RichTextPlugin";
    tableDesc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<RichTextTable>>();
#if !defined(TE_DIST)
    tableDesc.DefaultHoverDescription = "RichText Style DataTable (.teasset)";
#endif
    tableDesc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<RichTextTable>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<RichTextTable>(h, asset);
        return true;
    };
    tableDesc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<RichTextTable>(h);
        return asset && asset->SaveToFile(path);
    };
    tableDesc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<RichTextTable>(name.IsEmpty() ? "NewRichTextTable" : name);
        w.SetPayloadRef<RichTextTable>(h, asset);
        return true;
    };
    AssetTypeRegistry::Get().RegisterType(tableDesc);

    AssetTypeDescriptor dataDesc;
    dataDesc.TypeName = "RichTextDataAsset";
    dataDesc.OwnerModule = "RichTextPlugin";
    dataDesc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<RichTextDataAsset>>();
#if !defined(TE_DIST)
    dataDesc.DefaultHoverDescription = "RichText Style DataAsset Row";
#endif
    dataDesc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<RichTextDataAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<RichTextDataAsset>(h, asset);
        return true;
    };
    dataDesc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<RichTextDataAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    dataDesc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<RichTextDataAsset>(name.IsEmpty() ? "NewRichTextStyle" : name);
        w.SetPayloadRef<RichTextDataAsset>(h, asset);
        return true;
    };
    AssetTypeRegistry::Get().RegisterType(dataDesc);

    TE_CORE_INFO("[RichTextPlugin] Registered asset types: RichTextTable (.teasset) & RichTextDataAsset");

    TE_CORE_INFO("[RichTextPlugin] Ready. Rich text parser, table styles, animators, and layout loaded.");
}

void RichTextPlugin::OnUnload()
{
    TE_CORE_INFO("[RichTextPlugin] Unloading...");
    AssetTypeRegistry::Get().UnregisterByOwner("RichTextPlugin");
    TE_CORE_INFO("[RichTextPlugin] Unloaded.");
}

void RichTextPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    float w = max.x - min.x;
    float h = max.y - min.y;
    TEVector2 c = TEVector2(min.x + w * 0.5f, min.y + h * 0.5f);

    TEColor bgCol = TEColor::FromRGBA8(48, 26, 14, 255);
    TEColor borderCol = TEColor::FromRGBA8(255, 185, 116, 255);
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 1.0f);

    // Typographic serif 'A'
    TEVector2 aTop(c.x, min.y + 10.0f);
    TEVector2 aLeft(min.x + 12.0f, max.y - 12.0f);
    TEVector2 aRight(max.x - 12.0f, max.y - 12.0f);

    dl.AddLine(aTop, aLeft, TEColor::FromRGBA8(227, 132, 9, 255), 3.5f);
    dl.AddLine(aTop, aRight, TEColor::FromRGBA8(255, 185, 116, 255), 3.5f);
    dl.AddLine(TEVector2(min.x + 17.0f, c.y + 4.0f), TEVector2(max.x - 17.0f, c.y + 4.0f),
               TEColor::FromRGBA8(255, 255, 255, 255), 2.5f);

    // Baseline underline
    dl.AddLine(TEVector2(min.x + 9.0f, max.y - 8.0f), TEVector2(max.x - 9.0f, max.y - 8.0f),
               TEColor::FromRGBA8(201, 206, 0, 255), 2.0f);

    // Formatting color swatch dots
    dl.AddCircleFilled(TEVector2(min.x + 36.0f, min.y + 12.0f), 2.5f, TEColor::FromRGBA8(87, 71, 255, 255));
    dl.AddCircleFilled(TEVector2(min.x + 36.0f, min.y + 18.0f), 2.5f, TEColor::FromRGBA8(115, 213, 46, 255));
}

TE_DEFINE_PLUGIN(RichTextPlugin)
