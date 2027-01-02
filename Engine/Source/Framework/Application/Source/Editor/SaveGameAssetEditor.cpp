#include "PreRequisites.h"
#include "DataAsset.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

static AssetEditorDescriptorComponent BuildSaveGameEditorDesc()
{
    DataAssetTraitConfig cfg;
    cfg.AssetType = "SaveGame";
    cfg.Category = "Data";
    cfg.Description = "Typed SaveGame data asset";
    cfg.IconKey = "Assets/Data/SaveGameIcon";
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "SaveGame: " + name + "\nType: SaveGame\nPropertyCount: 0\n"; };
    cfg.PopulateDefaultsFn = [](DataAsset &asset)
    {
        if (!asset.GetAllProperties().IsEmpty())
            return;

        DataPropertyValue playerName = DataPropertyValue::CreateDefaultForType("String", TEContainerKind::Single);
        playerName.SetStringVal("Player1");
        asset.SetProperty("PlayerName", playerName);

        DataPropertyValue levelName = DataPropertyValue::CreateDefaultForType("String", TEContainerKind::Single);
        levelName.SetStringVal("Level_01");
        asset.SetProperty("LevelName", levelName);

        DataPropertyValue score = DataPropertyValue::CreateDefaultForType("Int", TEContainerKind::Single);
        score.IntVal = 0;
        asset.SetProperty("Score", score);

        DataPropertyValue playTime = DataPropertyValue::CreateDefaultForType("Float", TEContainerKind::Single);
        playTime.FloatVal = 0.0f;
        asset.SetProperty("PlayTimeSeconds", playTime);
    };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/SaveGameIcon", min, max); };
    return DataAssetTrait::BuildDescriptor(cfg);
}

TE_REGISTER_ASSET_EDITOR_EXT(SaveGame, BuildSaveGameEditorDesc)
