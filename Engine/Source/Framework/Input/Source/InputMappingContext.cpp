#include "PreRequisites.h"
#include "InputMappingContext.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

bool InputMappingContext::SaveToFile(const InputMappingContext &asset, const TEString &filepath)
{
    TEString content = "InputMappingContext: " + asset.ContextName + "\n";
    content += "Mappings:\n";

    for (const auto &m : asset.Mappings)
    {
        content += "  - Action: " + m.Action.Name + "\n";
        content += "    ValueType: " + TEString::FromInt(TECast<int32>(m.Action.ValueType)) + "\n";
        content += "    BindingType: " + TEString::FromInt(TECast<int32>(m.BindingType)) + "\n";
        content += "    Code: " + TEString::FromInt(TECast<int32>(m.Code)) + "\n";
        content += "    Remappable: " + TEString(m.IsRemappable ? "true" : "false") + "\n";
        content += "    ScaleNegate: " + TEString(m.Modifier.ScaleNegate ? "true" : "false") + "\n";
        content += "    Multiplier: " + TEString::FromFloat(m.Modifier.Multiplier) + "\n";
        content += "    Deadzone: " + TEString::FromFloat(m.Modifier.Deadzone) + "\n";
    }

    return TEFileSystem::WriteAllText(filepath, content);
}

bool InputMappingContext::LoadFromFile(InputMappingContext &outAsset, const TEString &filepath)
{
    if (!TEFileSystem::Exists(filepath))
        return false;

    outAsset.ContextName.Empty();
    outAsset.Mappings.Clear();

    ActionKeyMapping currentMapping;
    bool hasCurrentMapping = false;

    bool success = TEFileSystem::ForEachLine(filepath,
                                             [&](const TEString &line) -> bool
                                             {
                                                 TEString trimmed = line;
                                                 while (trimmed.StartsWith(" ") || trimmed.StartsWith("\t"))
                                                     trimmed = trimmed.Substr(1);

                                                 if (trimmed.StartsWith("InputMappingContext: "))
                                                 {
                                                     outAsset.ContextName = trimmed.Substr(21);
                                                 }
                                                 else if (trimmed.StartsWith("- Action: "))
                                                 {
                                                     if (hasCurrentMapping)
                                                     {
                                                         outAsset.Mappings.Add(currentMapping);
                                                     }
                                                     currentMapping = ActionKeyMapping();
                                                     currentMapping.Action.Name = trimmed.Substr(10);
                                                     hasCurrentMapping = true;
                                                 }
                                                 else if (trimmed.StartsWith("ValueType: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Action.ValueType =
                                                         TECast<EInputActionValueType>(trimmed.Substr(11).ToInt());
                                                 }
                                                 else if (trimmed.StartsWith("BindingType: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.BindingType =
                                                         TECast<EInputBindingType>(trimmed.Substr(13).ToInt());
                                                 }
                                                 else if (trimmed.StartsWith("Code: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Code = TECast<uint32>(trimmed.Substr(6).ToInt());
                                                 }
                                                 else if (trimmed.StartsWith("Remappable: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.IsRemappable = trimmed.Contains("true");
                                                 }
                                                 else if (trimmed.StartsWith("ScaleNegate: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Modifier.ScaleNegate = trimmed.Contains("true");
                                                 }
                                                 else if (trimmed.StartsWith("Multiplier: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Modifier.Multiplier = trimmed.Substr(12).ToFloat();
                                                 }
                                                 else if (trimmed.StartsWith("Deadzone: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Modifier.Deadzone = trimmed.Substr(10).ToFloat();
                                                 }
                                                 return true;
                                             });

    if (hasCurrentMapping)
    {
        outAsset.Mappings.Add(currentMapping);
    }

    return success;
}

static AssetTypeDescriptor MakeInputMappingContextAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "InputMappingContext";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<InputMappingContext>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/InputMappingIcon.png";
    desc.DefaultHoverDescription = "Action and axis keybindings context";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<InputMappingContext>(h);
        if (!data)
            data = w.AddData<InputMappingContext>(h);
        return data && InputMappingContext::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<InputMappingContext>(h);
        return data && InputMappingContext::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<InputMappingContext>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<InputMappingContext>(dst);
        if (!dstData)
            dstData = w.AddData<InputMappingContext>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<InputMappingContext>(h);
        if (!data)
            return false;
        data->ContextName = name.IsEmpty() ? "NewInputMappingContext" : name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        TEString basePath = path / "NewInputMappingContext.teasset";
        TEString finalPath = basePath;
        int32 counter = 1;
        while (TEFileSystem::Exists(finalPath))
        {
            finalPath = path / ("NewInputMappingContext (" + TEString::FromInt(counter) + ").teasset");
            counter++;
        }
        InputMappingContext ctx(finalPath.GetStem());
        InputMappingContext::SaveToFile(ctx, finalPath);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(InputMappingContext, MakeInputMappingContextAssetDescriptor())
