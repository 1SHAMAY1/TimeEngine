#include "PreRequisites.h"
#include "ViewportContextMenu.hpp"
#include "TransformComponent.hpp"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "Layers/EditorLayer.hpp"

bool ViewportContextMenu::s_IsOpen = false;
bool ViewportContextMenu::s_ShouldOpen = false;
TEVector2 ViewportContextMenu::s_SpawnPos = {0, 0};
Entity ViewportContextMenu::s_TargetEntity = Entity();

ViewportContextMenu::ViewportContextMenu(EditorLayer *editor) : m_Editor(editor) {}

void ViewportContextMenu::OpenAt(const TEVector2 &screenPos, Entity hoveredEntity)
{
    s_IsOpen = true;
    s_ShouldOpen = true;
    s_SpawnPos = screenPos;
    s_TargetEntity = hoveredEntity;
    TimeGUI::OpenPopup("##ViewportFloatingContextMenu");
}

bool ViewportContextMenu::IsOpen() { return s_IsOpen; }

void ViewportContextMenu::Close()
{
    s_IsOpen = false;
    s_ShouldOpen = false;
    s_TargetEntity = Entity();
}

static UICaptureTargetDesc BuildViewportContextPopupCaptureTarget()
{
    UICaptureTargetDesc t;
    t.TargetId = "popup/viewport_context";
    t.Category = EUICaptureCategory::Popup;
    t.Description = "Viewport Context Action Menu";
    t.WarmupFrames = 4u;
    t.SupportsInputAudit = true;
    t.PrepareFn = [](const TEString &)
    {
        ViewportContextMenu::OpenAt(TEVector2(420.0f, 260.0f), Entity());
        return true;
    };
    t.RestoreFn = []()
    {
        ViewportContextMenu::Close();
        TimeGUI::CloseCurrentPopup();
    };
    return t;
}

TE_REGISTER_UI_CAPTURE_TARGET(ViewportContextPopup, BuildViewportContextPopupCaptureTarget);

void ViewportContextMenu::OnTimeGUIRender()
{
    if (m_Editor)
        OnTimeGUIRender(m_Editor);
}

void ViewportContextMenu::OnTimeGUIRender(EditorLayer *editor)
{
    if (!editor || !editor->GetActiveScene())
        return;

    auto activeScene = editor->GetActiveScene();
    auto &em = activeScene->GetEntityManager();

    if (s_ShouldOpen)
    {
        TimeGUI::OpenPopup("##ViewportFloatingContextMenu");
        s_ShouldOpen = false;
    }

    if (TimeGUI::BeginPopup("##ViewportFloatingContextMenu"))
    {
        bool hasEntity = s_TargetEntity.IsValid() && em.IsValid(s_TargetEntity.GetID());

        if (hasEntity)
        {
            // ── Entity Context Menu Options ──
            TEString entityName = "Entity (" + TEString::FromInt64(static_cast<int64_t>(s_TargetEntity.GetID())) + ")";
            TimeGUI::TextMuted(entityName);
            TimeGUI::Separator();

            if (TimeGUI::MenuItem("Focus Camera (F)"))
            {
                if (auto *tc = em.GetComponent<TransformComponent>(s_TargetEntity.GetID()))
                {
                    editor->SetCameraPosition(TEVector(tc->Transform.Position.x, tc->Transform.Position.y, 10.0f));
                }
            }

            if (TimeGUI::MenuItem("Duplicate Entity"))
            {
                Entity dup = activeScene->CreateEntity(entityName + " (Copy)");
                if (auto *srcTC = em.GetComponent<TransformComponent>(s_TargetEntity.GetID()))
                {
                    if (auto *dstTC = em.GetComponent<TransformComponent>(dup.GetID()))
                    {
                        dstTC->Transform = srcTC->Transform;
                        dstTC->Transform.Position.x += 10.0f;
                        dstTC->Transform.Position.y -= 10.0f;
                    }
                }
                TEArray<ComponentID> srcCompIDs;
                em.GetAllComponentIDs(s_TargetEntity.GetID(), srcCompIDs);
                auto &registry = ComponentRegistry::Get();
                for (size_t i = 0; i < srcCompIDs.Num(); ++i)
                {
                    const ComponentMetadata *meta = registry.GetMetadataByID(srcCompIDs[i]);
                    if (!meta || !meta->Factory || meta->ClassName == "TagComponent" ||
                        meta->ClassName == "TransformComponent")
                        continue;
                    void *srcRaw = em.GetComponentRaw(s_TargetEntity.GetID(), srcCompIDs[i]);
                    void *dstRaw = meta->Factory(&em, dup.GetID());
                    if (srcRaw && dstRaw)
                    {
                        for (const auto &prop : meta->Properties)
                        {
                            if (prop.SerializeFunc && prop.DeserializeFunc)
                                prop.DeserializeFunc(dstRaw, prop.SerializeFunc(srcRaw));
                        }
                    }
                }
                editor->ClearSelection();
                editor->SelectEntity(dup);
                activeScene->MarkDirty(true);
            }

            if (TimeGUI::BeginMenu("Add Component"))
            {
                for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
                {
                    if (meta.IsInternal)
                        continue;
                    if (TimeGUI::MenuItem(meta.DisplayName.empty() ? className : meta.DisplayName))
                    {
                        if (meta.Factory)
                        {
                            TEString beforeSnap;
                            TEString afterSnap;
                            SceneSerializer::SerializeEntityToString(activeScene.get(), s_TargetEntity, beforeSnap);
                            meta.Factory(&em, s_TargetEntity.GetID());
                            SceneSerializer::SerializeEntityToString(activeScene.get(), s_TargetEntity, afterSnap);
                            const TEString disp = meta.DisplayName.empty() ? className : meta.DisplayName;
                            EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                                "Add Component: " + disp, activeScene, s_TargetEntity.GetID(), beforeSnap, afterSnap));
                            activeScene->MarkDirty(true);
                        }
                    }
                }
                TimeGUI::EndMenu();
            }

            if (TimeGUI::BeginMenu("+ Add Child Entity"))
            {
                if (TimeGUI::MenuItem("Empty Child Entity"))
                {
                    TERef<EditorEntityUndoState> state;
                    const EntityID parentID = s_TargetEntity.GetID();
                    EditorUndoEntry createEntry =
                        EditorUndoActions::MakeCreateEntity(activeScene, "Child Entity", nullptr, &state);
                    createEntry.DoFn = [activeScene, state, parentID]()
                    {
                        if (!activeScene)
                            return;
                        Entity child;
                        if (!state->Snapshot.IsEmpty())
                            child = SceneSerializer::DeserializeEntityFromString(activeScene.get(), state->Snapshot,
                                                                                 state->EntityId);
                        else
                        {
                            child = activeScene->CreateEntity("Child Entity");
                            SceneSerializer::SerializeEntityToString(activeScene.get(), child, state->Snapshot);
                        }
                        if (child.IsValid())
                        {
                            state->EntityId = child.GetID();
                            if (activeScene->GetEntityManager().IsValid(parentID))
                                activeScene->SetParent(child, Entity(parentID, &activeScene->GetEntityManager()));
                            activeScene->MarkDirty(true);
                        }
                    };
                    createEntry.Label = "Create Child Entity";
                    EditorWorld::GetUndoHistory().PushAndExecute(TEMove(createEntry));
                    editor->ClearSelection();
                    if (state->EntityId != NullEntity && em.IsValid(state->EntityId))
                        editor->SelectEntity(Entity(state->EntityId, &em));
                }

                TimeGUI::Separator();

                TEMap<TEString, TEArray<const ComponentMetadata *>> categorizedComponents;
                for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
                {
                    if (meta.IsInternal || !meta.Factory)
                        continue;
                    TEString cat = meta.Category.empty() ? "General" : meta.Category;
                    categorizedComponents[cat].Add(&meta);
                }

                for (const auto &[catName, comps] : categorizedComponents)
                {
                    if (TimeGUI::BeginMenu(catName.c_str()))
                    {
                        for (const ComponentMetadata *m : comps)
                        {
                            const TEString &disp = m->DisplayName.empty() ? m->ClassName : m->DisplayName;
                            if (TimeGUI::MenuItem(disp.c_str()))
                            {
                                TERef<EditorEntityUndoState> state;
                                const EntityID parentID = s_TargetEntity.GetID();
                                auto factoryFn = m->Factory;
                                EditorUndoEntry entry =
                                    EditorUndoActions::MakeCreateEntity(activeScene, disp, nullptr, &state);
                                entry.Label = "Create Child: " + disp;
                                entry.DoFn = [activeScene, state, parentID, disp, factoryFn]()
                                {
                                    if (!activeScene)
                                        return;
                                    Entity child;
                                    if (!state->Snapshot.IsEmpty())
                                        child = SceneSerializer::DeserializeEntityFromString(
                                            activeScene.get(), state->Snapshot, state->EntityId);
                                    else
                                    {
                                        child = activeScene->CreateEntity(disp);
                                        if (factoryFn)
                                            factoryFn(&activeScene->GetEntityManager(), child.GetID());
                                        SceneSerializer::SerializeEntityToString(activeScene.get(), child,
                                                                                 state->Snapshot);
                                    }
                                    if (child.IsValid())
                                    {
                                        state->EntityId = child.GetID();
                                        if (activeScene->GetEntityManager().IsValid(parentID))
                                            activeScene->SetParent(child,
                                                                   Entity(parentID, &activeScene->GetEntityManager()));
                                        activeScene->MarkDirty(true);
                                    }
                                };
                                EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
                                editor->ClearSelection();
                                if (state->EntityId != NullEntity && em.IsValid(state->EntityId))
                                    editor->SelectEntity(Entity(state->EntityId, &em));
                            }
                        }
                        TimeGUI::EndMenu();
                    }
                }
                TimeGUI::EndMenu();
            }

            TimeGUI::Separator();

            if (TimeGUI::MenuItem("Delete Entity (Del)"))
            {
                activeScene->DestroyEntity(s_TargetEntity);
                editor->ClearSelection();
                activeScene->MarkDirty(true);
            }
        }
        else
        {
            // ── Empty Space Context Menu Options ──
            TimeGUI::TextMuted("Viewport Actions");
            TimeGUI::Separator();

            if (TimeGUI::BeginMenu("+ Create Entity"))
            {
                if (TimeGUI::MenuItem("Empty Entity"))
                {
                    Entity e = activeScene->CreateEntity("Empty Entity");
                    editor->ClearSelection();
                    editor->SelectEntity(e);
                    EditorWorld::SaveById("ActiveScene");
                }

                TimeGUI::Separator();

                // Group reflected ECS components into categories matching the Add Entity modal
                TEMap<TEString, TEArray<const ComponentMetadata *>> categorizedComponents;
                for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
                {
                    if (meta.IsInternal || !meta.Factory)
                        continue;
                    TEString cat = meta.Category.empty() ? "General" : meta.Category;
                    categorizedComponents[cat].Add(&meta);
                }

                for (const auto &[catName, comps] : categorizedComponents)
                {
                    if (TimeGUI::BeginMenu(catName.c_str()))
                    {
                        for (const ComponentMetadata *m : comps)
                        {
                            const TEString &disp = m->DisplayName.empty() ? m->ClassName : m->DisplayName;
                            if (TimeGUI::MenuItem(disp.c_str()))
                            {
                                Entity e = activeScene->CreateEntity(disp);
                                if (m->Factory)
                                    m->Factory(&em, e.GetID());
                                editor->ClearSelection();
                                editor->SelectEntity(e);
                                EditorWorld::SaveById("ActiveScene");
                            }
                        }
                        TimeGUI::EndMenu();
                    }
                }

                TimeGUI::EndMenu();
            }

            TimeGUI::Separator();

            if (TimeGUI::MenuItem("Reset Camera to Origin (0, 0)"))
            {
                editor->SetCameraPosition(TEVector(0.0f, 0.0f, 10.0f));
                editor->SetCameraZoom(10.0f);
            }
        }

        TimeGUI::EndPopup();
    }
    else
    {
        s_IsOpen = false;
    }
}
