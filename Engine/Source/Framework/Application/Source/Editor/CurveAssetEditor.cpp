#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "CurveColorAsset.hpp"
#include "CurveFloatAsset.hpp"
#include "CurveVectorAsset.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

static bool SaveCurveAssetTab(AssetEditorTabComponent &tab)
{
    if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
        return false;
    if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

static AssetEditorDescriptorComponent BuildCurveFloatEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "CurveFloat";
    desc.Category = "Math";
    desc.Description = "Standalone float curve asset (.teasset)";
    desc.Traits = EAssetEditorTrait_CurveCanvas;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "CurveFloat: " + name +
               "\n"
               "Key: 0.0 | 0.0 | 0.0 | 1.5 | CubicBezier\n"
               "Key: 0.5 | 0.75 | 0.5 | 0.5 | CubicBezier\n"
               "Key: 1.0 | 1.0 | 0.0 | 0.0 | CubicBezier\n";
    };
    desc.DrawEditorFn = [](AssetEditorTabComponent &tab)
    {
        AssetWorld &world = AssetWorld::Get();
        if (tab.LoadedAssetHandle == NullAssetHandle)
            tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

        CurveFloatAsset *asset = world.GetData<CurveFloatAsset>(tab.LoadedAssetHandle);
        if (!asset)
        {
            bool loaded = !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) &&
                          AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "CurveFloat") !=
                              NullAssetHandle;
            asset = world.GetData<CurveFloatAsset>(tab.LoadedAssetHandle);
            if (!loaded || !asset || asset->CurveData.Curve.IsEmpty())
            {
                AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "CurveFloat",
                                               tab.AssetPath.IsEmpty() ? "CurveFloat" : tab.AssetPath.GetStem(),
                                               tab.AssetPath);
                asset = world.GetData<CurveFloatAsset>(tab.LoadedAssetHandle);
            }
        }
        if (!asset)
            return;

        TEArray<CurveChannelDesc> channels;
        channels.Add({"Value", TEColor(0.25f, 0.85f, 1.0f, 1.0f), &asset->CurveData.Curve});
        CurveCanvasTrait::DrawWorkspace(tab, "CurveFloat: " + asset->CurveData.Name, channels, nullptr,
                                        &SaveCurveAssetTab);
    };
    desc.SaveFn = &SaveCurveAssetTab;
    desc.OnCloseTabFn = [](const TEString &assetPath) { CurveCanvasTrait::CloseTab(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/CurveFloatIcon", min, max); };
    return desc;
}

static AssetEditorDescriptorComponent BuildCurveVectorEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "CurveVector";
    desc.Category = "Math";
    desc.Description = "Standalone 3D vector curve asset (.teasset)";
    desc.Traits = EAssetEditorTrait_CurveCanvas;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "CurveVector: " + name +
               "\n"
               "Key: 0.0 | 0.0 | 0.0 | 0.0\n"
               "Key: 1.0 | 1.0 | 1.0 | 1.0\n";
    };
    desc.DrawEditorFn = [](AssetEditorTabComponent &tab)
    {
        AssetWorld &world = AssetWorld::Get();
        if (tab.LoadedAssetHandle == NullAssetHandle)
            tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

        CurveVectorAsset *asset = world.GetData<CurveVectorAsset>(tab.LoadedAssetHandle);
        if (!asset)
        {
            bool loaded = !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) &&
                          AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "CurveVector") !=
                              NullAssetHandle;
            asset = world.GetData<CurveVectorAsset>(tab.LoadedAssetHandle);
            if (!loaded || !asset || asset->CurveData.Curve.X.IsEmpty())
            {
                AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "CurveVector",
                                               tab.AssetPath.IsEmpty() ? "CurveVector" : tab.AssetPath.GetStem(),
                                               tab.AssetPath);
                asset = world.GetData<CurveVectorAsset>(tab.LoadedAssetHandle);
            }
        }
        if (!asset)
            return;

        TEArray<CurveChannelDesc> channels;
        channels.Add({"X", TEColor(0.95f, 0.30f, 0.30f, 1.0f), &asset->CurveData.Curve.X});
        channels.Add({"Y", TEColor(0.30f, 0.92f, 0.40f, 1.0f), &asset->CurveData.Curve.Y});
        channels.Add({"Z", TEColor(0.35f, 0.60f, 1.0f, 1.0f), &asset->CurveData.Curve.Z});
        CurveCanvasTrait::DrawWorkspace(tab, "CurveVector: " + asset->CurveData.Name, channels, nullptr,
                                        &SaveCurveAssetTab);
    };
    desc.SaveFn = &SaveCurveAssetTab;
    desc.OnCloseTabFn = [](const TEString &assetPath) { CurveCanvasTrait::CloseTab(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/CurveVectorIcon", min, max); };
    return desc;
}

static AssetEditorDescriptorComponent BuildCurveColorEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "CurveColor";
    desc.Category = "Math";
    desc.Description = "Standalone RGBA color gradient curve (.teasset)";
    desc.Traits = EAssetEditorTrait_CurveCanvas;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "CurveColor: " + name +
               "\n"
               "Key: 0.0 | 1.0 | 0.8 | 0.2 | 1.0\n"
               "Key: 1.0 | 1.0 | 0.1 | 0.1 | 0.0\n";
    };
    desc.DrawEditorFn = [](AssetEditorTabComponent &tab)
    {
        AssetWorld &world = AssetWorld::Get();
        if (tab.LoadedAssetHandle == NullAssetHandle)
            tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

        CurveColorAsset *asset = world.GetData<CurveColorAsset>(tab.LoadedAssetHandle);
        if (!asset)
        {
            bool loaded = !tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath) &&
                          AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "CurveColor") !=
                              NullAssetHandle;
            asset = world.GetData<CurveColorAsset>(tab.LoadedAssetHandle);
            if (!loaded || !asset || asset->CurveData.Curve.R.IsEmpty())
            {
                AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "CurveColor",
                                               tab.AssetPath.IsEmpty() ? "CurveColor" : tab.AssetPath.GetStem(),
                                               tab.AssetPath);
                asset = world.GetData<CurveColorAsset>(tab.LoadedAssetHandle);
            }
        }
        if (!asset)
            return;

        TEArray<CurveChannelDesc> channels;
        channels.Add({"R", TEColor(0.95f, 0.30f, 0.30f, 1.0f), &asset->CurveData.Curve.R});
        channels.Add({"G", TEColor(0.30f, 0.92f, 0.40f, 1.0f), &asset->CurveData.Curve.G});
        channels.Add({"B", TEColor(0.35f, 0.60f, 1.0f, 1.0f), &asset->CurveData.Curve.B});
        channels.Add({"A", TEColor(0.88f, 0.88f, 0.92f, 1.0f), &asset->CurveData.Curve.A});
        CurveCanvasTrait::DrawWorkspace(tab, "CurveColor: " + asset->CurveData.Name, channels, &asset->CurveData.Curve,
                                        &SaveCurveAssetTab);
    };
    desc.SaveFn = &SaveCurveAssetTab;
    desc.OnCloseTabFn = [](const TEString &assetPath) { CurveCanvasTrait::CloseTab(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/CurveColorIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(CurveFloat, BuildCurveFloatEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(CurveVector, BuildCurveVectorEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(CurveColor, BuildCurveColorEditorDesc)
