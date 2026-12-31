#include "AssetEditorRegistry.hpp"
#include "AssetWorld.hpp"
#include "Core/DialogueAsset.hpp"
#include "Core/DialogueFSMRunner.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"

struct DialogueVariableEntry
{
    TEString Name;
    TEString TypeName = "float";
};

struct DialogueTabState
{
    TERef<DialogueAsset> Asset;
    uint64_t SelectedAuthorID = 0;
    uint64_t SelectedStateID = 0;
    TEString NewVarName = "NewParam";
    int32_t NewVarTypeIdx = 0;
    TEArray<DialogueVariableEntry> Variables;
    DialogueFSMRunner PreviewRunner;
    TEArray<TEString> OutputLog;
};

static TEMap<TEString, TERef<DialogueTabState>> &GetDialogueTabStates()
{
    static TEMap<TEString, TERef<DialogueTabState>> s_States;
    return s_States;
}

static void DialogueAppendLog(DialogueTabState &st, const TEString &message) { st.OutputLog.Add(message); }

static DialogueTabState &GetOrCreateDialogueTabState(AssetEditorTabComponent &tab)
{
    TEMap<TEString, TERef<DialogueTabState>> &map = GetDialogueTabStates();
    TERef<DialogueTabState> *found = map.Find(tab.AssetPath);
    if (found && *found && (*found)->Asset)
        return **found;

    TERef<DialogueTabState> st = CreateRef<DialogueTabState>();
    st->Asset = CreateRef<DialogueAsset>();
    if (st->Asset->LoadFromPath(tab.AssetPath))
        DialogueAppendLog(*st, "Loaded Dialogue asset: " + st->Asset->DialogueName);
    else
        DialogueAppendLog(*st, "Failed to load Dialogue asset: " + tab.AssetPath);

    if (tab.LoadedAssetHandle != 0)
        AssetWorld::Get().SetPayloadRef<DialogueAsset>(tab.LoadedAssetHandle, st->Asset);

    if (st->Asset->States.Size() > 0 && st->SelectedStateID == 0)
        st->SelectedStateID = st->Asset->States[0].StateID;
    if (st->Asset->Authors.Size() > 0 && st->SelectedAuthorID == 0)
        st->SelectedAuthorID = st->Asset->Authors[0].AuthorID;

    map[tab.AssetPath] = st;
    return *st;
}

static void DialogueDrawVariablesPanel(DialogueTabState &st)
{
    TimeGUI::Text("Variables");
    TimeGUI::Separator();

    TEArray<TEString> varTypes = {"float", "int", "bool", "String"};
    TimeGUI::InputText("##NewVarName", st.NewVarName);
    TimeGUI::Combo("##NewVarType", &st.NewVarTypeIdx, varTypes);

    if (TimeGUI::Button("+ Add"))
    {
        DialogueVariableEntry entry;
        entry.Name = st.NewVarName;
        entry.TypeName = varTypes[Clamp(st.NewVarTypeIdx, 0, 3)];
        if (!entry.Name.IsEmpty())
        {
            st.Variables.Add(entry);
            DialogueAppendLog(st, "Added variable: " + entry.Name + " (" + entry.TypeName + ")");
        }
    }

    TimeGUI::Separator();
    if (st.Variables.Size() == 0)
    {
        TimeGUI::TextMuted("No variables yet.");
        return;
    }

    for (size_t i = 0; i < st.Variables.Size(); ++i)
        TimeGUI::Text(st.Variables[i].Name + " : " + st.Variables[i].TypeName);
}

static void DialogueDrawStateManagerPanel(AssetEditorTabComponent &tab, DialogueTabState &st, DialogueAsset &asset)
{
    TimeGUI::Text("State Manager  |  " + asset.DialogueName);
    TimeGUI::Separator();

    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("+ Author"))
    {
        DialogueAuthor &a = asset.AddAuthor("New Speaker", "NPC");
        st.SelectedAuthorID = a.AuthorID;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        DialogueAppendLog(st, "Added Author #" + TEString::FromUInt64(a.AuthorID));
    }
    if (TimeGUI::Button("+ State"))
    {
        uint64_t authorID = asset.Authors.Size() > 0 ? asset.Authors[0].AuthorID : 0;
        DialogueState &node = asset.AddState(authorID, "New dialogue line...");
        st.SelectedStateID = node.StateID;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        DialogueAppendLog(st, "Added State #" + TEString::FromUInt64(node.StateID));
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();
    TimeGUI::Text(TEString::Format("Authors (%zu)", asset.Authors.Size()));
    for (size_t i = 0; i < asset.Authors.Size(); ++i)
    {
        const DialogueAuthor &author = asset.Authors[i];
        TEString label = "[" + TEString::FromUInt64(author.AuthorID) + "] " + author.DisplayName +
                         " (" + author.Tag + ")";
        bool selected = (st.SelectedAuthorID == author.AuthorID);
        if (TimeGUI::Selectable(label, selected))
        {
            st.SelectedAuthorID = author.AuthorID;
            st.SelectedStateID = 0;
        }
    }

    TimeGUI::Separator();
    TimeGUI::Text(TEString::Format("States (%zu)", asset.States.Size()));
    for (size_t i = 0; i < asset.States.Size(); ++i)
    {
        const DialogueState &node = asset.States[i];
        const DialogueAuthor *author = asset.FindAuthor(node.AuthorID);
        TEString label = "State " + TEString::FromUInt64(node.StateID) + " [" +
                         (author ? author->DisplayName : TEString("Unknown")) + "]";
        bool selected = (st.SelectedStateID == node.StateID);
        if (TimeGUI::Selectable(label, selected))
        {
            st.SelectedStateID = node.StateID;
            st.SelectedAuthorID = 0;
        }
        TimeGUI::TextMuted("    " + node.Text);
        for (size_t b = 0; b < node.Branches.Size(); ++b)
        {
            const DialogueBranch &br = node.Branches[b];
            TimeGUI::Text(TEString::Format("      -> [%s] %s (State %llu)",
                                           br.InputAction.c_str(),
                                           br.Label.c_str(),
                                           static_cast<unsigned long long>(br.TargetStateID)));
        }
    }
}

static void DialogueDrawOutputLogPanel(DialogueTabState &st)
{
    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Output Log");
    if (TimeGUI::Button("Clear"))
        st.OutputLog.Clear();
    TimeGUI::EndRow();
    TimeGUI::Separator();

    if (st.OutputLog.Size() == 0)
    {
        TimeGUI::TextMuted("No log messages.");
        return;
    }

    for (size_t i = 0; i < st.OutputLog.Size(); ++i)
        TimeGUI::Text(st.OutputLog[i]);
}

static void DialogueDrawPreviewPanel(DialogueTabState &st, TERef<DialogueAsset> asset)
{
    TimeGUI::Text("Preview Simulator (Isolated)");
    TimeGUI::Separator();

    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Execute"))
    {
        st.PreviewRunner.Execute(asset);
        DialogueAppendLog(st, "Preview: Executed from EntryState #" + TEString::FromUInt64(asset->EntryStateID));
    }
    if (TimeGUI::Button("Stop"))
    {
        st.PreviewRunner.Stop();
        DialogueAppendLog(st, "Preview: Stopped.");
    }
    if (TimeGUI::Button("Restart"))
    {
        st.PreviewRunner.Restart();
        DialogueAppendLog(st, "Preview: Restarted.");
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();
    if (st.PreviewRunner.IsRunning())
    {
        const DialogueAuthor *author = st.PreviewRunner.GetCurrentAuthor();
        const DialogueState *curState = st.PreviewRunner.GetCurrentState();
        TimeGUI::Text("Speaker: " + (author ? author->DisplayName : TEString("Unknown")));
        if (curState)
            TimeGUI::Text(curState->Text);

        TEArray<DialogueBranch> branches = st.PreviewRunner.GetAvailableBranches();
        for (size_t i = 0; i < branches.Size(); ++i)
        {
            const DialogueBranch &br = branches[i];
            TEString btnLabel = "[" + br.InputAction + "] " + br.Label;
            if (TimeGUI::Button(btnLabel))
            {
                st.PreviewRunner.SelectBranch(br.BranchID);
                DialogueAppendLog(st, "Preview: Selected branch '" + br.Label + "'");
            }
        }
    }
    else
    {
        TimeGUI::Text("Status: Not running.");
    }
}

static TEString MakeDialogueRelativeLabel(const TEString &fullPath)
{
    TEString norm = fullPath.Replace("\\", "/");
    TEString projDir = Project::GetProjectDirectory().Replace("\\", "/");
    if (!projDir.IsEmpty() && !projDir.EndsWith("/"))
        projDir += "/";
    if (!projDir.IsEmpty() && norm.StartsWith(projDir, ESearchCase::IgnoreCase))
        return norm.Substr(projDir.Length());
    return norm.GetFilename();
}

static void DialogueDrawInspectorPanel(AssetEditorTabComponent &tab, DialogueTabState &st, DialogueAsset &asset)
{
    TimeGUI::Text("Dialogue Inspector");
    TimeGUI::Separator();

    TimeGUI::TextMuted("Asset: " + MakeDialogueRelativeLabel(tab.AssetPath));
    bool dirty = false;

    if (st.SelectedStateID != 0)
    {
        DialogueState *node = asset.FindState(st.SelectedStateID);
        if (node)
        {
            TimeGUI::Text(TEString::Format("State #%llu", static_cast<unsigned long long>(node->StateID)));
            bool isEntry = (asset.EntryStateID == node->StateID);
            if (TimeGUI::Checkbox("Entry State##DlgEntry", &isEntry))
            {
                asset.EntryStateID = isEntry ? node->StateID : 0;
                dirty = true;
            }

            // Speaker dropdown from Authors
            TEArray<TEString> authorNames;
            TEArray<uint64_t> authorIds;
            int32 curAuthorIdx = 0;
            for (size_t i = 0; i < asset.Authors.Size(); ++i)
            {
                authorNames.Add(asset.Authors[i].DisplayName);
                authorIds.Add(asset.Authors[i].AuthorID);
                if (asset.Authors[i].AuthorID == node->AuthorID)
                    curAuthorIdx = static_cast<int32>(i);
            }
            if (!authorNames.IsEmpty() && TimeGUI::Combo("Speaker##DlgSpeaker", &curAuthorIdx, authorNames))
            {
                if (curAuthorIdx >= 0 && static_cast<size_t>(curAuthorIdx) < authorIds.Num())
                {
                    node->AuthorID = authorIds[static_cast<size_t>(curAuthorIdx)];
                    dirty = true;
                }
            }

            TimeGUI::TextMuted("Dialogue Text:");
            if (TimeGUI::InputTextMultiline("##DlgStateText", node->Text, TEVector2(Max(120.0f, TimeGUI::GetAvailableRegion().x - 4.0f), 72.0f)))
                dirty = true;

            TimeGUI::Separator();
            TimeGUI::BeginRow(6.0f);
            TimeGUI::Text(TEString::Format("Branches (%zu)", node->Branches.Size()));
            if (EditorUtils::SuccessIconButton("Add##DlgAddBr", "UI/AddIcon", TEVector2(62.0f, 22.0f)))
            {
                DialogueBranch br;
                br.BranchID = static_cast<uint64_t>(node->Branches.Size() + 1);
                br.Label = "Choice";
                br.InputAction = "Confirm";
                br.TargetStateID = node->StateID;
                node->Branches.Add(br);
                dirty = true;
            }
            TimeGUI::EndRow();

            TEArray<TEString> stateLabels;
            TEArray<uint64_t> stateIds;
            for (size_t s = 0; s < asset.States.Size(); ++s)
            {
                stateLabels.Add(TEString::Format("#%llu", static_cast<unsigned long long>(asset.States[s].StateID)));
                stateIds.Add(asset.States[s].StateID);
            }

            int32 removeBranchIdx = -1;
            for (size_t b = 0; b < node->Branches.Size(); ++b)
            {
                DialogueBranch &br = node->Branches[b];
                TimeGUI::PushID(2000 + static_cast<int32>(b));
                TimeGUI::Separator();
                TimeGUI::BeginRow(4.0f);
                if (TimeGUI::InputText("Label##DlgBrLbl", br.Label, UIDimension::Px(Max(80.0f, TimeGUI::GetAvailableRegion().x - 36.0f))))
                    dirty = true;
                if (EditorUtils::DangerIconButton("##DlgBrDel", "UI/DeleteIcon", TEVector2(24.0f, 22.0f)))
                    removeBranchIdx = static_cast<int32>(b);
                TimeGUI::EndRow();
                if (TimeGUI::InputText("Input##DlgBrInp", br.InputAction))
                    dirty = true;
                int32 tgtIdx = 0;
                for (size_t s = 0; s < stateIds.Num(); ++s)
                {
                    if (stateIds[s] == br.TargetStateID)
                        tgtIdx = static_cast<int32>(s);
                }
                if (!stateLabels.IsEmpty() && TimeGUI::Combo("Target##DlgBrTgt", &tgtIdx, stateLabels))
                {
                    if (tgtIdx >= 0 && static_cast<size_t>(tgtIdx) < stateIds.Num())
                    {
                        br.TargetStateID = stateIds[static_cast<size_t>(tgtIdx)];
                        dirty = true;
                    }
                }
                TimeGUI::PopID();
            }
            if (removeBranchIdx >= 0)
            {
                node->Branches.RemoveAt(static_cast<size_t>(removeBranchIdx));
                dirty = true;
            }

            if (dirty)
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            return;
        }
    }

    if (st.SelectedAuthorID != 0)
    {
        DialogueAuthor *author = asset.FindAuthor(st.SelectedAuthorID);
        if (author)
        {
            TimeGUI::Text(TEString::Format("Author #%llu", static_cast<unsigned long long>(author->AuthorID)));
            if (TimeGUI::InputText("Display Name##DlgAuthName", author->DisplayName))
                dirty = true;
            if (TimeGUI::InputText("Tag##DlgAuthTag", author->Tag))
                dirty = true;
            if (dirty)
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            return;
        }
    }

    TimeGUI::TextMuted("Select an author or state to inspect.");
}

static void DrawDialogueEditor(AssetEditorTabComponent &tab)
{
    DialogueTabState &st = GetOrCreateDialogueTabState(tab);
    TERef<DialogueAsset> asset = st.Asset;
    if (!asset)
        return;

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 totalW = avail.x > 300.0f ? avail.x : 900.0f;
    float32 totalH = avail.y > 240.0f ? avail.y : 520.0f;

    float32 leftW = totalW * 0.22f;
    float32 rightW = totalW * 0.28f;
    float32 midW = totalW - leftW - rightW - 16.0f;
    float32 topH = totalH * 0.62f;
    float32 botH = totalH - topH - 8.0f;

    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::BeginPanel("Dialogue_LeftVars", TEVector2(leftW, totalH), true))
        DialogueDrawVariablesPanel(st);
    TimeGUI::EndPanel();

    if (TimeGUI::BeginPanel("Dialogue_MidCol", TEVector2(midW, totalH), false))
    {
        if (TimeGUI::BeginPanel("Dialogue_StateManager", TEVector2(0.0f, topH), true))
            DialogueDrawStateManagerPanel(tab, st, *asset);
        TimeGUI::EndPanel();

        if (TimeGUI::BeginPanel("Dialogue_OutputLog", TEVector2(0.0f, botH), true))
            DialogueDrawOutputLogPanel(st);
        TimeGUI::EndPanel();
    }
    TimeGUI::EndPanel();

    if (TimeGUI::BeginPanel("Dialogue_RightCol", TEVector2(rightW, totalH), false))
    {
        if (TimeGUI::BeginPanel("Dialogue_Preview", TEVector2(0.0f, topH), true))
            DialogueDrawPreviewPanel(st, asset);
        TimeGUI::EndPanel();

        if (TimeGUI::BeginPanel("Dialogue_Inspector", TEVector2(0.0f, botH), true))
            DialogueDrawInspectorPanel(tab, st, *asset);
        TimeGUI::EndPanel();
    }
    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

static AssetEditorDescriptorComponent BuildDialogueEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "Dialogue";
    desc.Extension = ".teasset";
    desc.Category = "Narrative";
    desc.Description = "Lightweight multi-author FSM dialogue asset with branching, input mapping, and TScript hooks.";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "Dialogue: " + name + "\nType: Dialogue\nEntryStateID: 1\nAuthorCount: 1\n"
               "Author: 1|Speaker|NPC|4283736319\nStateCount: 1\n"
               "State: 1|1|Hello!||\n";
    };
    desc.DrawEditorFn = &DrawDialogueEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab)
    {
        DialogueTabState &st = GetOrCreateDialogueTabState(tab);
        if (!st.Asset)
            return false;
        bool ok = st.Asset->SaveToPath(tab.AssetPath);
        DialogueAppendLog(st, ok ? "Saved: " + tab.AssetPath : "Save failed: " + tab.AssetPath);
        if (ok)
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return ok;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetDialogueTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    {
        dl.AddRectFilled(min, max, TEColor::FromRGBA8(0x33, 0x26, 0x1E, 0xFF), 6.0f);
        dl.AddRect(min, max, TEColor::FromRGBA8(0xFF, 0xA0, 0x54, 0xFF), 6.0f, 1.5f);
        float w = max.x - min.x;
        float h = max.y - min.y;
        dl.AddRectFilled(TEVector2(min.x + w * 0.2f, min.y + h * 0.25f),
                         TEVector2(max.x - w * 0.2f, max.y - h * 0.35f), TEColor::FromRGBA8(0x5E, 0x49, 0x34, 0xFF),
                         4.0f);
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(Dialogue, BuildDialogueEditorDesc)
