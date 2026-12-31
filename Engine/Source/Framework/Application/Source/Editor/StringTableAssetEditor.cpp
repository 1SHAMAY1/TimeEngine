#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "TEStringTable.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"

struct StringTableTabUIState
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

static TEMap<TEString, StringTableTabUIState> &GetStringTableTabStates()
{
    static TEMap<TEString, StringTableTabUIState> s_TabStates;
    return s_TabStates;
}

static bool SaveStringTableTab(AssetEditorTabComponent &tab)
{
    TERef<TEStringTable> stringTable = AssetWorld::Get().GetPayloadRef<TEStringTable>(tab.LoadedAssetHandle);
    if (!stringTable)
        return false;

    if (stringTable->SaveToFile(tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

static void DrawStringTableEditor(AssetEditorTabComponent &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    TERef<TEStringTable> stringTable = world.GetPayloadRef<TEStringTable>(tab.LoadedAssetHandle);
    if (!stringTable)
    {
        stringTable = CreateRef<TEStringTable>();
        stringTable->LoadFromFile(tab.AssetPath);
        world.SetPayloadRef<TEStringTable>(tab.LoadedAssetHandle, stringTable);
    }
    if (!stringTable)
        return;

    StringTableTabUIState &state = GetStringTableTabStates()[tab.AssetPath];
    if (state.NewCulture.IsEmpty())
        state.NewCulture = stringTable->GetDefaultCulture();

    bool modified = false;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f),
                         TEString::Format("StringTable: %s", stringTable->GetName().c_str()));
    TimeGUI::TextMuted(TEString::Format("(Entries: %zu)", stringTable->GetAllEntries().Num()));
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    if (EditorUtils::SuccessIconButton("Save (Ctrl+S)", "UI/SaveIcon"))
        SaveStringTableTab(tab);
    if (EditorUtils::PrimaryIconButton("Export CSV", "UI/SaveIcon"))
    {
        TEString csvPath = PlatformUtils::SaveFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.IsEmpty())
            stringTable->ExportToCSV(csvPath);
    }
    if (EditorUtils::PrimaryIconButton("Import CSV", "UI/ImportIcon"))
    {
        TEString csvPath = PlatformUtils::OpenFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.IsEmpty())
        {
            stringTable->ImportFromCSV(csvPath);
            modified = true;
        }
    }
    TimeGUI::TextMuted("| Default:");
    TEString defCulture = stringTable->GetDefaultCulture();
    if (TimeGUI::InputText("##DefaultCulture", defCulture))
    {
        stringTable->SetDefaultCulture(defCulture);
        modified = true;
    }
    TimeGUI::EndRow();

    TEArray<StringTableEntry> &entries = stringTable->GetAllEntries();

    TEArray<TEString> cultures;
    cultures.Add("All");
    for (size_t i = 0; i < entries.Num(); ++i)
    {
        if (!entries[i].Culture.IsEmpty() && !cultures.Contains(entries[i].Culture))
            cultures.Add(entries[i].Culture);
    }
    if (!cultures.Contains(state.CultureFilter))
        state.CultureFilter = "All";

    TimeGUI::BeginRow(6.0f);
    TimeGUI::InputText("##SearchFilter", state.SearchFilter, "Search key, namespace, translation...");
    if (TimeGUI::BeginCombo("Culture##Filter", state.CultureFilter))
    {
        for (size_t i = 0; i < cultures.Num(); ++i)
        {
            bool isSelected = (state.CultureFilter == cultures[i]);
            if (TimeGUI::Selectable(cultures[i], isSelected))
                state.CultureFilter = cultures[i];
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextMuted("Add / Update:");
    TimeGUI::InputText("##NewNs", state.NewNamespace, "Namespace");
    TimeGUI::InputText("##NewKey", state.NewKey, "Key");
    TimeGUI::InputText("##NewCulture", state.NewCulture, "Culture");
    TimeGUI::InputText("##NewTrans", state.NewTranslation, "Source String / Translation");
    if (EditorUtils::SuccessIconButton("Add", "UI/AddIcon"))
    {
        if (!state.NewKey.IsEmpty() && !state.NewTranslation.IsEmpty())
        {
            TEString ns = state.NewNamespace.IsEmpty() ? "Global" : state.NewNamespace;
            TEString cul = state.NewCulture.IsEmpty() ? stringTable->GetDefaultCulture() : state.NewCulture;
            stringTable->SetEntry(ns, state.NewKey, cul, state.NewTranslation, state.NewComment);
            state.NewKey.Clear();
            state.NewTranslation.Clear();
            state.NewComment.Clear();
            state.SelectedIndex = TECast<int>(entries.Num()) - 1;
            modified = true;
        }
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    bool hasSelection = (state.SelectedIndex >= 0 && state.SelectedIndex < TECast<int>(entries.Num()));
    float bottomReserve = hasSelection ? 95.0f : 4.0f;
    float tableHeight = TimeGUI::GetAvailableRegion().y - bottomReserve;
    if (tableHeight < 120.0f)
        tableHeight = 120.0f;

    int entryToDelete = -1;
    TEString searchLower = state.SearchFilter.ToLower();

    TimeGUI::BeginPanel("StringTableGridHost", TEVector2(0.0f, tableHeight), true);
    if (TimeGUI::BeginTable("StringTableGrid", 6))
    {
        TimeGUI::TableSetupColumn("Namespace");
        TimeGUI::TableSetupColumn("Key");
        TimeGUI::TableSetupColumn("Culture");
        TimeGUI::TableSetupColumn("Translation");
        TimeGUI::TableSetupColumn("Comment");
        TimeGUI::TableSetupColumn("Actions");
        TimeGUI::TableHeadersRow();

        for (size_t i = 0; i < entries.Num(); ++i)
        {
            StringTableEntry &e = entries[i];

            if (state.CultureFilter != "All" && e.Culture != state.CultureFilter)
                continue;

            if (!searchLower.IsEmpty())
            {
                bool match = e.Namespace.ToLower().Contains(searchLower) || e.Key.ToLower().Contains(searchLower) ||
                             e.Culture.ToLower().Contains(searchLower) ||
                             e.Translation.ToLower().Contains(searchLower) || e.Comment.ToLower().Contains(searchLower);
                if (!match)
                    continue;
            }

            TimeGUI::TableNextRow();
            TimeGUI::PushID(TECast<int>(i));

            TimeGUI::TableNextColumn();
            if (TimeGUI::InputText("##Ns", e.Namespace))
                modified = true;

            TimeGUI::TableNextColumn();
            if (TimeGUI::InputText("##Key", e.Key))
                modified = true;

            TimeGUI::TableNextColumn();
            if (TimeGUI::InputText("##Cul", e.Culture))
                modified = true;

            TimeGUI::TableNextColumn();
            if (TimeGUI::InputText("##Trans", e.Translation))
                modified = true;

            TimeGUI::TableNextColumn();
            if (TimeGUI::InputText("##Comm", e.Comment))
                modified = true;

            TimeGUI::TableNextColumn();
            TimeGUI::BeginRow(4.0f);
            bool isRowSelected = (state.SelectedIndex == TECast<int>(i));
            if (isRowSelected ? EditorUtils::PrimaryButton("*") : TimeGUI::Button("Sel"))
                state.SelectedIndex = isRowSelected ? -1 : TECast<int>(i);
            if (EditorUtils::DangerIconButton("Del", "UI/DeleteIcon"))
                entryToDelete = TECast<int>(i);
            TimeGUI::EndRow();

            TimeGUI::PopID();
        }

        TimeGUI::EndTable();
    }
    TimeGUI::EndPanel();

    if (entryToDelete >= 0 && entryToDelete < TECast<int>(entries.Num()))
    {
        entries.RemoveAt(entryToDelete);
        if (state.SelectedIndex == entryToDelete)
            state.SelectedIndex = -1;
        else if (state.SelectedIndex > entryToDelete)
            state.SelectedIndex--;
        modified = true;
    }

    if (state.SelectedIndex >= 0 && state.SelectedIndex < TECast<int>(entries.Num()))
    {
        StringTableEntry &sel = entries[state.SelectedIndex];
        TimeGUI::Separator();
        TimeGUI::TextColored(TEColor(1.0f, 0.84f, 0.0f, 1.0f),
                             TEString::Format("Selected: [%s] %s (%s)", sel.Namespace.c_str(), sel.Key.c_str(),
                                              sel.Culture.c_str()));

        TimeGUI::BeginRow(6.0f);
        if (TimeGUI::InputText("##SelComment", sel.Comment, "Metadata / Comment..."))
            modified = true;

        TimeGUI::TextMuted("| + Variant:");
        TimeGUI::InputText("##VarCulture", state.VariantCulture, "fr-FR");
        TimeGUI::InputText("##VarTrans", state.VariantTranslation, "Translated text...");
        if (EditorUtils::SuccessIconButton("Add Var", "UI/AddIcon"))
        {
            if (!state.VariantCulture.IsEmpty() && !state.VariantTranslation.IsEmpty())
            {
                stringTable->SetEntry(sel.Namespace, sel.Key, state.VariantCulture, state.VariantTranslation,
                                      sel.Comment);
                state.VariantTranslation.Clear();
                modified = true;
            }
        }
        TimeGUI::EndRow();
    }

    if (modified)
    {
        stringTable->SyncToLocalizationManager();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

static AssetEditorDescriptorComponent BuildStringTableEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "StringTable";
    desc.Category = "Localization";
    desc.Description = "Key-value localization dictionary";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "StringTable: " + name +
               "\n"
               "DefaultCulture: en-US\n"
               "EntryCount: 4\n"
               "Entry: UI|PlayButton|en-US|Play Game|Main menu play button\n"
               "Entry: UI|SettingsTitle|en-US|Settings|Settings screen header\n"
               "Entry: Dialogue|Greeting|en-US|Hello, Traveler!|NPC greeting line\n"
               "Entry: HUD|HealthLabel|en-US|Health|HUD health bar label\n";
    };
    desc.DrawEditorFn = &DrawStringTableEditor;
    desc.SaveFn = &SaveStringTableTab;
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetStringTableTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/StringTableIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(StringTable, BuildStringTableEditorDesc)
