#include "Editor/DialogueAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetWorld.hpp"
#include "TimeGUI.hpp"

void DialogueAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(min, max, 0xFF1E2633, 6.0f);
    dl.AddRect(min, max, 0xFF54A0FF, 6.0f, 0, 1.5f);
    float w = max.x - min.x;
    float h = max.y - min.y;
    dl.AddRectFilled(TEVector2(min.x + w * 0.2f, min.y + h * 0.25f),
                     TEVector2(max.x - w * 0.2f, max.y - h * 0.35f), 0xFF34495E, 4.0f);
}

TERef<DialogueAsset> DialogueAssetEditor::GetOrCreateAsset(EditorTab &tab)
{
    if (m_Assets.Contains(tab.AssetPath))
        return m_Assets[tab.AssetPath];

    TERef<DialogueAsset> asset = CreateRef<DialogueAsset>();
    if (asset->LoadFromPath(tab.AssetPath))
    {
        AppendLog("Loaded Dialogue asset: " + asset->DialogueName);
    }
    else
    {
        AppendLog("Failed to load Dialogue asset: " + tab.AssetPath);
    }
    if (tab.LoadedAssetHandle != 0)
        AssetWorld::Get().SetPayloadRef<DialogueAsset>(tab.LoadedAssetHandle, asset);

    if (asset->States.Size() > 0 && m_SelectedStateID == 0)
        m_SelectedStateID = asset->States[0].StateID;
    if (asset->Authors.Size() > 0 && m_SelectedAuthorID == 0)
        m_SelectedAuthorID = asset->Authors[0].AuthorID;

    m_Assets[tab.AssetPath] = asset;
    return asset;
}

bool DialogueAssetEditor::SaveTab(EditorTab &tab)
{
    TERef<DialogueAsset> asset = GetOrCreateAsset(tab);
    if (!asset)
        return false;
    bool ok = asset->SaveToPath(tab.AssetPath);
    AppendLog(ok ? "Saved: " + tab.AssetPath : "Save failed: " + tab.AssetPath);
    return ok;
}

void DialogueAssetEditor::AppendLog(const TEString &message)
{
    m_OutputLog.Add(message);
}

void DialogueAssetEditor::OnDrawCustomPanel(EditorTab &tab)
{
    TERef<DialogueAsset> asset = GetOrCreateAsset(tab);
    if (!asset)
        return;

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 totalW = avail.x > 300.0f ? avail.x : 900.0f;
    float32 totalH = avail.y > 240.0f ? avail.y : 520.0f;

    float32 leftW = totalW * 0.22f;
    float32 rightW = totalW * 0.28f;
    float32 midW = totalW - leftW - rightW - 16.0f;
    float32 topH = totalH * 0.62f;
    float32 botH = totalH - topH - 8.0f;

    // ── LEFT COLUMN: Variables Container (Up + Down) ────────────────────
    if (TimeGUI::BeginChild("Dialogue_LeftVars", TEVector2(leftW, totalH), true))
    {
        DrawVariablesPanel(tab, *asset);
    }
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    // ── MIDDLE COLUMN: State Manager (Up) + Output Log (Down) ───────────
    if (TimeGUI::BeginChild("Dialogue_MidCol", TEVector2(midW, totalH), false))
    {
        if (TimeGUI::BeginChild("Dialogue_StateManager", TEVector2(0.0f, topH), true))
        {
            DrawStateManagerPanel(tab, *asset);
        }
        TimeGUI::EndChild();

        if (TimeGUI::BeginChild("Dialogue_OutputLog", TEVector2(0.0f, botH), true))
        {
            DrawOutputLogPanel();
        }
        TimeGUI::EndChild();
    }
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    // ── RIGHT COLUMN: Preview Simulator (Up) + Inspector (Down) ─────────
    if (TimeGUI::BeginChild("Dialogue_RightCol", TEVector2(rightW, totalH), false))
    {
        if (TimeGUI::BeginChild("Dialogue_Preview", TEVector2(0.0f, topH), true))
        {
            DrawPreviewPanel(asset);
        }
        TimeGUI::EndChild();

        if (TimeGUI::BeginChild("Dialogue_Inspector", TEVector2(0.0f, botH), true))
        {
            DrawInspectorPanel(tab, *asset);
        }
        TimeGUI::EndChild();
    }
    TimeGUI::EndChild();
}

void DialogueAssetEditor::DrawVariablesPanel(EditorTab &tab, DialogueAsset &asset)
{
    (void)tab;
    (void)asset;

    TimeGUI::Text("Variables");
    TimeGUI::Separator();

    static const char *s_VarTypes[] = { "float", "int", "bool", "String" };
    TimeGUI::InputText("##NewVarName", m_NewVarName);
    TimeGUI::Combo("##NewVarType", &m_NewVarTypeIdx, s_VarTypes, 4);

    if (TimeGUI::Button("+ Add"))
    {
        DialogueVariableEntry entry;
        entry.Name = m_NewVarName;
        entry.TypeName = TEString(s_VarTypes[m_NewVarTypeIdx]);
        if (!entry.Name.IsEmpty())
        {
            m_Variables.Add(entry);
            AppendLog("Added variable: " + entry.Name + " (" + entry.TypeName + ")");
        }
    }

    TimeGUI::Separator();
    if (m_Variables.Size() == 0)
    {
        TimeGUI::TextDisabled("No variables yet.");
        return;
    }

    for (size_t i = 0; i < m_Variables.Size(); ++i)
    {
        TimeGUI::Text("%s : %s", m_Variables[i].Name.c_str(), m_Variables[i].TypeName.c_str());
    }
}

void DialogueAssetEditor::DrawStateManagerPanel(EditorTab &tab, DialogueAsset &asset)
{
    TimeGUI::Text("State Manager  |  %s", asset.DialogueName.c_str());
    TimeGUI::Separator();

    if (TimeGUI::Button("+ Author"))
    {
        DialogueAuthor &a = asset.AddAuthor("New Speaker", "NPC");
        m_SelectedAuthorID = a.AuthorID;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        AppendLog("Added Author #" + TEString::FromUInt64(a.AuthorID));
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("+ State"))
    {
        uint64_t authorID = asset.Authors.Size() > 0 ? asset.Authors[0].AuthorID : 0;
        DialogueState &st = asset.AddState(authorID, "New dialogue line...");
        m_SelectedStateID = st.StateID;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        AppendLog("Added State #" + TEString::FromUInt64(st.StateID));
    }

    TimeGUI::Separator();
    TimeGUI::Text("Authors (%zu)", asset.Authors.Size());
    for (size_t i = 0; i < asset.Authors.Size(); ++i)
    {
        const DialogueAuthor &author = asset.Authors[i];
        TEString label = "[" + TEString::FromUInt64(author.AuthorID) + "] " + author.DisplayName +
                         " (" + author.Tag + ")";
        bool selected = (m_SelectedAuthorID == author.AuthorID);
        if (TimeGUI::Selectable(label.c_str(), selected))
        {
            m_SelectedAuthorID = author.AuthorID;
            m_SelectedStateID = 0;
        }
    }

    TimeGUI::Separator();
    TimeGUI::Text("States (%zu)", asset.States.Size());
    for (size_t i = 0; i < asset.States.Size(); ++i)
    {
        const DialogueState &st = asset.States[i];
        const DialogueAuthor *author = asset.FindAuthor(st.AuthorID);
        TEString label = "State " + TEString::FromUInt64(st.StateID) + " [" +
                         (author ? author->DisplayName : TEString("Unknown")) + "]";
        bool selected = (m_SelectedStateID == st.StateID);
        if (TimeGUI::Selectable(label.c_str(), selected))
        {
            m_SelectedStateID = st.StateID;
            m_SelectedAuthorID = 0;
        }
        TimeGUI::TextDisabled("    %s", st.Text.c_str());
        for (size_t b = 0; b < st.Branches.Size(); ++b)
        {
            const DialogueBranch &br = st.Branches[b];
            TimeGUI::Text("      -> [%s] %s (State %llu)",
                          br.InputAction.c_str(),
                          br.Label.c_str(),
                          static_cast<unsigned long long>(br.TargetStateID));
        }
    }
}

void DialogueAssetEditor::DrawOutputLogPanel()
{
    TimeGUI::Text("Output Log");
    TimeGUI::SameLine();
    if (TimeGUI::Button("Clear"))
    {
        m_OutputLog.Clear();
    }
    TimeGUI::Separator();

    if (m_OutputLog.Size() == 0)
    {
        TimeGUI::TextDisabled("No log messages.");
        return;
    }

    for (size_t i = 0; i < m_OutputLog.Size(); ++i)
    {
        TimeGUI::TextWrapped("%s", m_OutputLog[i].c_str());
    }
}

void DialogueAssetEditor::DrawPreviewPanel(TERef<DialogueAsset> asset)
{
    TimeGUI::Text("Preview Simulator (Isolated)");
    TimeGUI::Separator();

    if (TimeGUI::Button("Execute"))
    {
        m_PreviewRunner.Execute(asset);
        AppendLog("Preview: Executed from EntryState #" + TEString::FromUInt64(asset->EntryStateID));
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Stop"))
    {
        m_PreviewRunner.Stop();
        AppendLog("Preview: Stopped.");
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Restart"))
    {
        m_PreviewRunner.Restart();
        AppendLog("Preview: Restarted.");
    }

    TimeGUI::Separator();
    if (m_PreviewRunner.IsRunning())
    {
        const DialogueAuthor *author = m_PreviewRunner.GetCurrentAuthor();
        const DialogueState *curState = m_PreviewRunner.GetCurrentState();
        TimeGUI::Text("Speaker: %s", author ? author->DisplayName.c_str() : "Unknown");
        if (curState)
            TimeGUI::TextWrapped("%s", curState->Text.c_str());

        TEArray<DialogueBranch> branches = m_PreviewRunner.GetAvailableBranches();
        for (size_t i = 0; i < branches.Size(); ++i)
        {
            const DialogueBranch &br = branches[i];
            TEString btnLabel = "[" + br.InputAction + "] " + br.Label;
            if (TimeGUI::Button(btnLabel.c_str()))
            {
                m_PreviewRunner.SelectBranch(br.BranchID);
                AppendLog("Preview: Selected branch '" + br.Label + "'");
            }
        }
    }
    else
    {
        TimeGUI::Text("Status: Not running.");
    }
}

void DialogueAssetEditor::DrawInspectorPanel(EditorTab &tab, DialogueAsset &asset)
{
    TimeGUI::Text("Dialogue Inspector");
    TimeGUI::Separator();

    TimeGUI::Text("Asset: %s", tab.AssetPath.c_str());
    TimeGUI::Text("Entry State ID: %llu", static_cast<unsigned long long>(asset.EntryStateID));
    TimeGUI::Separator();

    if (m_SelectedStateID != 0)
    {
        DialogueState *st = asset.FindState(m_SelectedStateID);
        if (st)
        {
            const DialogueAuthor *author = asset.FindAuthor(st->AuthorID);
            TimeGUI::Text("Selected State #%llu", static_cast<unsigned long long>(st->StateID));
            TimeGUI::Text("Speaker: %s", author ? author->DisplayName.c_str() : "Unknown");
            TimeGUI::TextWrapped("Text: %s", st->Text.c_str());
            TimeGUI::Text("Branches: %zu", st->Branches.Size());
            return;
        }
    }

    if (m_SelectedAuthorID != 0)
    {
        DialogueAuthor *author = asset.FindAuthor(m_SelectedAuthorID);
        if (author)
        {
            TimeGUI::Text("Selected Author #%llu", static_cast<unsigned long long>(author->AuthorID));
            TimeGUI::Text("Name: %s", author->DisplayName.c_str());
            TimeGUI::Text("Tag: %s", author->Tag.c_str());
            return;
        }
    }

    TimeGUI::TextDisabled("Select an author or state to inspect.");
}

TE_REGISTER_ASSET_EDITOR(DialogueAssetEditor);
