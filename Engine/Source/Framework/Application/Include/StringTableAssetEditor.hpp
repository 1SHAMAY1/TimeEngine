#pragma once

#include "AssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"

class TE_API StringTableAssetEditor : public AssetEditor
{
public:
    virtual ~StringTableAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "StringTable"; }
    virtual TEString GetAssetExtension() const override { return ".testringtable"; }
    virtual TEString GetAssetCategory() const override { return "Localization"; }
    virtual TEString GetAssetDescription() const override { return "Key-value localization dictionary"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "StringTable: " + name + "\n"
               "DefaultCulture: en-US\n"
               "EntryCount: 4\n"
               "Entry: UI|PlayButton|en-US|Play Game|Main menu play button\n"
               "Entry: UI|SettingsTitle|en-US|Settings|Settings screen header\n"
               "Entry: Dialogue|Greeting|en-US|Hello, Traveler!|NPC greeting line\n"
               "Entry: HUD|HealthLabel|en-US|Health|HUD health bar label\n";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    struct TabUIState
    {
        TEString NewNamespace = "UI";
        TEString NewKey;
        TEString NewCulture = "en-US";
        TEString NewTranslation;
        TEString NewComment;
        TEString SearchFilter;
        TEString CultureFilter = "All";
        TEString VariantCulture = "fr-FR";
        TEString VariantTranslation;
        int SelectedIndex = -1;
    };

    TEMap<TEString, TabUIState> m_TabStates;
};
