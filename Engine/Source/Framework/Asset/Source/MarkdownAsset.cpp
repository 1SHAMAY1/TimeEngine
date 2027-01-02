#include "PreRequisites.h"
#include "MarkdownAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

static TEString StripMarkdownAssetHeader(const TEString &raw)
{
    if (!raw.StartsWith("// AssetType: MarkdownAsset"))
        return raw;
    const size_t nl = raw.Find("\n");
    if (nl == TEString::npos)
        return "";
    return raw.Substr(nl + 1);
}

bool MarkdownAsset::LoadFromFile(MarkdownAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("MarkdownAsset: File not found at path: {0}", path.c_str());
        return false;
    }

    outAsset.Name = path.GetStem();
    outAsset.Content = StripMarkdownAssetHeader(TEFileSystem::ReadAllText(path));

    TE_CORE_INFO("MarkdownAsset: Successfully loaded '{0}' ({1} characters)", path.c_str(), outAsset.Content.Length());
    return true;
}

bool MarkdownAsset::SaveToFile(const MarkdownAsset &asset, const TEString &path)
{
    if (path.IsEmpty())
    {
        TE_CORE_ERROR("MarkdownAsset::SaveToFile: Path cannot be empty!");
        return false;
    }

    TEString outText = asset.Content;
    if (path.EndsWith(".teasset", ESearchCase::IgnoreCase) && !outText.StartsWith("// AssetType: MarkdownAsset"))
        outText = "// AssetType: MarkdownAsset\n" + outText;

    return TEFileSystem::WriteAllText(path, outText);
}

static AssetTypeDescriptor MakeMarkdownAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "MarkdownAsset";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<MarkdownAsset>();
    desc.SupportedImportExts = {".md", ".markdown", ".txt"};
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Core/MarkdownIcon.png";
    desc.DefaultHoverDescription = "Markdown & Flowchart Documentation";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<MarkdownAsset>(h);
        if (!data)
            data = w.AddData<MarkdownAsset>(h);
        return data && MarkdownAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<MarkdownAsset>(h);
        return data && MarkdownAsset::SaveToFile(*data, path);
    };
    desc.ImportFn = [](AssetWorld &, const TEString &srcPath, const AssetImportConfig &,
                       const TEString &dstPath) -> bool
    {
        MarkdownAsset doc;
        if (!MarkdownAsset::LoadFromFile(doc, srcPath))
            return false;
        doc.Name = dstPath.GetStem();
        return MarkdownAsset::SaveToFile(doc, dstPath);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<MarkdownAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<MarkdownAsset>(dst);
        if (!dstData)
            dstData = w.AddData<MarkdownAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<MarkdownAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewDocument" : name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        MarkdownAsset doc;
        doc.Name = path.GetStem();
        doc.Content = "# " + doc.Name +
                      "\n\n"
                      "> [!NOTE]\n"
                      "> Created documentation asset in TimeEngine.\n\n"
                      "## Overview\n\n"
                      "- [ ] Write introduction\n"
                      "- [ ] Add flowchart diagram\n\n"
                      "```flowchart\n"
                      "Start -> ProcessData -> [Decision] -> Done\n"
                      "```\n";
        MarkdownAsset::SaveToFile(doc, path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(MarkdownAsset, MakeMarkdownAssetDescriptor())
