#include "PreRequisites.h"
#include "Editor/ViewportOverlays/StickyNoteViewportOverlay.hpp"
#include "TimeGUI.hpp"
#include "StickyNoteComponent.hpp"
#include "TransformComponent.hpp"
#include "Layers/EditorLayer.hpp"
#include "Scene.hpp"

TE_REGISTER_VIEWPORT_OVERLAY(StickyNoteViewportOverlay);

StickyNoteViewportOverlay::StickyNoteViewportOverlay()
{
    ViewportOverlayItem item;
    item.id = "ViewportStickyNote";
    item.label = "+ Note";
    item.tooltip = "Add Sticky Note in Viewport (Ctrl+Shift+N)";
    item.corner = ViewportOverlayCorner::TopLeft;
    item.alignment = ViewportOverlayAlignment::Left;
    item.priority = 1;
    item.ownerOverlay = this;
    ViewportOverlayRegistry::RegisterItem(item);
}

void StickyNoteViewportOverlay::OnRenderCustom(const TEString &itemId, TERef<EditorLayer> editor)
{
    if (TimeGUI::Button("+ Note", TEVector2(58.0f, 26.0f)))
    {
        OnClicked(itemId, editor);
    }
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::SetTooltip("Add Sticky Note in Viewport (Ctrl+Shift+N)");
    }
}

void StickyNoteViewportOverlay::OnClicked(const TEString &itemId, TERef<EditorLayer> editor)
{
    if (!editor)
        return;
    auto scene = editor->GetActiveScene();
    if (!scene)
        return;

    TEVector camPos = editor->GetCameraPosition();

    Entity noteEntity = scene->CreateEntity("Sticky Note");
    auto *tc = noteEntity.GetComponent<TransformComponent>();
    if (tc)
    {
        tc->Transform.Position = TEVector(camPos.x, camPos.y, 0.0f);
    }
    auto *noteComp = noteEntity.AddComponent<StickyNoteComponent>();
    if (noteComp)
    {
        noteComp->Title = "New Note";
        noteComp->Content = "Enter note text...";
    }
    editor->SelectEntity(noteEntity, false);
}
