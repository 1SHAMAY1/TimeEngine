#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/VCSToolbarOverlay.hpp"
#include "EditorToolbarRegistry.hpp"
#include "EditorUtils.hpp"
#include "AssetRegistry.hpp"
#include "VCSManager.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_TOOLBAR_OVERLAY(VCSToolbarOverlay);

static bool s_ShowVCSModal = false;
static bool s_PendingOpenVCSModal = false;
static int s_SelectedTab = 0; // 0: Changes, 1: Branches, 2: Diff, 3: Local History
static TEString s_CommitMessage = "";
static TEString s_NewBranchName = "";
static TEString s_SelectedDiffFile = "";
static VCSFileDiff s_CurrentDiff;
static bool s_IsDiffLoading = false;

void VCSToolbarOverlay::InspectFileHistory(const TEString &filePath)
{
    s_SelectedDiffFile = filePath;
    s_SelectedTab = 3; // Switch to Local History tab
    OpenVCSModal();
}

void VCSToolbarOverlay::OpenVCSModal()
{
    s_ShowVCSModal = true;
    s_PendingOpenVCSModal = true;
    VCSManager::Get().RefreshStatus();
}

bool VCSToolbarOverlay::IsVCSModalOpen() { return s_ShowVCSModal; }

bool VCSToolbarOverlay::OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    if (shortcutId == "Editor_VCS")
    {
        OpenVCSModal();
        return true;
    }
    return false;
}

void VCSToolbarOverlay::RegisterToolbarItems(TERef<EditorLayer> editor)
{
    EditorToolbarItem item;
    item.id = "VCSButton";
    item.label = "Version Control";
    item.alignment = EditorToolbarAlignment::Right;
    item.priority = 50;
    item.width = 120.0f;
    item.onCustomRender = [this, editor]() { OnCustomRender("VCSButton", editor); };
    EditorToolbarRegistry::RegisterItem(item);
}

void VCSToolbarOverlay::OnCustomRender(const TEString &itemId, TERef<EditorLayer> editor)
{
    const VCSStatusResult &status = VCSManager::Get().GetCachedStatus();
    bool isModified = status.HasUncommittedChanges();
    bool isSyncing = VCSManager::Get().IsBusy();

    TEString branchText = status.CurrentBranch.IsEmpty() ? "No VCS" : status.CurrentBranch;
    if (status.AheadCount > 0 || status.BehindCount > 0)
    {
        branchText += " (";
        if (status.AheadCount > 0)
            branchText += "^" + TEString::FromInt(status.AheadCount);
        if (status.BehindCount > 0)
            branchText += " v" + TEString::FromInt(status.BehindCount);
        branchText += ")";
    }

    float btnWidth = 130.0f;
    float btnHeight = 30.0f;

    if (isModified)
    {
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.20f, 0.18f, 0.14f, 0.95f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.28f, 0.24f, 0.18f, 1.0f));
    }
    else
    {
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.13f, 0.15f, 0.18f, 0.90f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.19f, 0.22f, 0.27f, 1.0f));
    }

    TEVector2 btnScreenPos = TimeGUI::GetCursorScreenPos();
    bool clicked = TimeGUI::Button("##VCSButton", TEVector2(btnWidth, btnHeight));
    TimeGUI::PopStyleColor(2);

    // Draw procedural VCS Icon
    float iconSize = 20.0f;
    TEVector2 iconMin(btnScreenPos.x + 6.0f, btnScreenPos.y + (btnHeight - iconSize) * 0.5f);
    TEVector2 iconMax(iconMin.x + iconSize, iconMin.y + iconSize);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    EditorUtils::DrawVCSIcon(dl, iconMin, iconMax, isModified, isSyncing);

    // Draw Branch Name Text
    TEVector2 textPos(iconMax.x + 6.0f, btnScreenPos.y + 6.0f);
    dl.AddText(textPos, 0xFFE0E0E0, branchText.c_str());

    if (TimeGUI::IsItemHovered())
    {
        TEString tooltip = "Version Control: " + branchText;
        if (isModified)
            tooltip +=
                "\n• " + TEString::FromInt(static_cast<int>(status.ChangedFiles.Num())) + " uncommitted change(s)";
        if (isSyncing)
            tooltip += "\n• Operation in progress...";
        tooltip += "\nClick to open Version Control overlay.";
        TimeGUI::SetTooltip(tooltip.c_str());
    }

    if (clicked)
    {
        OpenVCSModal();
    }

    DrawVCSModal();
}

void VCSToolbarOverlay::DrawVCSModal()
{
    if (s_PendingOpenVCSModal)
    {
        TimeGUI::OpenPopup("Version Control Workspace");
        s_PendingOpenVCSModal = false;
    }

    TimeGUI::SetNextWindowSize(TEVector2(1200.0f, 820.0f), TimeGUICond_Appearing);
    if (TimeGUI::BeginPopupModal("Version Control Workspace", &s_ShowVCSModal, TimeGUIWindowFlags_None))
    {
        VCSManager &mgr = VCSManager::Get();
        const VCSStatusResult &status = mgr.GetCachedStatus();
        IVCSProvider *activeProvider = mgr.GetActiveProvider();

        // Top Header Bar
        TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "VCS Provider: %s",
                             activeProvider ? activeProvider->GetProviderName().c_str() : "None (Local Only)");
        TimeGUI::SameLine();
        TimeGUI::Text("| Branch: %s",
                      status.CurrentBranch.IsEmpty() ? "detached / none" : status.CurrentBranch.c_str());

        TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 250.0f);
        if (TimeGUI::Button("Fetch", TEVector2(70.0f, 26.0f)))
        {
            mgr.Fetch();
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("Pull", TEVector2(70.0f, 26.0f)))
        {
            mgr.Pull();
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("Push", TEVector2(70.0f, 26.0f)))
        {
            mgr.Push();
        }

        TimeGUI::Separator();

        // Workspace Tabs
        if (TimeGUI::Button("Changes & Staging", TEVector2(160.0f, 28.0f)))
            s_SelectedTab = 0;
        TimeGUI::SameLine();
        if (TimeGUI::Button("Branches", TEVector2(120.0f, 28.0f)))
            s_SelectedTab = 1;
        TimeGUI::SameLine();
        if (TimeGUI::Button("Diff Viewer", TEVector2(130.0f, 28.0f)))
            s_SelectedTab = 2;
        TimeGUI::SameLine();
        if (TimeGUI::Button("Local History", TEVector2(140.0f, 28.0f)))
            s_SelectedTab = 3;

        TimeGUI::Separator();

        if (!status.IsRepository)
        {
            TimeGUI::Spacing();
            TimeGUI::TextColored(TEVector4(0.9f, 0.7f, 0.2f, 1.0f),
                                 "No version control repository detected in this project directory:");
            TimeGUI::TextDisabled("%s",
                                  mgr.GetProjectRoot().IsEmpty() ? "No active project" : mgr.GetProjectRoot().c_str());
            TimeGUI::Spacing();

            auto providers = mgr.GetAvailableProviders();
            if (providers.Num() > 0)
            {
                TimeGUI::Text("Initialize version control for this project:");
                for (size_t p = 0; p < providers.Num(); ++p)
                {
                    IVCSProvider *prov = providers[p].Get();
                    if (!prov || !prov->IsInstalled())
                        continue;

                    TEString btnLabel = "Initialize " + prov->GetProviderName() + " Repository";
                    if (TimeGUI::Button(btnLabel.c_str(), TEVector2(260.0f, 34.0f)))
                    {
                        mgr.InitializeRepository(prov->GetType());
                    }
                    TimeGUI::SameLine();
                }
                TimeGUI::NewLine();
            }
            TimeGUI::Spacing();
            TimeGUI::Separator();
        }

        if (s_SelectedTab == 0) // Changes & Staging
        {
            TimeGUI::Columns(2, "VCSChangesColumns", true);

            TimeGUI::Text("Changed Files (%d):", static_cast<int>(status.ChangedFiles.Num()));
            float availableListHeight = TimeGUI::GetContentRegionAvail().y - 85.0f;
            if (availableListHeight < 200.0f)
                availableListHeight = 200.0f;
            TimeGUI::BeginChild("FileListRegion", TEVector2(0.0f, availableListHeight), true);

            for (size_t i = 0; i < status.ChangedFiles.Num(); ++i)
            {
                const VCSFileItem &item = status.ChangedFiles[i];
                bool staged = item.IsStaged;
                TimeGUI::PushID(static_cast<int>(i));

                if (TimeGUI::Checkbox("##staged", &staged))
                {
                    TEArray<TEString> paths;
                    paths.Add(item.RelativePath);
                    if (staged)
                        mgr.StageFiles(paths);
                    else
                        mgr.UnstageFiles(paths);
                }

                TimeGUI::SameLine();
                TEVector4 statusColor = TEVector4(0.8f, 0.8f, 0.8f, 1.0f);
                const char *tag = "[M]";
                if (item.WorkingStatus == EVCSFileStatus::Added || item.StagedStatus == EVCSFileStatus::Added)
                {
                    tag = "[A]";
                    statusColor = TEVector4(0.4f, 0.9f, 0.4f, 1.0f);
                }
                else if (item.WorkingStatus == EVCSFileStatus::Deleted || item.StagedStatus == EVCSFileStatus::Deleted)
                {
                    tag = "[D]";
                    statusColor = TEVector4(0.9f, 0.4f, 0.4f, 1.0f);
                }
                else if (item.WorkingStatus == EVCSFileStatus::Untracked)
                {
                    tag = "[?]";
                    statusColor = TEVector4(0.9f, 0.7f, 0.2f, 1.0f);
                }
                else if (item.IsConflicted)
                {
                    tag = "[!]";
                    statusColor = TEVector4(1.0f, 0.2f, 0.2f, 1.0f);
                }

                TimeGUI::TextColored(statusColor, "%s", tag);
                TimeGUI::SameLine();

                if (TimeGUI::Selectable(item.RelativePath.c_str(), s_SelectedDiffFile == item.RelativePath))
                {
                    s_SelectedDiffFile = item.RelativePath;
                    s_SelectedTab = 2; // Jump to diff
                    if (activeProvider)
                    {
                        s_IsDiffLoading = true;
                        activeProvider->GetDiffAsync(mgr.GetProjectRoot(), item.RelativePath, item.IsStaged,
                                                     [](const TEResult<VCSFileDiff, TEString> &res)
                                                     {
                                                         s_IsDiffLoading = false;
                                                         if (res.IsOk())
                                                             s_CurrentDiff = res.Unwrap();
                                                     });
                    }
                }

                TimeGUI::PopID();
            }
            TimeGUI::EndChild();

            TimeGUI::Spacing();
            if (TimeGUI::Button("Stage All", TEVector2(110.0f, 28.0f)))
                mgr.StageAll();
            TimeGUI::SameLine();
            if (TimeGUI::Button("Refresh", TEVector2(100.0f, 28.0f)))
                mgr.RefreshStatus();

            TimeGUI::NextColumn();

            TimeGUI::Text("Commit Message:");
            TimeGUI::InputTextMultiline("##CommitMessage", s_CommitMessage, TEVector2(-1.0f, 440.0f));

            TimeGUI::Spacing();
            if (TimeGUI::Button("Commit", TEVector2(120.0f, 30.0f)))
            {
                if (!s_CommitMessage.IsEmpty())
                {
                    mgr.Commit(s_CommitMessage,
                               [](bool ok, const TEString &err)
                               {
                                   if (ok)
                                       s_CommitMessage = "";
                               });
                }
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("Commit & Push", TEVector2(140.0f, 30.0f)))
            {
                if (!s_CommitMessage.IsEmpty())
                {
                    mgr.Commit(s_CommitMessage,
                               [&mgr](bool ok, const TEString &err)
                               {
                                   if (ok)
                                   {
                                       s_CommitMessage = "";
                                       mgr.Push();
                                   }
                               });
                }
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("Stash", TEVector2(90.0f, 30.0f)))
            {
                mgr.StashSave(s_CommitMessage);
            }

            TimeGUI::Columns(1);
        }
        else if (s_SelectedTab == 1) // Branches
        {
            TimeGUI::Text("Create New Branch:");
            TimeGUI::InputText("##NewBranchName", s_NewBranchName);
            TimeGUI::SameLine();
            if (TimeGUI::Button("Create & Switch", TEVector2(150.0f, 26.0f)))
            {
                if (!s_NewBranchName.IsEmpty())
                {
                    mgr.CreateBranch(s_NewBranchName);
                    s_NewBranchName = "";
                }
            }

            TimeGUI::Separator();
            TimeGUI::Text("Current Branch: %s", status.CurrentBranch.c_str());
            TimeGUI::Text("Tracking Remote: %s",
                          status.UpstreamBranch.IsEmpty() ? "None" : status.UpstreamBranch.c_str());
        }
        else if (s_SelectedTab == 2) // Diff Viewer
        {
            TimeGUI::Text("Diff for: %s",
                          s_SelectedDiffFile.IsEmpty() ? "No file selected" : s_SelectedDiffFile.c_str());
            TimeGUI::BeginChild("DiffViewerRegion", TEVector2(0.0f, 500.0f), true);

            if (s_IsDiffLoading)
            {
                TimeGUI::Text("Computing diff...");
            }
            else if (s_CurrentDiff.Hunks.Num() == 0)
            {
                TimeGUI::TextColored(TEVector4(0.6f, 0.6f, 0.6f, 1.0f),
                                     "No differences to display or file is unchanged.");
            }
            else
            {
                for (size_t h = 0; h < s_CurrentDiff.Hunks.Num(); ++h)
                {
                    const VCSDiffHunk &hunk = s_CurrentDiff.Hunks[h];
                    TimeGUI::TextColored(TEVector4(0.4f, 0.7f, 1.0f, 1.0f), "%s", hunk.Header.c_str());

                    for (size_t l = 0; l < hunk.Lines.Num(); ++l)
                    {
                        const VCSDiffLine &line = hunk.Lines[l];
                        if (line.Type == EVCSDiffLineType::Addition)
                        {
                            TimeGUI::TextColored(TEVector4(0.3f, 0.9f, 0.3f, 1.0f), "+ %4d | %s", line.NewLineNumber,
                                                 line.Content.c_str());
                        }
                        else if (line.Type == EVCSDiffLineType::Deletion)
                        {
                            TimeGUI::TextColored(TEVector4(0.9f, 0.3f, 0.3f, 1.0f), "- %4d | %s", line.OldLineNumber,
                                                 line.Content.c_str());
                        }
                        else
                        {
                            TimeGUI::Text("  %4d | %s", line.NewLineNumber, line.Content.c_str());
                        }
                    }
                }
            }

            TimeGUI::EndChild();
        }
        else if (s_SelectedTab == 3) // Local History
        {
            TimeGUI::Text("Local History Snapshots (.te/history/)");
            TimeGUI::TextColored(TEVector4(0.7f, 0.7f, 0.7f, 1.0f),
                                 "Automatic snapshots captured on every save and background timer.");
            TimeGUI::Spacing();

            // Target File Dropdown Selector (Lists all registered project assets)
            TimeGUI::Text("Target File:");
            TimeGUI::SameLine();
            TEString currentDisplay =
                s_SelectedDiffFile.IsEmpty() ? "[Select an Asset to Inspect History]" : s_SelectedDiffFile;
            TimeGUI::SetNextItemWidth(520.0f);
            if (TimeGUI::BeginCombo("##LocalHistoryTargetCombo", currentDisplay.c_str()))
            {
                auto allAssets = AssetRegistry::GetAllAssets();
                for (const auto &pair : allAssets)
                {
                    TEString relPath = pair.Value;
                    bool isSelected = (s_SelectedDiffFile == relPath);
                    if (TimeGUI::Selectable(relPath.c_str(), isSelected))
                    {
                        s_SelectedDiffFile = relPath;
                    }
                }
                TimeGUI::EndCombo();
            }
            TimeGUI::Separator();

            TEArray<LocalSnapshotEntry> snapshots = mgr.GetLocalHistory().GetFileHistory(s_SelectedDiffFile);
            TimeGUI::BeginChild("LocalHistoryRegion", TEVector2(0.0f, 440.0f), true);

            if (s_SelectedDiffFile.IsEmpty())
            {
                TimeGUI::Text("Select a file from Changes or Content Browser to inspect its local shadow timeline.");
            }
            else if (snapshots.Num() == 0)
            {
                TimeGUI::Text("No local snapshots recorded yet for %s.", s_SelectedDiffFile.c_str());
            }
            else
            {
                for (size_t i = 0; i < snapshots.Num(); ++i)
                {
                    const LocalSnapshotEntry &entry = snapshots[i];
                    TimeGUI::PushID(static_cast<int>(i));

                    TimeGUI::Text("[%s] %s (%s bytes)", entry.SnapshotId.c_str(), entry.Label.c_str(),
                                  TEString::FromInt64(static_cast<int64_t>(entry.FileSizeBytes)).c_str());
                    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 170.0f);

                    if (TimeGUI::Button("Restore", TEVector2(80.0f, 24.0f)))
                    {
                        mgr.GetLocalHistory().RestoreSnapshot(entry);
                        mgr.RefreshStatus();
                    }

                    TimeGUI::PopID();
                }
            }

            TimeGUI::EndChild();

            TimeGUI::Spacing();
            if (TimeGUI::Button("Prune Old Snapshots (30 Days)", TEVector2(240.0f, 28.0f)))
            {
                mgr.GetLocalHistory().PruneHistory(30, 50);
            }
        }

        TimeGUI::Spacing();
        TimeGUI::Separator();
        if (TimeGUI::Button("Close", TEVector2(110.0f, 28.0f)))
        {
            s_ShowVCSModal = false;
            TimeGUI::CloseCurrentPopup();
        }

        TimeGUI::EndPopup();
    }
}
