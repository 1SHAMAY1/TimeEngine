#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/VCSToolbarOverlay.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "AssetRegistry.hpp"
#include "VCSManager.hpp"
#include "LocalHistoryManager.hpp"
#include "Layers/EditorLayer.hpp"
#include "Scene.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

// Tab indices: 0=Changes, 1=Commit Log, 2=Branches, 3=Diff Viewer, 4=Local History
static bool s_ShowVCSModal = false;
static int s_SelectedTab = 0;
static TEString s_CommitMessage = "";
static TEString s_NewBranchName = "";
static TEString s_SelectedDiffFile = "";
static bool s_SelectedDiffStaged = false;
static bool s_LocalHistoryTrackedOnly = false;
static TEString s_PendingDiscardFile = "";
static VCSFileDiff s_SnapshotDiff;
static TEString s_SnapshotDiffLabel = "";

static bool IsGitInstalledCached()
{
    const auto providers = VCSManager::Get().GetAvailableProviders();
    for (size_t i = 0; i < providers.Num(); ++i)
    {
        if (providers[i] && providers[i]->GetType() == EVCSProviderType::Git)
            return providers[i]->IsInstalled();
    }
    return false;
}

static void MaybeReloadActiveScene(const TEString &relOrAbsPath)
{
    EditorLayer *editor = EditorLayer::GetActive();
    if (!editor || editor->GetSceneState() != EditorLayer::SceneState::Edit)
        return;

    TERef<Scene> activeScene = editor->GetActiveScene();
    if (!activeScene)
        return;

    const TEString activePath = LocalHistoryManager::Get().NormalizeRelativePath(activeScene->GetAssetPath());
    const TEString targetPath = LocalHistoryManager::Get().NormalizeRelativePath(relOrAbsPath);
    if (!activePath.IsEmpty() && activePath.Equals(targetPath, ESearchCase::IgnoreCase))
    {
        const TEString absPath = activeScene->GetAssetPath();
        editor->ReloadSceneFromDisk(absPath);
    }
}

static void RenderDiffLines(const VCSFileDiff &diff, const UITheme &theme)
{
    if (diff.IsBinary)
    {
        TimeGUI::TextMuted("Binary file - inline text diff preview is not available.");
        return;
    }
    if (diff.Hunks.IsEmpty())
    {
        TimeGUI::TextMuted("No differences to display or file is unchanged.");
        return;
    }

    for (size_t h = 0; h < diff.Hunks.Num(); ++h)
    {
        const VCSDiffHunk &hunk = diff.Hunks[h];
        TimeGUI::TextColored(theme.Accent, hunk.Header);

        for (size_t l = 0; l < hunk.Lines.Num(); ++l)
        {
            const VCSDiffLine &line = hunk.Lines[l];
            if (line.Type == EVCSDiffLineType::Addition)
            {
                TimeGUI::TextColored(theme.Success,
                                     "+ " + TEString::FromInt(line.NewLineNumber) + " | " + line.Content);
            }
            else if (line.Type == EVCSDiffLineType::Deletion)
            {
                TimeGUI::TextColored(theme.Error, "- " + TEString::FromInt(line.OldLineNumber) + " | " + line.Content);
            }
            else
            {
                TimeGUI::Text("  " + TEString::FromInt(line.NewLineNumber) + " | " + line.Content);
            }
        }
    }
}

static bool DrawTabButton(const TEString &label, int tabIndex, float width)
{
    ButtonConfig cfg;
    cfg.Width = UIDimension::Px(width);
    cfg.Height = UIDimension::Px(28.0f);
    cfg.Primary = (s_SelectedTab == tabIndex);
    if (TimeGUI::Button(label, cfg))
    {
        s_SelectedTab = tabIndex;
        return true;
    }
    return false;
}

void VCSToolbarOverlay::InspectFileHistory(const TEString &filePath)
{
    s_SelectedDiffFile = LocalHistoryManager::Get().NormalizeRelativePath(filePath);
    s_SnapshotDiff = VCSFileDiff();
    s_SnapshotDiffLabel.Clear();
    s_SelectedTab = 4; // Local History tab
    OpenVCSModal();
}

void VCSToolbarOverlay::OpenVCSModal()
{
    s_ShowVCSModal = true;
    VCSManager &mgr = VCSManager::Get();
    mgr.RefreshStatus();
    if (mgr.GetActiveProvider())
    {
        if (s_SelectedTab == 1)
            mgr.RefreshLog();
        else if (s_SelectedTab == 2 && mgr.GetActiveProvider()->SupportsBranches())
            mgr.RefreshBranches();
    }
}

bool VCSToolbarOverlay::IsVCSModalOpen() { return s_ShowVCSModal; }

static void RenderVCSToolbarButton();

static bool HandleVCSShortcut(const TEString &shortcutId, TERef<EditorLayer> /*editor*/)
{
    if (shortcutId == "Editor_VCS")
    {
        VCSToolbarOverlay::OpenVCSModal();
        return true;
    }
    return false;
}

static EditorSessionContributorDesc BuildVCSContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Toolbar.VCS";
    desc.OnAttachFn = [](TERef<EditorLayer>)
    {
        EditorCommandComponent cmd;
        cmd.ID = "VCSButton";
        cmd.Label = "Version Control";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarRight;
        place.Priority = 50;
        place.Width = 130.0f;
        place.CustomDrawFn = RenderVCSToolbarButton;
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    desc.OnShortcutFn = HandleVCSShortcut;
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(VCSToolbar, BuildVCSContributor);

static void RenderVCSToolbarButton()
{
    VCSManager &mgr = VCSManager::Get();
    const VCSStatusResult &status = mgr.GetCachedStatus();
    const bool isModified = status.HasUncommittedChanges();
    const bool isSyncing = mgr.IsBusy();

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

    const float btnWidth = 130.0f;
    const float btnHeight = 30.0f;

    bool clicked = TimeGUI::Button("##VCSButton", TEVector2(btnWidth, btnHeight));
    const TEVector4 btnRect = TimeGUI::GetItemRect();

    const float iconSize = 20.0f;
    const TEVector2 iconMin(btnRect.x + 6.0f, btnRect.y + (btnHeight - iconSize) * 0.5f);
    const TEVector2 iconMax(iconMin.x + iconSize, iconMin.y + iconSize);
    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    EditorUtils::DrawVCSIcon(dl, iconMin, iconMax, isModified, isSyncing);

    dl.AddText(TEVector2(iconMax.x + 6.0f, btnRect.y + 6.0f), branchText, TEColor(0.88f, 0.88f, 0.88f, 1.0f));

    if (TimeGUI::IsItemHovered())
    {
        TEString tooltip = "Version Control: " + branchText;
        if (isModified)
            tooltip +=
                "\n- " + TEString::FromInt(static_cast<int>(status.ChangedFiles.Num())) + " uncommitted change(s)";
        if (isSyncing)
            tooltip += "\n- " + mgr.GetCurrentOperationName() + "...";
        tooltip += "\nClick (or Ctrl+Shift+V) to open Version Control workspace.";
        TimeGUI::BeginTooltip();
        TimeGUI::Text(tooltip);
        TimeGUI::EndTooltip();
    }

    if (clicked)
        VCSToolbarOverlay::OpenVCSModal();
}

void VCSToolbarOverlay::DrawVCSModal()
{
    if (!s_ShowVCSModal)
        return;

    const TEVector2 disp = TimeGUI::GetDisplaySize();
    const float modalW = Min(1200.0f, Max(720.0f, disp.x - 40.0f));
    const float modalH = Min(740.0f, Max(500.0f, disp.y - 40.0f));
    if (TimeGUI::BeginModal("Version Control Workspace", &s_ShowVCSModal, TEVector2(modalW, modalH)))
    {
        const UITheme theme = TimeGUI::GetTheme();
        VCSManager &mgr = VCSManager::Get();
        const VCSStatusResult &status = mgr.GetCachedStatus();
        IVCSProvider *activeProvider = mgr.GetActiveProvider();
        const bool isBusy = mgr.IsBusy();
        const bool supportsRemotes = activeProvider && activeProvider->SupportsRemotes();
        const bool supportsBranches = activeProvider && activeProvider->SupportsBranches();
        const bool supportsStash = activeProvider && activeProvider->SupportsStash();
        const bool isLocalVCS = (activeProvider && activeProvider->GetType() == EVCSProviderType::Local);

        size_t stagedCount = 0;
        for (size_t i = 0; i < status.ChangedFiles.Num(); ++i)
        {
            if (status.ChangedFiles[i].IsStaged)
                ++stagedCount;
        }

        // ── Top Header Bar ────────────────────────────────────────────────────
        if (ScopedRow header{8.0f})
        {
            TimeGUI::TextColored(theme.Accent, "Provider:");
            const auto providers = mgr.GetAvailableProviders();
            const TEString activeName = activeProvider ? activeProvider->GetProviderName() : TEString("None");
            if (TimeGUI::BeginCombo("##VCSProviderCombo", activeName, UIDimension::Px(140.0f)))
            {
                for (size_t p = 0; p < providers.Num(); ++p)
                {
                    IVCSProvider *prov = providers[p].Get();
                    if (!prov || !prov->IsInstalled())
                        continue;
                    const bool isSel = (activeProvider == prov);
                    if (TimeGUI::Selectable(prov->GetProviderName(), isSel))
                    {
                        mgr.SetActiveProvider(prov->GetType());
                        s_SelectedDiffFile.Clear();
                        s_PendingDiscardFile.Clear();
                        if (prov->IsRepository(mgr.GetProjectRoot()))
                        {
                            mgr.RefreshLog();
                            if (prov->SupportsBranches())
                                mgr.RefreshBranches();
                        }
                    }
                }
                TimeGUI::EndCombo();
            }

            TimeGUI::Text("| Branch: " +
                          (status.CurrentBranch.IsEmpty() ? TEString("none") : status.CurrentBranch));

            if (isLocalVCS && IsGitInstalledCached())
            {
                ButtonConfig migrateCfg;
                migrateCfg.Width = UIDimension::Px(165.0f);
                migrateCfg.Height = UIDimension::Px(26.0f);
                migrateCfg.Disabled = isBusy;
                migrateCfg.Tooltip =
                    "Initialize Git in this project, add .te/ to .gitignore, and switch provider to Git.";
                if (TimeGUI::Button("Migrate Local -> Git", migrateCfg) && !isBusy)
                {
                    mgr.MigrateLocalToGit();
                }
            }

            if (supportsRemotes)
            {
                ButtonConfig remCfg;
                remCfg.Width = UIDimension::Px(66.0f);
                remCfg.Height = UIDimension::Px(26.0f);
                remCfg.Disabled = isBusy || !status.IsRepository;
                if (TimeGUI::Button("Fetch", remCfg) && !remCfg.Disabled)
                    mgr.Fetch();
                if (TimeGUI::Button("Pull", remCfg) && !remCfg.Disabled)
                    mgr.Pull();
                if (TimeGUI::Button("Push", remCfg) && !remCfg.Disabled)
                    mgr.Push();
            }

            if (isBusy)
            {
                TimeGUI::TextColored(theme.Warning, "[" + mgr.GetCurrentOperationName() + "...]");
            }
        }

        // ── Inline Operation Status / Error Banner ────────────────────────────
        if (!mgr.GetLastOperationMessage().IsEmpty())
        {
            if (ScopedRow banner{8.0f})
            {
                TimeGUI::TextColored(mgr.WasLastOperationError() ? theme.Error : theme.Success,
                                     mgr.GetLastOperationMessage());
                if (TimeGUI::Button("Dismiss##VCSDismissMsg", TEVector2(68.0f, 22.0f)))
                    mgr.ClearLastOperationMessage();
            }
        }

        TimeGUI::Separator();

        // ── Workspace Tabs (5 Developer Tabs with Active Highlight) ───────────
        if (ScopedRow tabs{6.0f})
        {
            if (DrawTabButton("Changes & Staging", 0, 155.0f))
                mgr.RefreshStatus();
            if (DrawTabButton("Commit Log", 1, 115.0f))
                mgr.RefreshLog();
            if (DrawTabButton("Branches", 2, 105.0f))
            {
                if (supportsBranches)
                    mgr.RefreshBranches();
            }
            if (DrawTabButton("Diff Viewer", 3, 115.0f))
            {
                if (!s_SelectedDiffFile.IsEmpty() && mgr.GetCachedDiffFile() != s_SelectedDiffFile)
                    mgr.RequestDiff(s_SelectedDiffFile, s_SelectedDiffStaged);
            }
            DrawTabButton("Local History", 4, 130.0f);
        }

        TimeGUI::Separator();

        // Show repo-init banner ONLY on VCS-repo tabs (0..3); Local History (4) works on every project
        const bool showInitBanner = (!status.IsRepository && s_SelectedTab != 4);
        if (showInitBanner)
        {
            TimeGUI::TextColored(theme.Warning, "No version control repository detected in this project directory:");
            TimeGUI::TextMuted(mgr.GetProjectRoot().IsEmpty() ? TEString("No active project") : mgr.GetProjectRoot());

            const auto providers = mgr.GetAvailableProviders();
            if (providers.Num() > 0)
            {
                TimeGUI::Text("Initialize version control (Local VCS requires no external tools and migrates cleanly "
                              "to Git later):");
                if (ScopedRow initRow{8.0f})
                {
                    for (size_t p = 0; p < providers.Num(); ++p)
                    {
                        IVCSProvider *prov = providers[p].Get();
                        if (!prov || !prov->IsInstalled())
                            continue;

                        ButtonConfig initBtn;
                        initBtn.Width = UIDimension::Px(240.0f);
                        initBtn.Height = UIDimension::Px(32.0f);
                        initBtn.Primary = (prov->GetType() == EVCSProviderType::Local);
                        initBtn.Disabled = isBusy;
                        const TEString btnLabel = "Initialize " + prov->GetProviderName();
                        if (TimeGUI::Button(btnLabel, initBtn) && !isBusy)
                            mgr.InitializeRepository(prov->GetType());
                    }
                }
            }
            TimeGUI::Separator();
        }

        const float bannerExtra = mgr.GetLastOperationMessage().IsEmpty() ? 0.0f : 28.0f;
        const float vcsBodyH = Max(200.0f, modalH - (showInitBanner ? 355.0f : 245.0f) - bannerExtra);
        const float vcsColW = Max(280.0f, (modalW - 56.0f) * 0.5f);

        // ── Tab 0: Changes & Staging ──────────────────────────────────────────
        if (s_SelectedTab == 0)
        {
            if (ScopedRow cols{12.0f})
            {
                PanelConfig vcsColCfg;
                vcsColCfg.Width = UIDimension::Px(vcsColW);
                vcsColCfg.Height = UIDimension::Px(vcsBodyH);
                vcsColCfg.Border = false;
                vcsColCfg.Scrollable = false;

                if (ScopedPanel leftCol{"##VCSLeftCol", vcsColCfg})
                {
                    TimeGUI::Text("Changed Files (" + TEString::FromInt(static_cast<int>(status.ChangedFiles.Num())) +
                                  " | Staged: " + TEString::FromUInt64(stagedCount) + "):");
                    const float listH = Max(120.0f, vcsBodyH - 74.0f);
                    if (ScopedPanel fileList{"FileListRegion", TEVector2(0.0f, listH), true})
                    {
                        if (status.ChangedFiles.IsEmpty())
                        {
                            TimeGUI::TextMuted(status.IsRepository ? "Working tree clean - no local changes."
                                                                   : "Initialize Local VCS or Git to track changes.");
                        }

                        for (size_t i = 0; i < status.ChangedFiles.Num(); ++i)
                        {
                            const VCSFileItem &item = status.ChangedFiles[i];
                            bool staged = item.IsStaged;
                            TimeGUI::PushID(static_cast<int>(i));
                            if (ScopedRow fileRow{6.0f})
                            {
                                {
                                    ScopedDisabled dis(isBusy);
                                    if (TimeGUI::Checkbox("##staged", &staged))
                                    {
                                        TEArray<TEString> paths;
                                        paths.Add(item.RelativePath);
                                        if (staged)
                                            mgr.StageFiles(paths);
                                        else
                                            mgr.UnstageFiles(paths);
                                    }
                                }

                                TEColor statusColor = theme.TextPrimary;
                                TEString tag = "[M]";
                                if (item.WorkingStatus == EVCSFileStatus::Added ||
                                    item.StagedStatus == EVCSFileStatus::Added ||
                                    (item.WorkingStatus == EVCSFileStatus::Untracked && item.IsStaged))
                                {
                                    tag = "[A]";
                                    statusColor = theme.Success;
                                }
                                else if (item.WorkingStatus == EVCSFileStatus::Deleted ||
                                         item.StagedStatus == EVCSFileStatus::Deleted)
                                {
                                    tag = "[D]";
                                    statusColor = theme.Error;
                                }
                                else if (item.WorkingStatus == EVCSFileStatus::Untracked)
                                {
                                    tag = "[?]";
                                    statusColor = theme.Warning;
                                }
                                else if (item.IsConflicted)
                                {
                                    tag = "[!]";
                                    statusColor = theme.Error;
                                }

                                TimeGUI::TextColored(statusColor, tag);

                                if (TimeGUI::Selectable(item.RelativePath, s_SelectedDiffFile == item.RelativePath))
                                {
                                    s_SelectedDiffFile = item.RelativePath;
                                    s_SelectedDiffStaged = item.IsStaged;
                                    s_SelectedTab = 3; // Diff Viewer
                                    mgr.RequestDiff(item.RelativePath, item.IsStaged);
                                }

                                const bool canDiscard = (item.WorkingStatus != EVCSFileStatus::Untracked);
                                if (canDiscard)
                                {
                                    const bool confirming = (s_PendingDiscardFile == item.RelativePath);
                                    ButtonConfig discCfg;
                                    discCfg.Width = UIDimension::Px(confirming ? 72.0f : 56.0f);
                                    discCfg.Height = UIDimension::Px(20.0f);
                                    discCfg.Disabled = isBusy;
                                    discCfg.Tooltip = confirming ? TEString("Click again to confirm discarding changes")
                                                                 : TEString("Discard local changes");
                                    if (TimeGUI::Button(confirming ? "Confirm?" : "Discard", discCfg) && !isBusy)
                                    {
                                        if (confirming)
                                        {
                                            TEArray<TEString> paths;
                                            paths.Add(item.RelativePath);
                                            s_PendingDiscardFile.Clear();
                                            const TEString relCopy = item.RelativePath;
                                            mgr.DiscardFiles(paths,
                                                             [relCopy](bool ok, const TEString &)
                                                             {
                                                                 if (ok)
                                                                     MaybeReloadActiveScene(relCopy);
                                                             });
                                        }
                                        else
                                        {
                                            s_PendingDiscardFile = item.RelativePath;
                                        }
                                    }
                                }
                            }
                            TimeGUI::PopID();
                        }
                    }

                    if (ScopedRow stageBtns{6.0f})
                    {
                        ButtonConfig bCfg;
                        bCfg.Height = UIDimension::Px(28.0f);
                        bCfg.Disabled = isBusy || !status.IsRepository || status.ChangedFiles.IsEmpty();
                        bCfg.Width = UIDimension::Px(95.0f);
                        if (TimeGUI::Button("Stage All", bCfg) && !bCfg.Disabled)
                            mgr.StageAll();

                        bCfg.Width = UIDimension::Px(105.0f);
                        bCfg.Disabled = isBusy || !status.IsRepository || stagedCount == 0;
                        if (TimeGUI::Button("Unstage All", bCfg) && !bCfg.Disabled)
                            mgr.UnstageAll();

                        bCfg.Width = UIDimension::Px(85.0f);
                        bCfg.Disabled = isBusy || !status.IsRepository;
                        if (TimeGUI::Button("Refresh", bCfg) && !bCfg.Disabled)
                            mgr.RefreshStatus();
                    }
                }

                if (ScopedPanel rightCol{"##VCSRightCol", vcsColCfg})
                {
                    TimeGUI::Text("Commit Message:");
                    const float msgH = Max(120.0f, vcsBodyH - 76.0f);
                    TimeGUI::InputTextMultiline("##CommitMessage", s_CommitMessage, TEVector2(vcsColW - 12.0f, msgH));

                    if (ScopedRow commitBtns{8.0f})
                    {
                        const bool canCommit =
                            !isBusy && status.IsRepository && !s_CommitMessage.Trim().IsEmpty() && stagedCount > 0;
                        ButtonConfig commitCfg;
                        commitCfg.Width = UIDimension::Px(100.0f);
                        commitCfg.Height = UIDimension::Px(30.0f);
                        commitCfg.Primary = canCommit;
                        commitCfg.Disabled = !canCommit;
                        commitCfg.Tooltip = canCommit
                                                ? TEString("Commit staged changes")
                                                : TEString("Stage at least one file and enter a commit message");
                        if (TimeGUI::Button("Commit", commitCfg) && canCommit)
                        {
                            const TEString msg = s_CommitMessage;
                            mgr.Commit(msg,
                                       [](bool ok, const TEString &)
                                       {
                                           if (ok)
                                               s_CommitMessage.Clear();
                                       });
                        }

                        if (supportsRemotes)
                        {
                            ButtonConfig cpCfg;
                            cpCfg.Width = UIDimension::Px(125.0f);
                            cpCfg.Height = UIDimension::Px(30.0f);
                            cpCfg.Disabled = !canCommit;
                            if (TimeGUI::Button("Commit & Push", cpCfg) && canCommit)
                            {
                                const TEString msg = s_CommitMessage;
                                mgr.Commit(msg,
                                           [](bool ok, const TEString &)
                                           {
                                               if (ok)
                                               {
                                                   s_CommitMessage.Clear();
                                                   VCSManager::Get().Push();
                                               }
                                           });
                            }
                        }

                        if (supportsStash)
                        {
                            ButtonConfig stashCfg;
                            stashCfg.Width = UIDimension::Px(74.0f);
                            stashCfg.Height = UIDimension::Px(30.0f);
                            stashCfg.Disabled = isBusy || !status.IsRepository;
                            if (TimeGUI::Button("Stash", stashCfg) && !stashCfg.Disabled)
                                mgr.StashSave(s_CommitMessage);
                            if (TimeGUI::Button("Pop", stashCfg) && !stashCfg.Disabled)
                                mgr.StashPop();
                        }
                    }
                }
            }
        }
        // ── Tab 1: Commit Log ─────────────────────────────────────────────────
        else if (s_SelectedTab == 1)
        {
            if (ScopedRow logHeader{8.0f})
            {
                const auto &log = mgr.GetCachedLog();
                TimeGUI::Text("Commits (" + TEString::FromUInt64(log.Num()) + "):");
                ButtonConfig refCfg;
                refCfg.Width = UIDimension::Px(85.0f);
                refCfg.Height = UIDimension::Px(24.0f);
                refCfg.Disabled = isBusy || !status.IsRepository;
                if (TimeGUI::Button("Refresh##LogRef", refCfg) && !refCfg.Disabled)
                    mgr.RefreshLog();
            }

            if (ScopedPanel logPanel{"VCSLogRegion", TEVector2(0.0f, Max(160.0f, vcsBodyH - 34.0f)), true})
            {
                const auto &log = mgr.GetCachedLog();
                if (log.IsEmpty())
                {
                    TimeGUI::TextMuted(status.IsRepository ? "No commits recorded yet."
                                                           : "Initialize Local VCS or Git to view commit history.");
                }
                else if (TimeGUI::BeginTable("VCSCommitLogTable", isLocalVCS ? 5 : 4))
                {
                    TimeGUI::TableSetupColumn("Hash", 86.0f);
                    TimeGUI::TableSetupColumn("Date", 155.0f);
                    TimeGUI::TableSetupColumn("Author", 120.0f);
                    TimeGUI::TableSetupColumn("Message", 0.0f);
                    if (isLocalVCS)
                        TimeGUI::TableSetupColumn("Action", 90.0f);
                    TimeGUI::TableHeadersRow();

                    for (size_t i = 0; i < log.Num(); ++i)
                    {
                        const VCSCommitInfo &c = log[i];
                        TimeGUI::PushID(static_cast<int>(i));
                        TimeGUI::TableNextRow(26.0f);
                        TimeGUI::TableNextColumn();
                        TimeGUI::TextColored(theme.Accent, c.ShortHash);
                        TimeGUI::TableNextColumn();
                        TimeGUI::TextMuted(LocalHistoryManager::FormatTimestampReadable(c.Timestamp * 1000ULL));
                        TimeGUI::TableNextColumn();
                        TimeGUI::Text(c.Author);
                        TimeGUI::TableNextColumn();
                        TimeGUI::Text(c.Message);
                        if (isLocalVCS)
                        {
                            TimeGUI::TableNextColumn();
                            ButtonConfig restoreCfg;
                            restoreCfg.Width = UIDimension::Px(74.0f);
                            restoreCfg.Height = UIDimension::Px(22.0f);
                            restoreCfg.Disabled = isBusy;
                            if (TimeGUI::Button("Restore", restoreCfg) && !isBusy)
                            {
                                mgr.RestoreLocalCommit(c.CommitHash,
                                                       [](bool ok, const TEString &)
                                                       {
                                                           if (ok)
                                                           {
                                                               EditorLayer *ed = EditorLayer::GetActive();
                                                               if (ed && ed->GetActiveScene())
                                                                   MaybeReloadActiveScene(
                                                                       ed->GetActiveScene()->GetAssetPath());
                                                           }
                                                       });
                            }
                        }
                        TimeGUI::PopID();
                    }
                    TimeGUI::EndTable();
                }
            }
        }
        // ── Tab 2: Branches ───────────────────────────────────────────────────
        else if (s_SelectedTab == 2)
        {
            if (!supportsBranches)
            {
                TimeGUI::TextMuted("Branch management is not supported by " +
                                   (activeProvider ? activeProvider->GetProviderName() : TEString("current provider")) +
                                   ".");
                TimeGUI::TextMuted("Use 'Migrate Local -> Git' in the header bar when you need Git branches.");
            }
            else
            {
                TimeGUI::Text("Create New Branch:");
                if (ScopedRow createBranchRow{8.0f})
                {
                    TimeGUI::InputText("##NewBranchName", s_NewBranchName, UIDimension::Px(320.0f));
                    ButtonConfig createCfg;
                    createCfg.Width = UIDimension::Px(140.0f);
                    createCfg.Height = UIDimension::Px(26.0f);
                    createCfg.Disabled = isBusy || !status.IsRepository || s_NewBranchName.Trim().IsEmpty();
                    if (TimeGUI::Button("Create & Switch", createCfg) && !createCfg.Disabled)
                    {
                        mgr.CreateBranch(s_NewBranchName.Trim());
                        s_NewBranchName.Clear();
                    }
                    ButtonConfig refCfg;
                    refCfg.Width = UIDimension::Px(85.0f);
                    refCfg.Height = UIDimension::Px(26.0f);
                    refCfg.Disabled = isBusy || !status.IsRepository;
                    if (TimeGUI::Button("Refresh##BrRef", refCfg) && !refCfg.Disabled)
                        mgr.RefreshBranches();
                }

                TimeGUI::Separator();
                TimeGUI::Text("Current Branch: " + status.CurrentBranch + " | Tracking: " +
                              (status.UpstreamBranch.IsEmpty() ? TEString("None") : status.UpstreamBranch));

                if (ScopedPanel brPanel{"VCSBranchRegion", TEVector2(0.0f, Max(140.0f, vcsBodyH - 96.0f)), true})
                {
                    const auto &branches = mgr.GetCachedBranches();
                    if (branches.IsEmpty())
                    {
                        TimeGUI::TextMuted("No branches loaded. Click Refresh to query branches.");
                    }
                    else if (TimeGUI::BeginTable("VCSBranchesTable", 3))
                    {
                        TimeGUI::TableSetupColumn("Branch", 0.0f);
                        TimeGUI::TableSetupColumn("Upstream", 200.0f);
                        TimeGUI::TableSetupColumn("Action", 100.0f);
                        TimeGUI::TableHeadersRow();

                        for (size_t i = 0; i < branches.Num(); ++i)
                        {
                            const VCSBranchInfo &b = branches[i];
                            TimeGUI::PushID(static_cast<int>(i));
                            TimeGUI::TableNextRow(26.0f);
                            TimeGUI::TableNextColumn();
                            if (b.IsCurrent)
                                TimeGUI::TextColored(theme.Success, "* " + b.Name);
                            else if (b.IsRemote)
                                TimeGUI::TextMuted(b.Name);
                            else
                                TimeGUI::Text(b.Name);
                            TimeGUI::TableNextColumn();
                            TimeGUI::TextMuted(b.Upstream.IsEmpty() ? TEString("-") : b.Upstream);
                            TimeGUI::TableNextColumn();
                            if (!b.IsCurrent && !b.IsRemote)
                            {
                                ButtonConfig swCfg;
                                swCfg.Width = UIDimension::Px(74.0f);
                                swCfg.Height = UIDimension::Px(22.0f);
                                swCfg.Disabled = isBusy;
                                if (TimeGUI::Button("Switch", swCfg) && !isBusy)
                                    mgr.SwitchBranch(b.Name);
                            }
                            else if (b.IsCurrent)
                            {
                                TimeGUI::TextMuted("Current");
                            }
                            TimeGUI::PopID();
                        }
                        TimeGUI::EndTable();
                    }
                }
            }
        }
        // ── Tab 3: Diff Viewer ────────────────────────────────────────────────
        else if (s_SelectedTab == 3)
        {
            if (ScopedRow diffHeader{8.0f})
            {
                TimeGUI::Text("File:");
                const TEString preview = s_SelectedDiffFile.IsEmpty() ? TEString("[Select a changed file]")
                                                                      : s_SelectedDiffFile;
                if (TimeGUI::BeginCombo("##VCSDiffFileCombo", preview, UIDimension::Px(460.0f)))
                {
                    if (ScopedPanel comboScroll{"##VCSDiffComboScroll", TEVector2(440.0f, 220.0f), false})
                    {
                        for (size_t i = 0; i < status.ChangedFiles.Num(); ++i)
                        {
                            const VCSFileItem &it = status.ChangedFiles[i];
                            const bool isSel = (s_SelectedDiffFile == it.RelativePath);
                            if (TimeGUI::Selectable(it.RelativePath, isSel))
                            {
                                s_SelectedDiffFile = it.RelativePath;
                                s_SelectedDiffStaged = it.IsStaged;
                                mgr.RequestDiff(it.RelativePath, it.IsStaged);
                            }
                        }
                        if (status.ChangedFiles.IsEmpty())
                            TimeGUI::TextMuted("No changed files.");
                    }
                    TimeGUI::EndCombo();
                }

                ButtonConfig refCfg;
                refCfg.Width = UIDimension::Px(85.0f);
                refCfg.Height = UIDimension::Px(26.0f);
                refCfg.Disabled = s_SelectedDiffFile.IsEmpty() || !status.IsRepository;
                if (TimeGUI::Button("Refresh##DiffRef", refCfg) && !refCfg.Disabled)
                    mgr.RequestDiff(s_SelectedDiffFile, s_SelectedDiffStaged);
            }

            if (ScopedPanel diffRegion{"DiffViewerRegion", TEVector2(0.0f, Max(160.0f, vcsBodyH - 36.0f)), true})
            {
                if (mgr.IsDiffLoading())
                    TimeGUI::Text("Computing diff...");
                else if (s_SelectedDiffFile.IsEmpty())
                    TimeGUI::TextMuted("Select a changed file from Changes & Staging or the dropdown above.");
                else
                    RenderDiffLines(mgr.GetCachedDiff(), theme);
            }
        }
        // ── Tab 4: Local History (Shadow Timeline) ────────────────────────────
        else if (s_SelectedTab == 4)
        {
            LocalHistoryManager &localHist = mgr.GetLocalHistory();
            TimeGUI::Text("Local History Snapshots (.te/history/)");
            TimeGUI::TextMuted("Automatic snapshots captured on saves and periodic intervals - works with or without "
                               "Git.");

            if (ScopedRow targetRow{8.0f})
            {
                TimeGUI::Text("Target File:");
                const TEString currentDisplay =
                    s_SelectedDiffFile.IsEmpty() ? TEString("[Select a file to inspect]") : s_SelectedDiffFile;
                if (TimeGUI::BeginCombo("##LocalHistoryTargetCombo", currentDisplay, UIDimension::Px(460.0f)))
                {
                    if (ScopedPanel comboScroll{"##LHTargetComboScroll", TEVector2(440.0f, 240.0f), false})
                    {
                        if (s_LocalHistoryTrackedOnly)
                        {
                            const TEArray<TEString> tracked = localHist.GetTrackedFiles();
                            for (size_t i = 0; i < tracked.Num(); ++i)
                            {
                                const TEString &rel = tracked[i];
                                const size_t cnt = localHist.GetFileHistory(rel).Num();
                                const TEString lbl = rel + " (" + TEString::FromUInt64(cnt) + ")##LHTrack_" +
                                                     TEString::FromUInt64(i);
                                if (TimeGUI::Selectable(lbl, s_SelectedDiffFile == rel))
                                {
                                    s_SelectedDiffFile = rel;
                                    s_SnapshotDiff = VCSFileDiff();
                                    s_SnapshotDiffLabel.Clear();
                                }
                            }
                            if (tracked.IsEmpty())
                                TimeGUI::TextMuted("No snapshots recorded yet.");
                        }
                        else
                        {
                            const auto allAssets = AssetRegistry::GetAllAssets();
                            for (const auto &pair : allAssets)
                            {
                                const TEString relPath = localHist.NormalizeRelativePath(pair.Value);
                                if (relPath.IsEmpty())
                                    continue;
                                const size_t cnt = localHist.GetFileHistory(relPath).Num();
                                const TEString lbl = (cnt > 0) ? (relPath + " (" + TEString::FromUInt64(cnt) + ")")
                                                               : relPath;
                                if (TimeGUI::Selectable(lbl, s_SelectedDiffFile == relPath))
                                {
                                    s_SelectedDiffFile = relPath;
                                    s_SnapshotDiff = VCSFileDiff();
                                    s_SnapshotDiffLabel.Clear();
                                }
                            }
                        }
                    }
                    TimeGUI::EndCombo();
                }

                TimeGUI::Checkbox("Tracked Only", &s_LocalHistoryTrackedOnly);

                ButtonConfig snapCfg;
                snapCfg.Width = UIDimension::Px(140.0f);
                snapCfg.Height = UIDimension::Px(26.0f);
                snapCfg.Disabled = s_SelectedDiffFile.IsEmpty();
                if (TimeGUI::Button("Take Snapshot Now", snapCfg) && !s_SelectedDiffFile.IsEmpty())
                {
                    if (localHist.CreateSnapshot(s_SelectedDiffFile, ESnapshotTrigger::ManualSave, "Manual snapshot"))
                        mgr.SetOperationMessage("Captured snapshot for " + s_SelectedDiffFile + ".", false);
                    else
                        mgr.SetOperationMessage("No changes since last snapshot (or file missing).", false);
                }
            }

            TimeGUI::Separator();

            const TEArray<LocalSnapshotEntry> snapshots = localHist.GetFileHistory(s_SelectedDiffFile);
            const bool showSnapDiff = !s_SnapshotDiffLabel.IsEmpty();
            const float histListH =
                showSnapDiff ? Max(110.0f, (vcsBodyH - 120.0f) * 0.5f) : Max(150.0f, vcsBodyH - 110.0f);

            if (ScopedPanel histRegion{"LocalHistoryRegion", TEVector2(0.0f, histListH), true})
            {
                if (s_SelectedDiffFile.IsEmpty())
                {
                    TimeGUI::TextMuted(
                        "Select a file from Changes, Content Browser, or the dropdown above to inspect its timeline.");
                }
                else if (snapshots.IsEmpty())
                {
                    TimeGUI::TextMuted("No local snapshots recorded yet for " + s_SelectedDiffFile + ".");
                }
                else if (TimeGUI::BeginTable("LocalHistoryTable", 4))
                {
                    TimeGUI::TableSetupColumn("Date", 155.0f);
                    TimeGUI::TableSetupColumn("Label", 0.0f);
                    TimeGUI::TableSetupColumn("Size", 85.0f);
                    TimeGUI::TableSetupColumn("Actions", 145.0f);
                    TimeGUI::TableHeadersRow();

                    for (size_t i = 0; i < snapshots.Num(); ++i)
                    {
                        const LocalSnapshotEntry &entry = snapshots[i];
                        TimeGUI::PushID(static_cast<int>(i));
                        TimeGUI::TableNextRow(26.0f);
                        TimeGUI::TableNextColumn();
                        TimeGUI::TextMuted(LocalHistoryManager::FormatTimestampReadable(entry.Timestamp));
                        TimeGUI::TableNextColumn();
                        TimeGUI::Text(entry.Label);
                        TimeGUI::TableNextColumn();
                        TimeGUI::TextMuted(TEString::FromUInt64(entry.FileSizeBytes) + " B");
                        TimeGUI::TableNextColumn();
                        if (ScopedRow actRow{4.0f})
                        {
                            if (TimeGUI::Button("Diff", TEVector2(52.0f, 22.0f)))
                            {
                                TEString snapText;
                                bool snapBin = false;
                                if (localHist.ReadSnapshotContent(entry, snapText, snapBin))
                                {
                                    const TEString fullWorking =
                                        localHist.GetProjectRoot() + "/" + entry.FileRelativePath;
                                    const TEString curText = TEFileSystem::Exists(fullWorking)
                                                                 ? TEFileSystem::ReadAllText(fullWorking)
                                                                 : TEString("");
                                    if (snapBin)
                                    {
                                        s_SnapshotDiff = VCSFileDiff();
                                        s_SnapshotDiff.IsBinary = true;
                                    }
                                    else
                                    {
                                        s_SnapshotDiff = LocalHistoryManager::ComputeLineDiff(
                                            snapText, curText, entry.FileRelativePath, false,
                                            !TEFileSystem::Exists(fullWorking));
                                    }
                                    s_SnapshotDiffLabel =
                                        LocalHistoryManager::FormatTimestampReadable(entry.Timestamp) + " -> Working";
                                }
                            }
                            if (TimeGUI::Button("Restore", TEVector2(68.0f, 22.0f)))
                            {
                                if (localHist.RestoreSnapshot(entry))
                                {
                                    mgr.SetOperationMessage("Restored " + entry.FileRelativePath + " from " +
                                                                LocalHistoryManager::FormatTimestampReadable(
                                                                    entry.Timestamp) +
                                                                ".",
                                                            false);
                                    MaybeReloadActiveScene(entry.FileRelativePath);
                                    mgr.RefreshStatus();
                                }
                                else
                                {
                                    mgr.SetOperationMessage("Failed to restore snapshot for " + entry.FileRelativePath,
                                                            true);
                                }
                            }
                        }
                        TimeGUI::PopID();
                    }
                    TimeGUI::EndTable();
                }
            }

            if (showSnapDiff)
            {
                TimeGUI::TextColored(theme.Accent, "Snapshot Diff: " + s_SnapshotDiffLabel);
                if (ScopedPanel snapDiffPanel{"LocalHistoryDiffRegion",
                                              TEVector2(0.0f, Max(100.0f, vcsBodyH - 135.0f - histListH)), true})
                {
                    RenderDiffLines(s_SnapshotDiff, theme);
                }
            }

            if (ScopedRow footerHist{8.0f})
            {
                if (TimeGUI::Button("Prune Old Snapshots (30 Days)", TEVector2(230.0f, 26.0f)))
                {
                    localHist.PruneHistory(30, 50);
                    mgr.SetOperationMessage("Pruned local snapshots older than 30 days (commit snapshots preserved).",
                                            false);
                }
            }
        }

        TimeGUI::Separator();
        if (TimeGUI::Button("Close", TEVector2(110.0f, 28.0f)))
            s_ShowVCSModal = false;

        TimeGUI::EndModal();
    }
}

static EditorModalComponent BuildVCSModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "vcs";
    m.Title = "Version Control Workspace";
    m.Priority = 110;
    m.IsOpenFn = []() { return s_ShowVCSModal; };
    m.DrawFn = []() { VCSToolbarOverlay::DrawVCSModal(); };
    m.EnumerateSubStatesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> subs;
        subs.Add("changes");
        subs.Add("log");
        subs.Add("branches");
        subs.Add("diff");
        subs.Add("history");
        return subs;
    };
    m.OpenForCaptureFn = [](const TEString &subState)
    {
        if (subState.Equals("log", ESearchCase::IgnoreCase) || subState.Equals("commits", ESearchCase::IgnoreCase))
            s_SelectedTab = 1;
        else if (subState.Equals("branches", ESearchCase::IgnoreCase))
            s_SelectedTab = 2;
        else if (subState.Equals("diff", ESearchCase::IgnoreCase))
            s_SelectedTab = 3;
        else if (subState.Equals("history", ESearchCase::IgnoreCase) ||
                 subState.Equals("localhistory", ESearchCase::IgnoreCase))
            s_SelectedTab = 4;
        else
            s_SelectedTab = 0;
        VCSToolbarOverlay::OpenVCSModal();
    };
    m.CloseForCaptureFn = []() { s_ShowVCSModal = false; };
    return m;
}

TE_REGISTER_EDITOR_MODAL(VCSWorkspaceModal, BuildVCSModalDesc);
