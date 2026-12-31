#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/SaveAllToolbarOverlay.hpp"
#include "Application.hpp"
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/ToolbarOverlays/RestartEditorToolbarOverlay.hpp"
#include "Layers/EditorLayer.hpp"
#include "TimeGUI.hpp"

static bool s_ShowSaveModal = false;
static bool s_IsAppExitCloseModal = false;
static bool s_IsSavingAndExiting = false;
static bool s_IsRestartPending = false;
static float s_ExitTimer = 0.0f;
static TEMap<TEString, bool> s_SaveSelectionMap;
static TEFunction<void()> s_OnSaveProceedCallback = nullptr;

static void DrawSaveContentModal();
static void DrawShuttingDownModal();

void SaveAllToolbarOverlay::OpenSaveModal(bool isAppExit)
{
    s_OnSaveProceedCallback = nullptr;
    auto dirtyList = EditorWorld::GetDirtySavables();
    if (!isAppExit && dirtyList.Num() == 1)
    {
        auto &onlySavable = dirtyList[0];
        if (onlySavable.Path.IsEmpty())
        {
            onlySavable.Save();
            return;
        }
    }

    s_ShowSaveModal = true;
    s_IsAppExitCloseModal = isAppExit;
    s_SaveSelectionMap.Clear();
    for (size_t i = 0; i < dirtyList.Num(); ++i)
        s_SaveSelectionMap[dirtyList[i].Id] = true;
}

void SaveAllToolbarOverlay::OpenSaveModalWithAction(TEFunction<void()> onProceed)
{
    s_OnSaveProceedCallback = onProceed;
    s_ShowSaveModal = true;
    s_IsAppExitCloseModal = false;
    s_SaveSelectionMap.Clear();
    auto dirtyList = EditorWorld::GetDirtySavables();
    for (size_t i = 0; i < dirtyList.Num(); ++i)
        s_SaveSelectionMap[dirtyList[i].Id] = true;
}

static void RenderSaveAllToolbarButton();

static bool HandleSaveAllShortcut(const TEString &shortcutId, TERef<EditorLayer> /*editor*/)
{
    if (shortcutId == "Editor_SaveAll")
    {
        EditorWorld::SaveAllDirty();
        return true;
    }
    if (shortcutId == "Editor_Save")
    {
        if (!EditorWorld::GetActiveSavableId().IsEmpty())
            EditorWorld::SaveActive();
        else
            SaveAllToolbarOverlay::OpenSaveModal(false);
        return true;
    }
    return false;
}

static EditorSessionContributorDesc BuildSaveAllContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Toolbar.SaveAll";
    desc.OnAttachFn = [](TERef<EditorLayer>)
    {
        EditorWorld::SetSavePromptCallback([](bool isAppExit)
                                           { SaveAllToolbarOverlay::OpenSaveModal(isAppExit); });
        EditorWorld::SetSavePromptWithActionCallback([](TEFunction<void()> action)
                                                     { SaveAllToolbarOverlay::OpenSaveModalWithAction(action); });

        EditorCommandComponent cmd;
        cmd.ID = "SaveAllButton";
        cmd.Label = "Save All";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarLeft;
        place.Priority = -10;
        place.Width = 36.0f;
        place.CustomDrawFn = RenderSaveAllToolbarButton;
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    desc.OnShortcutFn = HandleSaveAllShortcut;
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(SaveAllToolbar, BuildSaveAllContributor);

static void RenderSaveAllToolbarButton()
{
    bool hasDirty = EditorWorld::HasUnsavedChanges();
    size_t dirtyCount = EditorWorld::GetDirtyCount();

    const float btnWidth = 36.0f;
    const float btnHeight = 30.0f;
    const TEString btnLabel = "##SaveAllButton";

    bool clicked = TimeGUI::Button(btnLabel, TEVector2(btnWidth, btnHeight));
    const TEVector4 btnRect = TimeGUI::GetItemRect();

    const float iconSize = 22.0f;
    const TEVector2 iconMin(btnRect.x + (btnWidth - iconSize) * 0.5f, btnRect.y + (btnHeight - iconSize) * 0.5f);
    const TEVector2 iconMax(iconMin.x + iconSize, iconMin.y + iconSize);
    EditorUtils::DrawSaveIcon(iconMin, iconMax, hasDirty);

    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::BeginTooltip();
        if (hasDirty)
        {
            TimeGUI::Text("Save All Modified Files (" + TEString::FromInt64(static_cast<int64_t>(dirtyCount)) +
                          " unsaved)\nClick to review and save changes.");
        }
        else
        {
            TimeGUI::Text("Save All (All files saved)");
        }
        TimeGUI::EndTooltip();
    }

    if (clicked)
        SaveAllToolbarOverlay::OpenSaveModal();
}

static void DrawSaveContentModal()
{
    if (!s_ShowSaveModal)
        return;

    const bool hasDirty = EditorWorld::HasUnsavedChanges();
    const TEVector2 disp = TimeGUI::GetDisplaySize();
    const float modalW = Min(760.0f, Max(520.0f, disp.x - 80.0f));
    const float modalH = Min(540.0f, Max(380.0f, disp.y - 90.0f));
    if (TimeGUI::BeginModal("Save Content", &s_ShowSaveModal, TEVector2(modalW, modalH)))
    {
        const UITheme theme = TimeGUI::GetTheme();
        TimeGUI::BeginRow(8.0f);
        TimeGUI::Spacer(TEVector2(18.0f, 18.0f));
        const TEVector4 headerIconRect = TimeGUI::GetItemRect();
        EditorUtils::DrawSaveIcon(TEVector2(headerIconRect.x, headerIconRect.y + 1.0f),
                                  TEVector2(headerIconRect.x + 18.0f, headerIconRect.y + 19.0f), hasDirty);
        TimeGUI::TextColored(theme.TextPrimary, "Save Content / Modified Files");
        TimeGUI::EndRow();
        TimeGUI::TextMuted("Select the files/assets you wish to save to disk.");
        TimeGUI::Separator();

        auto dirtyList = EditorWorld::GetDirtySavables();

        TimeGUI::BeginRow(8.0f);
        if (EditorUtils::PrimaryIconButton("Select All", "UI/CompileIcon", TEVector2(114.0f, 28.0f)))
        {
            for (size_t i = 0; i < dirtyList.Num(); ++i)
                s_SaveSelectionMap[dirtyList[i].Id] = true;
        }
        if (EditorUtils::ButtonWithIcon("Deselect All", "UI/DeleteIcon", TEVector4(0.0f, 0.0f, 0.0f, 0.0f),
                                        TEVector2(126.0f, 28.0f), TEColor(0.80f, 0.82f, 0.86f, 0.90f)))
        {
            for (size_t i = 0; i < dirtyList.Num(); ++i)
                s_SaveSelectionMap[dirtyList[i].Id] = false;
        }
        TimeGUI::TextMuted(TEString::FromInt(static_cast<int>(dirtyList.Num())) + " modified item(s) pending save");
        TimeGUI::EndRow();

        const float scrollH = Max(140.0f, modalH - 260.0f);
        if (TimeGUI::BeginPanel("##SaveItemsScrollRegion", TEVector2(0, scrollH), true))
        {
            if (dirtyList.IsEmpty())
            {
                TimeGUI::TextMuted("  No modified or unsaved files found.");
            }
            else
            {
                for (size_t i = 0; i < dirtyList.Num(); ++i)
                {
                    const auto &savable = dirtyList[i];
                    bool &isSelected = s_SaveSelectionMap[savable.Id];

                    TimeGUI::PushID((int)i);
                    TimeGUI::BeginRow(8.0f);
                    TimeGUI::Checkbox("##Select", &isSelected);
                    TimeGUI::TextColored(theme.Warning, "[MODIFIED]");
                    TimeGUI::TextColored(theme.TextPrimary, savable.DisplayName);
                    TimeGUI::TextMuted("[" + savable.Type + "]");
                    TimeGUI::EndRow();

                    TEString pathStr = savable.Path;
                    if (pathStr.IsEmpty())
                        pathStr = "(In-Memory Scene / Virtual Asset)";
                    TimeGUI::TextMuted("    Path: " + pathStr);
                    TimeGUI::TextColored(theme.Accent,
                                         "    -> Changes: Asset modified in editor session (pending disk write)");
                    TimeGUI::Separator();
                    TimeGUI::PopID();
                }
            }
            TimeGUI::EndPanel();
        }

        TimeGUI::Spacer(TEVector2(0.0f, 6.0f));
        TimeGUI::Separator();
        TimeGUI::Spacer(TEVector2(0.0f, 6.0f));

        TimeGUI::BeginRow(10.0f);
        if (EditorUtils::ButtonWithIcon("Cancel", "UI/DeleteIcon", TEVector4(0.0f, 0.0f, 0.0f, 0.0f),
                                        TEVector2(104.0f, 32.0f), TEColor(0.80f, 0.82f, 0.86f, 0.90f)))
        {
            s_ShowSaveModal = false;
            s_IsAppExitCloseModal = false;
            s_IsRestartPending = false;
            s_OnSaveProceedCallback = nullptr;
        }

        if (s_IsAppExitCloseModal || s_OnSaveProceedCallback != nullptr)
        {
            if (EditorUtils::DangerIconButton("Don't Save", "UI/DeleteIcon", TEVector2(122.0f, 32.0f)))
            {
                s_ShowSaveModal = false;
                if (s_IsAppExitCloseModal)
                {
                    s_IsAppExitCloseModal = false;
                    if (s_IsRestartPending)
                    {
                        s_IsRestartPending = false;
                        RestartEditorToolbarOverlay::RestartEditor();
                    }
                    else
                    {
                        Application::Get().ForceClose();
                    }
                }
                else if (s_OnSaveProceedCallback)
                {
                    auto action = s_OnSaveProceedCallback;
                    s_OnSaveProceedCallback = nullptr;
                    action();
                }
            }
        }

        if (EditorUtils::PrimaryIconButton("Save Selected", "UI/SaveIcon", TEVector2(142.0f, 32.0f)))
        {
            for (size_t i = 0; i < dirtyList.Num(); ++i)
            {
                if (s_SaveSelectionMap[dirtyList[i].Id])
                    EditorWorld::SaveById(dirtyList[i].Id);
            }
            s_ShowSaveModal = false;
            if (s_IsAppExitCloseModal)
            {
                s_IsSavingAndExiting = true;
                s_ExitTimer = 0.0f;
            }
            else if (s_OnSaveProceedCallback)
            {
                auto action = s_OnSaveProceedCallback;
                s_OnSaveProceedCallback = nullptr;
                action();
            }
        }

        if (EditorUtils::ButtonWithIcon("Save All", "UI/SaveIcon", EditorUtils::SemanticSuccessTint(),
                                        TEVector2(114.0f, 32.0f), TEColor(0.55f, 1.0f, 0.78f, 1.0f)))
        {
            EditorWorld::SaveAllDirty();
            s_ShowSaveModal = false;
            if (s_IsAppExitCloseModal)
            {
                s_IsSavingAndExiting = true;
                s_ExitTimer = 0.0f;
            }
            else if (s_OnSaveProceedCallback)
            {
                auto action = s_OnSaveProceedCallback;
                s_OnSaveProceedCallback = nullptr;
                action();
            }
        }
        TimeGUI::EndRow();
        TimeGUI::EndModal();
    }
}

static void DrawShuttingDownModal()
{
    if (!s_IsSavingAndExiting)
        return;

    s_ExitTimer += TimeGUI::GetDeltaTime();
    if (TimeGUI::BeginModal("Shutting Down", &s_IsSavingAndExiting, TEVector2(380.0f, 110.0f)))
    {
        const UITheme theme = TimeGUI::GetTheme();
        TimeGUI::TextColored(theme.Success, s_IsRestartPending ? "  Saving changes & restarting TimeEngine..."
                                                               : "  Saving changes & closing TimeEngine...");
        const float progress = (s_ExitTimer < 0.35f) ? (s_ExitTimer / 0.35f) : 1.0f;
        const float barW = Max(120.0f, TimeGUI::GetAvailableRegion().x);
        const float barH = 16.0f;
        TimeGUI::Spacer(TEVector2(barW, barH));
        const TEVector4 barRect = TimeGUI::GetItemRect();
        const TimeGUIDrawList dl = TimeGUI::GetDrawList();
        dl.AddRectFilled(TEVector2(barRect.x, barRect.y), TEVector2(barRect.x + barW, barRect.y + barH),
                         theme.Background, 4.0f);
        dl.AddRectFilled(TEVector2(barRect.x, barRect.y), TEVector2(barRect.x + barW * progress, barRect.y + barH),
                         theme.Success, 4.0f);
        TimeGUI::EndModal();
    }

    if (s_ExitTimer >= 0.35f)
    {
        s_IsSavingAndExiting = false;
        s_IsAppExitCloseModal = false;
        if (s_IsRestartPending)
        {
            s_IsRestartPending = false;
            RestartEditorToolbarOverlay::RestartEditor();
        }
        else
        {
            Application::Get().ForceClose();
        }
    }
}

static EditorModalComponent BuildSaveModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "save";
    m.Title = "Save Content";
    m.Priority = 100;
    m.IsOpenFn = []() { return s_ShowSaveModal; };
    m.DrawFn = DrawSaveContentModal;
    m.OpenForCaptureFn = [](const TEString &)
    {
        s_ShowSaveModal = true;
        s_IsAppExitCloseModal = false;
    };
    m.CloseForCaptureFn = []() { s_ShowSaveModal = false; };
    return m;
}

static EditorModalComponent BuildShuttingDownModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "shutting_down";
    m.Title = "Shutting Down";
    m.Priority = 900;
    m.IsOpenFn = []() { return s_IsSavingAndExiting; };
    m.DrawFn = DrawShuttingDownModal;
    return m;
}

TE_REGISTER_EDITOR_MODAL(SaveContentModal, BuildSaveModalDesc);
TE_REGISTER_EDITOR_MODAL(ShuttingDownModal, BuildShuttingDownModalDesc);
