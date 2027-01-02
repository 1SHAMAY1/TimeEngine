#include "PreRequisites.h"
#include "Application.hpp"
#include "Log.h"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorLayoutManager.hpp"
#include "EditorUtils.hpp"
#include "LocalHistoryManager.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UICodeEdit.hpp"

// =============================================================================
// Decentralized File & Edit Menubar Commands (Pure-ECS EditorWorld)
// =============================================================================

static void RegisterMenubarCmd(const TEString &id, const TEString &category, const TEString &label,
                               const TEString &shortcut, int32_t priority, TEFunction<void()> onClick,
                               TEFunction<bool()> isChecked = nullptr)
{
    EditorCommandComponent cmd;
    cmd.ID = id;
    cmd.Category = category;
    cmd.Label = label;
    cmd.ShortcutDisplay = shortcut;
    cmd.ExecuteFn = TEMove(onClick);
    cmd.IsActiveFn = TEMove(isChecked);
    EditorPlacementComponent place;
    place.Slot = EEditorSlot::Menubar;
    place.Priority = priority;
    cmd.Placements.Add(place);
    EditorWorld::RegisterCommand(cmd);
}

static void RegisterFileAndEditMenubarCommands(TERef<EditorLayer> editor)
{
    if (!editor)
        return;

    // ── File ─────────────────────────────────────────────────────────────────
    RegisterMenubarCmd("File.NewScene", "File", "New Scene", "Ctrl+N", 0,
                       [editor]()
                       {
                           auto createScenePrompt = [editor]()
                           {
                               EditorUtils::OpenFileBrowser("Create New Scene", "Create", "NewScene", ".teasset", true,
                                                            [editor](const TEString &chosenPath)
                                                            {
                                                                auto newScene = CreateRef<Scene>();
                                                                newScene->SetName(chosenPath.GetStem());
                                                                newScene->SetAssetPath(chosenPath);
                                                                newScene->CreateEntity("Main Camera");
                                                                SceneSerializer serializer(newScene);
                                                                serializer.Serialize(chosenPath);
                                                                editor->SetActiveScene(newScene);
                                                                editor->ClearSelection();
                                                                newScene->RegisterAsSavable();
                                                                TE_CORE_INFO("Created and Loaded New Scene: {0}",
                                                                             chosenPath);
                                                            });
                           };

                           auto activeScene = editor->GetActiveScene();
                           if (activeScene && activeScene->IsDirty())
                               EditorWorld::RequestSavePromptWithAction(createScenePrompt);
                           else
                               createScenePrompt();
                       });

    RegisterMenubarCmd("File.Save", "File", "Save", "Ctrl+S", 1,
                       []()
                       {
                           if (!EditorWorld::GetActiveSavableId().IsEmpty())
                               EditorWorld::SaveActive();
                           else
                               EditorWorld::RequestSavePrompt(false);
                       });

    RegisterMenubarCmd("File.SaveAll", "File", "Save All", "Ctrl+Shift+S", 2, []() { EditorWorld::SaveAllDirty(); });

    RegisterMenubarCmd("File.SaveSceneAs", "File", "Save Scene As...", "Ctrl+Alt+S", 3,
                       [editor]()
                       {
                           auto scene = editor->GetActiveScene();
                           if (scene)
                           {
                               EditorUtils::OpenFileBrowser("Save Scene As", "Save", scene->GetName(), ".teasset", true,
                                                            [scene](const TEString &chosenPath)
                                                            {
                                                                scene->SetAssetPath(chosenPath);
                                                                scene->SetName(chosenPath.GetStem());
                                                                SceneSerializer serializer(scene);
                                                                serializer.Serialize(chosenPath);
                                                                scene->MarkDirty(false);
                                                                LocalHistoryManager::Get().CreateSnapshot(
                                                                    chosenPath, ESnapshotTrigger::ManualSave,
                                                                    "Save Scene As: " + scene->GetName());
                                                                TE_CORE_INFO("Scene saved to: {0}", chosenPath);
                                                            });
                           }
                       });

    RegisterMenubarCmd("File.Exit", "File", "Exit", "", 10,
                       []()
                       {
                           if (EditorWorld::HasUnsavedChanges())
                               EditorWorld::RequestSavePrompt(true);
                           else
                               Application::Get().Close();
                       });

    // ── Edit ─────────────────────────────────────────────────────────────────
    {
        EditorCommandComponent undoCmd;
        undoCmd.ID = "Edit.Undo";
        undoCmd.Category = "Edit";
        undoCmd.Label = "Undo";
        undoCmd.ShortcutDisplay = "Ctrl+Z";
        undoCmd.IsEnabledFn = [editor]()
        { return UICodeEdit::HasFocusedEditor() || (editor && EditorWorld::GetUndoHistory().CanUndo()); };
        undoCmd.ExecuteFn = [editor]()
        {
            if (editor)
                editor->OnShortcut("Editor_Undo");
        };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::Menubar;
        place.Priority = -20;
        undoCmd.Placements.Add(place);
        EditorWorld::RegisterCommand(undoCmd);
    }
    {
        EditorCommandComponent redoCmd;
        redoCmd.ID = "Edit.Redo";
        redoCmd.Category = "Edit";
        redoCmd.Label = "Redo";
        redoCmd.ShortcutDisplay = "Ctrl+Y";
        redoCmd.IsEnabledFn = [editor]()
        { return UICodeEdit::HasFocusedEditor() || (editor && EditorWorld::GetUndoHistory().CanRedo()); };
        redoCmd.ExecuteFn = [editor]()
        {
            if (editor)
                editor->OnShortcut("Editor_Redo");
        };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::Menubar;
        place.Priority = -19;
        redoCmd.Placements.Add(place);
        EditorWorld::RegisterCommand(redoCmd);
    }

    RegisterMenubarCmd("Edit.Cut", "Edit", "Cut", "Ctrl+X", -15,
                       [editor]()
                       {
                           if (editor)
                               editor->OnShortcut("Editor_Cut");
                       });
    RegisterMenubarCmd("Edit.Copy", "Edit", "Copy", "Ctrl+C", -14,
                       [editor]()
                       {
                           if (editor)
                               editor->OnShortcut("Editor_Copy");
                       });
    RegisterMenubarCmd("Edit.Paste", "Edit", "Paste", "Ctrl+V", -13,
                       [editor]()
                       {
                           if (editor)
                               editor->OnShortcut("Editor_Paste");
                       });
    RegisterMenubarCmd("Edit.SelectAll", "Edit", "Select All", "Ctrl+A", -12,
                       [editor]()
                       {
                           if (editor)
                               editor->OnShortcut("Editor_SelectAll");
                       });

    RegisterMenubarCmd("Edit.Delete", "Edit", "Delete Selection", "Del", 0,
                       [editor]() { editor->TriggerDeleteSelectedEntities(); });

    RegisterMenubarCmd("Edit.ResetLayout", "Edit", "Reset Layout to Default", "", 200,
                       [editor]() { EditorLayoutManager::Get().ResetToDefaultLayout(editor); });
}

static EditorSessionContributorDesc BuildMenubarContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Core.Menubar";
    desc.OnAttachFn = RegisterFileAndEditMenubarCommands;
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(CoreMenubar, BuildMenubarContributor);
