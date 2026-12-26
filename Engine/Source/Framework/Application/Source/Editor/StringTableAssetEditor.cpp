#include "PreRequisites.h"
#include "StringTableAssetEditor.hpp"
#include "TEStringTable.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/PlatformUtils.hpp"
#include "TimeGUI.hpp"

bool StringTableAssetEditor::SaveTab(EditorTab &tab)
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

void StringTableAssetEditor::DrawEditor(EditorTab &tab)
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

    TabUIState &state = m_TabStates[tab.AssetPath];
    if (state.NewCulture.IsEmpty())
        state.NewCulture = stringTable->GetDefaultCulture();

    bool modified = false;

    // 1. Header + Primary Toolbar (Save / CSV / Default Culture)
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "StringTable: %s", stringTable->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Entries: %zu)", stringTable->GetAllEntries().Num());

    if (EditorUtils::SuccessIconButton("Save (Ctrl+S)", "UI/SaveIcon"))
    {
        SaveTab(tab);
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Export CSV", "UI/SaveIcon"))
    {
        TEString csvPath = PlatformUtils::SaveFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.IsEmpty())
            stringTable->ExportToCSV(csvPath);
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Import CSV", "UI/ImportIcon"))
    {
        TEString csvPath = PlatformUtils::OpenFile("CSV Files (*.csv)\0*.csv\0");
        if (!csvPath.IsEmpty())
        {
            stringTable->ImportFromCSV(csvPath);
            modified = true;
        }
    }
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("|");
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("Default:");
    TimeGUI::SameLine();
    TEString defCulture = stringTable->GetDefaultCulture();
    TimeGUI::SetNextItemWidth(70.0f);
    if (TimeGUI::InputText("##DefaultCulture", defCulture))
    {
        stringTable->SetDefaultCulture(defCulture);
        modified = true;
    }

    // 2. Search & Culture Filter Row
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

    TimeGUI::SetNextItemWidth(280.0f);
    TimeGUI::InputTextWithHint("##SearchFilter", "Search key, namespace, translation...", state.SearchFilter);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(100.0f);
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

    TimeGUI::Separator();

    // 3. Compact Add / Update Entry Row (responsive widths, no clipping)
    TimeGUI::TextDisabled("Add / Update:");
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(85.0f);
    TimeGUI::InputTextWithHint("##NewNs", "Namespace", state.NewNamespace);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(115.0f);
    TimeGUI::InputTextWithHint("##NewKey", "Key", state.NewKey);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(70.0f);
    TimeGUI::InputTextWithHint("##NewCulture", "Culture", state.NewCulture);
    TimeGUI::SameLine();

    float availX = TimeGUI::GetContentRegionAvail().x;
    float transWidth = availX - 96.0f;
    if (transWidth < 110.0f)
        transWidth = 110.0f;
    TimeGUI::SetNextItemWidth(transWidth);
    TimeGUI::InputTextWithHint("##NewTrans", "Source String / Translation", state.NewTranslation);
    TimeGUI::SameLine();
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

    TimeGUI::Separator();

    // 4. Main String Table Grid (UE5-style inline editing + selection)
    bool hasSelection = (state.SelectedIndex >= 0 && state.SelectedIndex < TECast<int>(entries.Num()));
    float bottomReserve = hasSelection ? 95.0f : 4.0f;
    float tableHeight = TimeGUI::GetContentRegionAvail().y - bottomReserve;
    if (tableHeight < 120.0f)
        tableHeight = 120.0f;

    int entryToDelete = -1;
    TEString searchLower = state.SearchFilter.ToLower();

    if (TimeGUI::BeginTable("StringTableGrid", 6,
                            TimeGUITableFlags_Borders | TimeGUITableFlags_RowBg | TimeGUITableFlags_Resizable |
                                TimeGUITableFlags_ScrollY,
                            TEVector2(0.0f, tableHeight)))
    {
        TimeGUI::TableSetupColumn("Namespace", TimeGUITableColumnFlags_WidthFixed, 95.0f);
        TimeGUI::TableSetupColumn("Key", TimeGUITableColumnFlags_WidthFixed, 130.0f);
        TimeGUI::TableSetupColumn("Culture", TimeGUITableColumnFlags_WidthFixed, 75.0f);
        TimeGUI::TableSetupColumn("Translation", TimeGUITableColumnFlags_WidthStretch);
        TimeGUI::TableSetupColumn("Comment", TimeGUITableColumnFlags_WidthStretch);
        TimeGUI::TableSetupColumn("Actions", TimeGUITableColumnFlags_WidthFixed, 90.0f);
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
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::InputText("##Ns", e.Namespace))
                modified = true;

            TimeGUI::TableNextColumn();
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::InputText("##Key", e.Key))
                modified = true;

            TimeGUI::TableNextColumn();
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::InputText("##Cul", e.Culture))
                modified = true;

            TimeGUI::TableNextColumn();
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::InputText("##Trans", e.Translation))
                modified = true;

            TimeGUI::TableNextColumn();
            TimeGUI::SetNextItemWidth(-1.0f);
            if (TimeGUI::InputText("##Comm", e.Comment))
                modified = true;

            TimeGUI::TableNextColumn();
            bool isRowSelected = (state.SelectedIndex == TECast<int>(i));
            if (isRowSelected ? EditorUtils::PrimaryButton("*") : TimeGUI::Button("Sel"))
                state.SelectedIndex = isRowSelected ? -1 : TECast<int>(i);
            TimeGUI::SameLine();
            if (EditorUtils::DangerIconButton("Del", "UI/DeleteIcon"))
                entryToDelete = TECast<int>(i);

            TimeGUI::PopID();
        }

        TimeGUI::EndTable();
    }

    if (entryToDelete >= 0 && entryToDelete < TECast<int>(entries.Num()))
    {
        entries.RemoveAt(entryToDelete);
        if (state.SelectedIndex == entryToDelete)
            state.SelectedIndex = -1;
        else if (state.SelectedIndex > entryToDelete)
            state.SelectedIndex--;
        modified = true;
    }

    // 5. UE5-Style Bottom Selected Entry Metadata & Culture Variant Bar
    if (state.SelectedIndex >= 0 && state.SelectedIndex < TECast<int>(entries.Num()))
    {
        StringTableEntry &sel = entries[state.SelectedIndex];
        TimeGUI::Separator();
        TimeGUI::TextColored(TEColor(1.0f, 0.84f, 0.0f, 1.0f), "Selected: [%s] %s (%s)", sel.Namespace.c_str(),
                             sel.Key.c_str(), sel.Culture.c_str());

        TimeGUI::SetNextItemWidth(260.0f);
        if (TimeGUI::InputTextWithHint("##SelComment", "Metadata / Comment...", sel.Comment))
            modified = true;

        TimeGUI::SameLine();
        TimeGUI::TextDisabled("| + Variant:");
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(70.0f);
        TimeGUI::InputTextWithHint("##VarCulture", "fr-FR", state.VariantCulture);
        TimeGUI::SameLine();
        float varW = TimeGUI::GetContentRegionAvail().x - 115.0f;
        if (varW < 100.0f)
            varW = 100.0f;
        TimeGUI::SetNextItemWidth(varW);
        TimeGUI::InputTextWithHint("##VarTrans", "Translated text...", state.VariantTranslation);
        TimeGUI::SameLine();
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
    }

    if (modified)
    {
        stringTable->SyncToLocalizationManager();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void StringTableAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/StringTableIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float h = max.y - min.y;
    float pad = w * 0.12f;

    // Card background in Emerald/Mint
    dl.AddRectFilled(min, max, TIMEGUI_COL32(30, 160, 130, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(20, 32, 28, 255), 2.0f);

    // Localization Quote / Speech Tag
    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;
    dl.AddRectFilled(TEVector2(cx - 8.0f, cy - 6.0f), TEVector2(cx + 8.0f, cy + 4.0f), TIMEGUI_COL32(60, 220, 180, 255),
                     2.0f);
    dl.AddTriangleFilled(TEVector2(cx - 4.0f, cy + 4.0f), TEVector2(cx + 2.0f, cy + 4.0f),
                         TEVector2(cx - 4.0f, cy + 8.0f), TIMEGUI_COL32(60, 220, 180, 255));
    */
}

TE_REGISTER_ASSET_EDITOR(StringTableAssetEditor);
