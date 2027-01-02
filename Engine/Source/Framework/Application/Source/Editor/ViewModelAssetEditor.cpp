#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"

static AssetEditorDescriptorComponent BuildViewModelEditorDesc()
{
    DataAssetTraitConfig cfg;
    cfg.AssetType = "ViewModelAsset";
    cfg.Category = "UI";
    cfg.Description = "UI ViewModel data-binding asset (.teasset)";
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "ViewModel: " + name +
               "\n"
               "Property: Health | Float | 100.0\n"
               "Property: MaxHealth | Float | 100.0\n"
               "Property: PlayerName | String | Hero\n";
    };
    return DataAssetTrait::BuildDescriptor(cfg);
}

TE_REGISTER_ASSET_EDITOR_EXT(ViewModelAsset, BuildViewModelEditorDesc)
