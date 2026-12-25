#include "Editor/DialogueAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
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

    TERef<DialogueAsset> asset = tab.LoadedAsset ? CreateRef<DialogueAsset>() : nullptr;
    if (tab.LoadedAsset && tab.LoadedAsset->GetType() == "Dialogue")
    {
        asset->LoadFromPath(tab.AssetPath);
        tab.LoadedAsset = asset;
    }
    if (!asset)
    {
        asset = CreateRef<DialogueAsset>();
        asset->LoadFromPath(tab.AssetPath);
        tab.LoadedAsset = asset;
    }

    m_Assets[tab.AssetPath] = asset;
    return asset;
}

Asset *DialogueAssetEditor::GetClassDefaultsAsset(EditorTab &tab)
{
    TERef<DialogueAsset> asset = GetOrCreateAsset(tab);
    return asset.get();
}

bool DialogueAssetEditor::LoadSource(EditorTab &tab, TEString &outSource)
{
    TERef<DialogueAsset> asset = GetOrCreateAsset(tab);
    if (!asset)
        return false;
    outSource = asset->SerializeToText();
    return true;
}

bool DialogueAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    TERef<DialogueAsset> asset = GetOrCreateAsset(tab);
    if (!asset)
        return false;
    if (!asset->DeserializeFromText(source))
        return false;
    return asset->SaveToPath(tab.AssetPath);
}

void DialogueAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    TERef<DialogueAsset> asset = GetOrCreateAsset(tab);
    if (!asset)
        return;

    TimeGUI::Text("Preview Simulator (Isolated)");
    TimeGUI::Separator();

    if (TimeGUI::Button("Execute"))
    {
        m_PreviewLog.Clear();
        m_PreviewRunner.Execute(asset);
        m_PreviewLog.Add("Executed from EntryState.");
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Stop"))
    {
        m_PreviewRunner.Stop();
        m_PreviewLog.Add("Stopped.");
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Restart"))
    {
        m_PreviewRunner.Restart();
        m_PreviewLog.Add("Restarted.");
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
                m_PreviewLog.Add("Selected branch: " + br.Label);
            }
        }
    }
    else
    {
        TimeGUI::Text("Status: Not running.");
    }
}

TE_REGISTER_ASSET_EDITOR(DialogueAssetEditor);
