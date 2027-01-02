#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Layers/EditorLayer.hpp"
#include "Scene.hpp"
#include "StickyNoteComponent.hpp"
#include "TimeGUI.hpp"
#include "TransformComponent.hpp"

static void AddStickyNoteAtCamera(TERef<EditorLayer> editor)
{
    if (!editor)
        return;
    auto scene = editor->GetActiveScene();
    if (!scene)
        return;

    TEVector camPos = editor->GetCameraPosition();
    Entity noteEntity = scene->CreateEntity("Sticky Note");
    if (auto *tc = noteEntity.GetComponent<TransformComponent>())
        tc->Transform.Position = TEVector(camPos.x, camPos.y, 0.0f);
    if (auto *noteComp = noteEntity.AddComponent<StickyNoteComponent>())
    {
        noteComp->Title = "New Note";
        noteComp->Content = "Enter note text...";
    }
    editor->SelectEntity(noteEntity, false);
}

static EditorSessionContributorDesc BuildStickyNoteViewportContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Viewport.StickyNote";
    desc.OnAttachFn = [](TERef<EditorLayer> editor)
    {
        EditorCommandComponent cmd;
        cmd.ID = "ViewportStickyNote";
        cmd.Label = "+ Note";
        cmd.Tooltip = "Add Sticky Note in Viewport (Ctrl+Shift+N)";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ViewportTL;
        place.Priority = 1;
        place.Width = 58.0f;
        place.CustomDrawFn = [editor]()
        {
            if (TimeGUI::Button("+ Note", TEVector2(58.0f, 26.0f)))
                AddStickyNoteAtCamera(editor);
            if (TimeGUI::IsItemHovered())
                TimeGUI::SetTooltip("Add Sticky Note in Viewport (Ctrl+Shift+N)");
        };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(ViewportStickyNoteOverlay, BuildStickyNoteViewportContributor);
