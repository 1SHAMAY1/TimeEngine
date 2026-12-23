#include "PreRequisites.h"
#include "SaveGameAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "DataAsset.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

void SaveGameAssetEditor::PopulateDefaultProperties(DataAsset &asset) const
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
}

void SaveGameAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/SaveGameIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(SaveGameAssetEditor);
