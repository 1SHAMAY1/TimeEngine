#include "PreRequisites.h"
#include "Editor/Panels/SceneHierarchyPanel.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Log.h"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "FolderComponent.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "ViewportContextMenu.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "Input.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/History/EditorUndoActions.hpp"

static Entity s_ContextEntity = Entity();
static bool s_ShouldOpenHierarchyContextMenu = false;

SceneHierarchyPanel::SceneHierarchyPanel()
{
    m_SearchBar = CreateRef<UISearchBar>("Search entities...", "##HierarchySearchBar");
    m_CreateModalSearchBar =
        CreateRef<UISearchBar>("Search Entity or Component type...", "##CreateEntityModalSearchBar");
}

void SceneHierarchyPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;
    m_LastEditor = editor;

    WindowConfig wcfg;
    wcfg.Open = &m_Visible;
    ScopedWindow win{GetTitle(), wcfg};
    if (!win)
        return;

    const UITheme theme = TimeGUI::GetTheme();
    m_Focused = TimeGUI::IsWindowFocused();
    m_Hovered = TimeGUI::IsWindowHovered();

    auto activeScene = editor->GetActiveScene();
    if (!activeScene)
    {
        TimeGUI::TextMuted("No active scene.");
        return;
    }

    // Top Search Bar
    if (m_SearchBar)
    {
        m_SearchBar->Draw();
        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
    }

    auto &em = activeScene->GetEntityManager();
    static TEArray<EntityID> s_AliveEntitiesScratch;
    s_AliveEntitiesScratch.Clear();
    const size_t aliveCount = em.GetAliveCount();
    if (s_AliveEntitiesScratch.Capacity() < aliveCount)
        s_AliveEntitiesScratch.Reserve(aliveCount);
    em.ForEachAliveEntity([&](EntityID id) { s_AliveEntitiesScratch.Add(id); });
    const TEArray<EntityID> &aliveEntities = s_AliveEntitiesScratch;

    // ── Professional + Add Entity Button (Opens Top-Most EditorModalSystem Dialog) ──
    if (TimeGUI::Button("+ Add Entity", TEVector2(TimeGUI::GetContentWidth(), 28.0f)))
    {
        OpenCreateEntityModal();
    }

    TimeGUI::Separator();
    const TEVector4 listTopRect = TimeGUI::GetItemRect();
    const TEVector2 listAvail = TimeGUI::GetAvailableRegion();

    // ── Entity Tree Nodes (Recursive hierarchy with zero-overhead cached action buttons) ──
    HierarchyDrawContext drawCtx;
    drawCtx.ActiveMode = EditorWorld::GetActiveMode();
    drawCtx.HasSearchFilter = (m_SearchBar && !m_SearchBar->GetQuery().IsEmpty());
    drawCtx.HasSelection = !editor->GetSelectedEntities().empty();
    drawCtx.InputAllowed = TimeGUI::IsCurrentWindowInputAllowed() && !TimeGUI::IsAnyModalOrPopupOpen();
    drawCtx.LeftClicked = drawCtx.InputAllowed && TimeGUI::IsMouseClicked(0);
    drawCtx.LeftMouseDown = drawCtx.InputAllowed && TimeGUI::IsMouseDown(0);
    drawCtx.DragPayloadActive = TimeGUI::GetDragDropPayload().Active;
    drawCtx.MousePos = TimeGUI::GetMousePos();
    if (listAvail.y > 16.0f)
    {
        drawCtx.ClipMinY = listTopRect.y - 32.0f;
        drawCtx.ClipMaxY = listTopRect.y + listAvail.y + 32.0f;
    }
    drawCtx.SuccessFill = TEColor(theme.Success.r * 0.28f, theme.Success.g * 0.28f, theme.Success.b * 0.28f, 0.90f);
    drawCtx.SuccessHover = TEColor(theme.Success.r * 0.44f, theme.Success.g * 0.44f, theme.Success.b * 0.44f, 0.96f);
    drawCtx.SuccessBorder = TEColor(theme.Success.r, theme.Success.g, theme.Success.b, 0.80f);
    drawCtx.BtnFill = theme.WidgetBase;
    drawCtx.BtnHover = theme.WidgetHover;
    drawCtx.BtnBorder = theme.Border;
    {
        const UIIconAtlas &atlas = UIIconAtlas::Get();
        drawCtx.AtlasTexID = atlas.GetTextureID();
        if (const UIAtlasEntry *addEntry = atlas.Find("UI/AddIcon"))
        {
            drawCtx.AddUVMin = addEntry->UVMin;
            drawCtx.AddUVMax = addEntry->UVMax;
            drawCtx.HasAddIcon = true;
        }
        if (const UIAtlasEntry *delEntry = atlas.Find("UI/DeleteIcon"))
        {
            drawCtx.DelUVMin = delEntry->UVMin;
            drawCtx.DelUVMax = delEntry->UVMax;
            drawCtx.HasDelIcon = true;
        }
    }

    Entity entityToDelete;
    for (EntityID entityID : aliveEntities)
    {
        Entity entity(entityID, &em);
        auto *tc = em.GetComponent<TransformComponent>(entity);
        if (!tc || tc->Parent == 0 || !em.IsValid(tc->Parent))
            DrawEntityNode(entityID, em, editor, entityToDelete, drawCtx);
    }

    // Drop on empty hierarchy window area moves entity to scene root
    if (drawCtx.DragPayloadActive)
        EditorDragDropSystem::ExecuteTarget(DragDropTargetContext::SceneHierarchy, (void *)0, editor);

    if (entityToDelete.IsValid())
    {
        EditorWorld::GetUndoHistory().PushAndExecute(EditorUndoActions::MakeDestroyEntity(activeScene, entityToDelete));
        editor->ClearSelection();
    }

    // Render active Scene Hierarchy Context Menu
    if (s_ShouldOpenHierarchyContextMenu)
    {
        TimeGUI::OpenPopup("SceneHierarchyContextMenu");
        s_ShouldOpenHierarchyContextMenu = false;
    }

    if (TimeGUI::BeginPopup("SceneHierarchyContextMenu"))
    {
        TE_CORE_INFO("[Hierarchy] Rendering SceneHierarchyContextMenu for entity ID: {0}",
                     (uint64_t)s_ContextEntity.GetID());
        bool hasEntity = s_ContextEntity.IsValid() && em.IsValid(s_ContextEntity.GetID());
        if (hasEntity)
        {
            TEString entityName = "Entity (" + TEString::FromInt64(static_cast<int64_t>(s_ContextEntity.GetID())) + ")";
            if (auto *tag = em.GetComponent<TagComponent>(s_ContextEntity))
                entityName = tag->Tag;

            TimeGUI::TextMuted(entityName);
            TimeGUI::Separator();

            if (TimeGUI::BeginMenu("Add Component"))
            {
                for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
                {
                    if (meta.IsInternal)
                        continue;
                    TEString label = (meta.DisplayName.empty() ? className : meta.DisplayName) + "##" + className;
                    if (TimeGUI::MenuItem(label))
                    {
                        if (meta.Factory)
                        {
                            TEString beforeSnap;
                            TEString afterSnap;
                            SceneSerializer::SerializeEntityToString(activeScene.get(), s_ContextEntity, beforeSnap);
                            meta.Factory(&em, s_ContextEntity.GetID());
                            SceneSerializer::SerializeEntityToString(activeScene.get(), s_ContextEntity, afterSnap);
                            const TEString disp = meta.DisplayName.empty() ? className : meta.DisplayName;
                            EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                                "Add Component: " + disp, activeScene, s_ContextEntity.GetID(), beforeSnap, afterSnap));
                            editor->SelectEntity(s_ContextEntity, false, false);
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
                    const EntityID parentID = s_ContextEntity.GetID();
                    EditorUndoEntry entry =
                        EditorUndoActions::MakeCreateEntity(activeScene, "Child Entity", nullptr, &state);
                    entry.Label = "Create Child Entity";
                    entry.DoFn = [activeScene, state, parentID]()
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
                    EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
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
                                const EntityID parentID = s_ContextEntity.GetID();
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

            if (TimeGUI::MenuItem("New Folder"))
            {
                TERef<EditorEntityUndoState> state;
                const EntityID parentID = hasEntity ? s_ContextEntity.GetID() : NullEntity;
                EditorUndoEntry entry = EditorUndoActions::MakeCreateEntity(activeScene, "New Folder", nullptr, &state);
                entry.Label = "Create Folder";
                entry.DoFn = [activeScene, state, parentID]()
                {
                    if (!activeScene)
                        return;
                    Entity folder;
                    if (!state->Snapshot.IsEmpty())
                        folder = SceneSerializer::DeserializeEntityFromString(activeScene.get(), state->Snapshot,
                                                                              state->EntityId);
                    else
                    {
                        folder = activeScene->CreateEntity("New Folder");
                        folder.AddComponent<FolderComponent>();
                        SceneSerializer::SerializeEntityToString(activeScene.get(), folder, state->Snapshot);
                    }
                    if (folder.IsValid())
                    {
                        state->EntityId = folder.GetID();
                        if (parentID != NullEntity && activeScene->GetEntityManager().IsValid(parentID))
                            activeScene->SetParent(folder, Entity(parentID, &activeScene->GetEntityManager()));
                        activeScene->MarkDirty(true);
                    }
                };
                EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
                editor->ClearSelection();
                if (state->EntityId != NullEntity && em.IsValid(state->EntityId))
                    editor->SelectEntity(Entity(state->EntityId, &em));
            }

            if (!editor->GetSelectedEntities().IsEmpty())
            {
                if (TimeGUI::MenuItem("Group Selected (Ctrl+G)"))
                {
                    auto folderState = CreateRef<EditorEntityUndoState>();
                    folderState->Name = "New Folder";
                    struct ReparentPair
                    {
                        EntityID ChildId = NullEntity;
                        EntityID OldParentId = NullEntity;
                    };
                    auto pairs = CreateRef<TEArray<ReparentPair>>();
                    for (Entity sel : editor->GetSelectedEntities())
                    {
                        if (!sel.IsValid())
                            continue;
                        EntityID oldP = NullEntity;
                        if (auto *tc = em.GetComponent<TransformComponent>(sel))
                            oldP = tc->Parent;
                        pairs->Add({sel.GetID(), oldP});
                    }
                    EditorUndoEntry grp;
                    grp.Label = "Group Selected into Folder";
                    grp.DoFn = [activeScene, folderState, pairs]()
                    {
                        if (!activeScene)
                            return;
                        Entity folder;
                        if (!folderState->Snapshot.IsEmpty())
                            folder = SceneSerializer::DeserializeEntityFromString(
                                activeScene.get(), folderState->Snapshot, folderState->EntityId);
                        else
                        {
                            folder = activeScene->CreateEntity("New Folder");
                            folder.AddComponent<FolderComponent>();
                            SceneSerializer::SerializeEntityToString(activeScene.get(), folder, folderState->Snapshot);
                        }
                        if (!folder.IsValid())
                            return;
                        folderState->EntityId = folder.GetID();
                        auto &mgr = activeScene->GetEntityManager();
                        for (size_t i = 0; i < pairs->Num(); ++i)
                        {
                            const EntityID cid = (*pairs)[i].ChildId;
                            if (cid != folder.GetID() && mgr.IsValid(cid))
                                activeScene->SetParent(Entity(cid, &mgr), folder);
                        }
                        activeScene->MarkDirty(true);
                    };
                    grp.UndoFn = [activeScene, folderState, pairs]()
                    {
                        if (!activeScene)
                            return;
                        auto &mgr = activeScene->GetEntityManager();
                        for (size_t i = 0; i < pairs->Num(); ++i)
                        {
                            const EntityID cid = (*pairs)[i].ChildId;
                            const EntityID op = (*pairs)[i].OldParentId;
                            if (mgr.IsValid(cid))
                                activeScene->SetParent(Entity(cid, &mgr), (op != NullEntity && mgr.IsValid(op))
                                                                              ? Entity(op, &mgr)
                                                                              : Entity());
                        }
                        if (folderState->EntityId != NullEntity && mgr.IsValid(folderState->EntityId))
                        {
                            Entity f(folderState->EntityId, &mgr);
                            SceneSerializer::SerializeEntityToString(activeScene.get(), f, folderState->Snapshot);
                            activeScene->DestroyEntity(f);
                        }
                        activeScene->MarkDirty(true);
                    };
                    EditorWorld::GetUndoHistory().PushAndExecute(TEMove(grp));
                    editor->ClearSelection();
                    if (folderState->EntityId != NullEntity && em.IsValid(folderState->EntityId))
                        editor->SelectEntity(Entity(folderState->EntityId, &em));
                }
            }

            if (hasEntity && em.HasComponent<FolderComponent>(s_ContextEntity))
            {
                if (TimeGUI::MenuItem("Ungroup Folder (Ctrl+Shift+G)"))
                {
                    EntityID folderParentId = NullEntity;
                    if (auto *tc = em.GetComponent<TransformComponent>(s_ContextEntity))
                        folderParentId = tc->Parent;
                    TEArray<EntityID> childrenCopy;
                    TETransformHierarchyCollectChildren(em, s_ContextEntity.GetID(), childrenCopy);
                    TEArray<EditorUndoEntry> steps;
                    for (EntityID childId : childrenCopy)
                    {
                        if (em.IsValid(childId))
                            steps.Add(EditorUndoActions::MakeReparentEntity(activeScene, childId,
                                                                            s_ContextEntity.GetID(), folderParentId));
                    }
                    steps.Add(EditorUndoActions::MakeDestroyEntity(activeScene, s_ContextEntity));
                    EditorWorld::GetUndoHistory().PushAndExecute(
                        EditorUndoActions::MakeBatch("Ungroup Folder", TEMove(steps)));
                    editor->ClearSelection();
                }
            }

            TimeGUI::Separator();

            if (TimeGUI::MenuItem("Duplicate Entity"))
            {
                editor->SelectEntity(s_ContextEntity, false, false);
                editor->DuplicateSelectedEntities();
            }

            if (TimeGUI::MenuItem("Delete Entity (Del)"))
            {
                EditorWorld::GetUndoHistory().PushAndExecute(
                    EditorUndoActions::MakeDestroyEntity(activeScene, s_ContextEntity));
                editor->ClearSelection();
            }
        }
        else
        {
            if (TimeGUI::MenuItem("New Folder"))
            {
                TERef<EditorEntityUndoState> state;
                EditorUndoEntry entry = EditorUndoActions::MakeCreateEntity(activeScene, "New Folder", nullptr, &state);
                entry.Label = "Create Folder";
                entry.DoFn = [activeScene, state]()
                {
                    if (!activeScene)
                        return;
                    Entity folder;
                    if (!state->Snapshot.IsEmpty())
                        folder = SceneSerializer::DeserializeEntityFromString(activeScene.get(), state->Snapshot,
                                                                              state->EntityId);
                    else
                    {
                        folder = activeScene->CreateEntity("New Folder");
                        folder.AddComponent<FolderComponent>();
                        SceneSerializer::SerializeEntityToString(activeScene.get(), folder, state->Snapshot);
                    }
                    if (folder.IsValid())
                    {
                        state->EntityId = folder.GetID();
                        activeScene->MarkDirty(true);
                    }
                };
                EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
                editor->ClearSelection();
                if (state->EntityId != NullEntity && em.IsValid(state->EntityId))
                    editor->SelectEntity(Entity(state->EntityId, &em));
            }
            if (!editor->GetSelectedEntities().IsEmpty())
            {
                if (TimeGUI::MenuItem("Group Selected (Ctrl+G)"))
                {
                    auto folderState = CreateRef<EditorEntityUndoState>();
                    folderState->Name = "New Folder";
                    struct ReparentPair
                    {
                        EntityID ChildId = NullEntity;
                        EntityID OldParentId = NullEntity;
                    };
                    auto pairs = CreateRef<TEArray<ReparentPair>>();
                    for (Entity sel : editor->GetSelectedEntities())
                    {
                        if (!sel.IsValid())
                            continue;
                        EntityID oldP = NullEntity;
                        if (auto *tc = em.GetComponent<TransformComponent>(sel))
                            oldP = tc->Parent;
                        pairs->Add({sel.GetID(), oldP});
                    }
                    EditorUndoEntry grp;
                    grp.Label = "Group Selected into Folder";
                    grp.DoFn = [activeScene, folderState, pairs]()
                    {
                        if (!activeScene)
                            return;
                        Entity folder;
                        if (!folderState->Snapshot.IsEmpty())
                            folder = SceneSerializer::DeserializeEntityFromString(
                                activeScene.get(), folderState->Snapshot, folderState->EntityId);
                        else
                        {
                            folder = activeScene->CreateEntity("New Folder");
                            folder.AddComponent<FolderComponent>();
                            SceneSerializer::SerializeEntityToString(activeScene.get(), folder, folderState->Snapshot);
                        }
                        if (!folder.IsValid())
                            return;
                        folderState->EntityId = folder.GetID();
                        auto &mgr = activeScene->GetEntityManager();
                        for (size_t i = 0; i < pairs->Num(); ++i)
                        {
                            const EntityID cid = (*pairs)[i].ChildId;
                            if (cid != folder.GetID() && mgr.IsValid(cid))
                                activeScene->SetParent(Entity(cid, &mgr), folder);
                        }
                        activeScene->MarkDirty(true);
                    };
                    grp.UndoFn = [activeScene, folderState, pairs]()
                    {
                        if (!activeScene)
                            return;
                        auto &mgr = activeScene->GetEntityManager();
                        for (size_t i = 0; i < pairs->Num(); ++i)
                        {
                            const EntityID cid = (*pairs)[i].ChildId;
                            const EntityID op = (*pairs)[i].OldParentId;
                            if (mgr.IsValid(cid))
                                activeScene->SetParent(Entity(cid, &mgr), (op != NullEntity && mgr.IsValid(op))
                                                                              ? Entity(op, &mgr)
                                                                              : Entity());
                        }
                        if (folderState->EntityId != NullEntity && mgr.IsValid(folderState->EntityId))
                        {
                            Entity f(folderState->EntityId, &mgr);
                            SceneSerializer::SerializeEntityToString(activeScene.get(), f, folderState->Snapshot);
                            activeScene->DestroyEntity(f);
                        }
                        activeScene->MarkDirty(true);
                    };
                    EditorWorld::GetUndoHistory().PushAndExecute(TEMove(grp));
                    editor->ClearSelection();
                    if (folderState->EntityId != NullEntity && em.IsValid(folderState->EntityId))
                        editor->SelectEntity(Entity(folderState->EntityId, &em));
                }
            }
        }
        TimeGUI::EndPopup();
    }
}

void SceneHierarchyPanel::DrawEntityNode(EntityID entityID, EntityManager &em, TERef<EditorLayer> editor,
                                         Entity &entityToDelete, const HierarchyDrawContext &ctx)
{
    Entity entity(entityID, &em);
    const TagComponent *tag = em.GetComponent<TagComponent>(entity);
    TEString entityName = tag ? tag->Tag : ("Entity (" + TEString::FromInt64(static_cast<int64_t>(entityID)) + ")");

    if (ctx.HasSearchFilter && !m_SearchBar->Matches(entityName))
        return;

    EditorModeComponent *activeMode = ctx.ActiveMode;
    const bool canSelect = (!activeMode || activeMode->CanSelectEntity(entity));
    const bool isSelected = canSelect && ctx.HasSelection &&
                            (editor->GetSelectedEntities().find(entity) != editor->GetSelectedEntities().end());

    auto *tc = em.GetComponent<TransformComponent>(entity);
    const bool hasChildren = tc && tc->HasChildren();
    const bool isFolder = em.HasComponent<FolderComponent>(entity);
    if (isFolder)
        entityName = "[Folder] " + entityName;

    const bool isLeaf = (!isFolder && !hasChildren);
    ctx.LabelScratch = entityName;
    ctx.LabelScratch += "##Entity_";
    ctx.LabelScratch += TEString::FromInt64(static_cast<int64_t>(entityID));

    bool nodeOpen = TimeGUI::TreeNode(ctx.LabelScratch, false, isSelected, isLeaf);
    const TEVector4 rowRect = TimeGUI::GetItemRect();
    const bool rowVisible = (rowRect.y + rowRect.w >= ctx.ClipMinY) && (rowRect.y <= ctx.ClipMaxY);

    bool hitActionBtn = false;
    if (canSelect && rowVisible && rowRect.z > 56.0f && rowRect.w > 4.0f)
    {
        const float btnSize = 22.0f;
        const float gap = 4.0f;
        const float actionsW = btnSize * 2.0f + gap;
        const float startX = rowRect.x + rowRect.z - actionsW - 8.0f;
        const float startY = rowRect.y + (rowRect.w - btnSize) * 0.5f;
        const TEVector2 addMin(startX, startY);
        const TEVector2 addMax(startX + btnSize, startY + btnSize);
        const TEVector2 delMin(startX + btnSize + gap, startY);
        const TEVector2 delMax(delMin.x + btnSize, startY + btnSize);

        const bool addHovered = ctx.InputAllowed && ctx.MousePos.x >= addMin.x && ctx.MousePos.x <= addMax.x &&
                                ctx.MousePos.y >= addMin.y && ctx.MousePos.y <= addMax.y;
        const bool delHovered = ctx.InputAllowed && ctx.MousePos.x >= delMin.x && ctx.MousePos.x <= delMax.x &&
                                ctx.MousePos.y >= delMin.y && ctx.MousePos.y <= delMax.y;
        hitActionBtn = addHovered || delHovered;

        const TimeGUIDrawList dl = TimeGUI::GetDrawList();
        dl.AddRectFilled(addMin, addMax, addHovered ? ctx.SuccessHover : ctx.SuccessFill, 4.0f);
        dl.AddRect(addMin, addMax, ctx.SuccessBorder, 4.0f, 1.0f);
        if (ctx.AtlasTexID != 0 && ctx.HasAddIcon)
        {
            const TEVector2 c(addMin.x + btnSize * 0.5f, addMin.y + btnSize * 0.5f);
            dl.AddImage(ctx.AtlasTexID, TEVector2(c.x - 7.0f, c.y - 7.0f), TEVector2(c.x + 7.0f, c.y + 7.0f),
                        ctx.AddUVMin, ctx.AddUVMax, TEColor::White());
        }
        if (addHovered)
        {
            TimeGUI::SetTooltip("Add Component / Action");
            if (ctx.LeftClicked)
            {
                editor->SelectEntity(entity, false, false);
                s_ContextEntity = entity;
                s_ShouldOpenHierarchyContextMenu = true;
            }
        }

        dl.AddRectFilled(delMin, delMax, delHovered ? ctx.BtnHover : ctx.BtnFill, 4.0f);
        dl.AddRect(delMin, delMax, ctx.BtnBorder, 4.0f, 1.0f);
        if (ctx.AtlasTexID != 0 && ctx.HasDelIcon)
        {
            const TEVector2 c(delMin.x + btnSize * 0.5f, delMin.y + btnSize * 0.5f);
            dl.AddImage(ctx.AtlasTexID, TEVector2(c.x - 7.0f, c.y - 7.0f), TEVector2(c.x + 7.0f, c.y + 7.0f),
                        ctx.DelUVMin, ctx.DelUVMax, TEColor::White());
        }
        if (delHovered)
        {
            TimeGUI::SetTooltip("Delete Entity");
            if (ctx.LeftClicked)
            {
                entityToDelete = entity;
            }
        }
    }

    const bool rowHovered = rowVisible && TimeGUI::IsItemHovered();
    if (canSelect && !hitActionBtn)
    {
        if (ctx.LeftMouseDown && (rowHovered || TimeGUI::IsItemActive()))
            EditorDragDropSystem::BeginSourceEntity((uint64_t)entityID, entityName);
        if (ctx.DragPayloadActive && rowHovered)
            EditorDragDropSystem::ExecuteTarget(DragDropTargetContext::SceneHierarchy, (void *)(uintptr_t)entityID,
                                                editor);
    }

    if (canSelect && !hitActionBtn && rowHovered && TimeGUI::IsItemClicked(0))
    {
        bool multiSelect = Input::IsKeyPressed(Key::LeftControl) || Input::IsKeyPressed(Key::RightControl);
        editor->SelectEntity(entity, false, multiSelect);
    }
    if (!canSelect && rowHovered)
    {
        TimeGUI::BeginTooltip();
        TimeGUI::Text("Not selectable in " + activeMode->Name + " mode");
        TimeGUI::EndTooltip();
    }
    if (canSelect && !hitActionBtn && rowHovered && TimeGUI::IsItemClicked(1))
    {
        editor->SelectEntity(entity, false, false);
        s_ContextEntity = entity;
        s_ShouldOpenHierarchyContextMenu = true;
    }

    if (nodeOpen)
    {
        if (tc)
        {
            TETransformHierarchyForEachChild(em, entityID,
                                             [&](EntityID childID)
                                             {
                                                 if (em.IsValid(childID))
                                                     DrawEntityNode(childID, em, editor, entityToDelete, ctx);
                                             });
        }
        TimeGUI::TreePop();
    }
}

bool SceneHierarchyPanel::OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    if (!editor || !m_Focused)
        return false;

    if (shortcutId == "Editor_Copy")
    {
        editor->CopySelectedEntities();
        return true;
    }
    if (shortcutId == "Editor_Paste")
    {
        editor->PasteSelectedEntities();
        return true;
    }
    if (shortcutId == "Editor_Duplicate")
    {
        editor->DuplicateSelectedEntities();
        return true;
    }
    if (shortcutId == "Editor_DeleteSelected")
    {
        if (!editor->GetSelectedEntities().IsEmpty())
        {
            editor->TriggerDeleteSelectedEntities();
            return true;
        }
        return false;
    }
    if (shortcutId == "Editor_ClearSelection")
    {
        editor->ClearSelection();
        return true;
    }
    if (shortcutId == "Editor_GroupSelected")
    {
        auto activeScene = editor->GetActiveScene();
        if (activeScene && !editor->GetSelectedEntities().IsEmpty())
        {
            auto &em = activeScene->GetEntityManager();
            auto folderState = CreateRef<EditorEntityUndoState>();
            folderState->Name = "New Folder";
            struct ReparentPair
            {
                EntityID ChildId = NullEntity;
                EntityID OldParentId = NullEntity;
            };
            auto pairs = CreateRef<TEArray<ReparentPair>>();
            for (Entity sel : editor->GetSelectedEntities())
            {
                if (!sel.IsValid())
                    continue;
                EntityID oldP = NullEntity;
                if (auto *tc = em.GetComponent<TransformComponent>(sel))
                    oldP = tc->Parent;
                pairs->Add({sel.GetID(), oldP});
            }
            EditorUndoEntry grp;
            grp.Label = "Group Selected into Folder";
            grp.DoFn = [activeScene, folderState, pairs]()
            {
                if (!activeScene)
                    return;
                Entity folder;
                if (!folderState->Snapshot.IsEmpty())
                    folder = SceneSerializer::DeserializeEntityFromString(activeScene.get(), folderState->Snapshot,
                                                                          folderState->EntityId);
                else
                {
                    folder = activeScene->CreateEntity("New Folder");
                    folder.AddComponent<FolderComponent>();
                    SceneSerializer::SerializeEntityToString(activeScene.get(), folder, folderState->Snapshot);
                }
                if (!folder.IsValid())
                    return;
                folderState->EntityId = folder.GetID();
                auto &mgr = activeScene->GetEntityManager();
                for (size_t i = 0; i < pairs->Num(); ++i)
                {
                    const EntityID cid = (*pairs)[i].ChildId;
                    if (cid != folder.GetID() && mgr.IsValid(cid))
                        activeScene->SetParent(Entity(cid, &mgr), folder);
                }
                activeScene->MarkDirty(true);
            };
            grp.UndoFn = [activeScene, folderState, pairs]()
            {
                if (!activeScene)
                    return;
                auto &mgr = activeScene->GetEntityManager();
                for (size_t i = 0; i < pairs->Num(); ++i)
                {
                    const EntityID cid = (*pairs)[i].ChildId;
                    const EntityID op = (*pairs)[i].OldParentId;
                    if (mgr.IsValid(cid))
                        activeScene->SetParent(Entity(cid, &mgr),
                                               (op != NullEntity && mgr.IsValid(op)) ? Entity(op, &mgr) : Entity());
                }
                if (folderState->EntityId != NullEntity && mgr.IsValid(folderState->EntityId))
                {
                    Entity f(folderState->EntityId, &mgr);
                    SceneSerializer::SerializeEntityToString(activeScene.get(), f, folderState->Snapshot);
                    activeScene->DestroyEntity(f);
                }
                activeScene->MarkDirty(true);
            };
            EditorWorld::GetUndoHistory().PushAndExecute(TEMove(grp));
            editor->ClearSelection();
            if (folderState->EntityId != NullEntity && em.IsValid(folderState->EntityId))
                editor->SelectEntity(Entity(folderState->EntityId, &em));
            return true;
        }
        return false;
    }
    if (shortcutId == "Editor_UngroupSelected")
    {
        auto activeScene = editor->GetActiveScene();
        if (activeScene)
        {
            auto &em = activeScene->GetEntityManager();
            TEArray<EditorUndoEntry> steps;
            for (Entity sel : editor->GetSelectedEntities())
            {
                if (sel.IsValid() && em.HasComponent<FolderComponent>(sel))
                {
                    EntityID folderParentId = NullEntity;
                    if (auto *tc = em.GetComponent<TransformComponent>(sel))
                        folderParentId = tc->Parent;
                    TEArray<EntityID> childrenCopy;
                    TETransformHierarchyCollectChildren(em, sel.GetID(), childrenCopy);
                    for (EntityID childId : childrenCopy)
                    {
                        if (em.IsValid(childId))
                            steps.Add(EditorUndoActions::MakeReparentEntity(activeScene, childId, sel.GetID(),
                                                                            folderParentId));
                    }
                    steps.Add(EditorUndoActions::MakeDestroyEntity(activeScene, sel));
                }
            }
            if (!steps.IsEmpty())
            {
                EditorWorld::GetUndoHistory().PushAndExecute(
                    EditorUndoActions::MakeBatch("Ungroup Folder(s)", TEMove(steps)));
                editor->ClearSelection();
                return true;
            }
        }
        return false;
    }
    return false;
}

void SceneHierarchyPanel::DrawCreateEntityModal()
{
    if (!m_ShowCreateEntityModal)
        return;

    TERef<EditorLayer> editor = m_LastEditor.lock();
    TERef<Scene> activeScene = editor ? editor->GetActiveScene() : nullptr;

    if (!TimeGUI::BeginModal("Create New Entity", &m_ShowCreateEntityModal, TEVector2(880.0f, 620.0f)))
        return;

    const UITheme theme = TimeGUI::GetTheme();
    if (m_CreateModalSearchBar)
    {
        m_CreateModalSearchBar->Draw();
        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
    }

    TimeGUI::BeginRow(8.0f);
    if (TimeGUI::BeginPanel("##PresetCategoryTree", TEVector2(350.0f, 440.0f), true))
    {
        if (!m_CreateModalSearchBar || m_CreateModalSearchBar->Matches("Empty Entity"))
        {
            bool isSelected = (m_SelectedPresetName == "Empty Entity");
            if (TimeGUI::Selectable("  Empty Entity", isSelected))
                m_SelectedPresetName = "Empty Entity";
        }

        TEMap<TEString, TEArray<const ComponentMetadata *>> categorizedComponents;
        for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
        {
            if (meta.IsInternal || !meta.Factory)
                continue;
            const TEString &disp = meta.DisplayName.empty() ? meta.ClassName : meta.DisplayName;
            TEString cat = meta.Category.empty() ? "General" : meta.Category;
            if (m_CreateModalSearchBar && !m_CreateModalSearchBar->Matches(disp) &&
                !m_CreateModalSearchBar->Matches(cat))
                continue;

            categorizedComponents[cat].push_back(&meta);
        }

        for (const auto &[category, comps] : categorizedComponents)
        {
            if (TimeGUI::TreeNode(category, true))
            {
                for (const ComponentMetadata *m : comps)
                {
                    const TEString &disp = m->DisplayName.empty() ? m->ClassName : m->DisplayName;
                    bool isSelected = (m_SelectedPresetName == disp);
                    if (TimeGUI::Selectable("  " + disp, isSelected))
                        m_SelectedPresetName = disp;
                }
                TimeGUI::TreePop();
            }
        }
        TimeGUI::EndPanel();
    }

    if (ScopedPanel details{"##PresetDetails", TEVector2(470.0f, 440.0f), true})
    {
        TimeGUI::TextColored(theme.Accent, m_SelectedPresetName);
        TimeGUI::Separator();

        if (m_SelectedPresetName == "Empty Entity")
            TimeGUI::Text("A blank entity with a Transform component located at the origin.");
        else
            TimeGUI::Text("Preset configured with components and defaults for " + m_SelectedPresetName + ".");
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    const float btnWidth = 110.0f;
    TimeGUI::BeginRow(8.0f);
    if (EditorUtils::SuccessButton("Create", TEVector2(btnWidth, 28.0f)))
    {
        if (editor && activeScene)
        {
            auto &em = activeScene->GetEntityManager();
            if (m_SelectedPresetName == "Empty Entity")
            {
                TERef<EditorEntityUndoState> state;
                EditorWorld::GetUndoHistory().PushAndExecute(
                    EditorUndoActions::MakeCreateEntity(activeScene, "Empty Entity", nullptr, &state));
                editor->ClearSelection();
                Entity e(state ? state->EntityId : 0, &em);
                if (e.IsValid())
                    editor->SelectEntity(e);
            }
            else
            {
                for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
                {
                    if (meta.IsInternal || !meta.Factory)
                        continue;
                    const TEString &disp = meta.DisplayName.empty() ? meta.ClassName : meta.DisplayName;
                    if (disp == m_SelectedPresetName)
                    {
                        auto factory = meta.Factory;
                        TERef<EditorEntityUndoState> state;
                        EditorWorld::GetUndoHistory().PushAndExecute(EditorUndoActions::MakeCreateEntity(
                            activeScene, disp,
                            [factory](EntityID id, EntityManager *mgr)
                            {
                                if (mgr && factory)
                                    factory(mgr, id);
                            },
                            &state));
                        editor->ClearSelection();
                        Entity e(state ? state->EntityId : 0, &em);
                        if (e.IsValid())
                            editor->SelectEntity(e);
                        break;
                    }
                }
            }
        }
        m_ShowCreateEntityModal = false;
    }

    if (TimeGUI::Button("Cancel", TEVector2(btnWidth, 28.0f)))
    {
        m_ShowCreateEntityModal = false;
    }
    TimeGUI::EndRow();

    TimeGUI::EndModal();
}

static EditorPanelComponent BuildSceneHierarchyPanelDesc()
{
    auto panel = CreateRef<SceneHierarchyPanel>();

    EditorModalComponent modal;
    modal.ModalId = "create_entity";
    modal.Title = "Create New Entity";
    modal.Priority = 130;
    modal.IsOpenFn = [panel]() { return panel->IsCreateEntityModalOpen(); };
    modal.DrawFn = [panel]() { panel->DrawCreateEntityModal(); };
    modal.OpenForCaptureFn = [panel](const TEString &) { panel->OpenCreateEntityModal(); };
    modal.CloseForCaptureFn = [panel]() { panel->CloseCreateEntityModal(); };
    EditorWorld::RegisterModal(modal);

    UICaptureTargetDesc hCap;
    hCap.TargetId = "popup/hierarchy_context";
    hCap.Category = EUICaptureCategory::Popup;
    hCap.Description = "Scene Hierarchy Context Action Menu";
    hCap.WarmupFrames = 4u;
    hCap.SupportsInputAudit = true;
    hCap.PrepareFn = [panel](const TEString &)
    {
        EditorWorld::SetPanelOpen("SceneHierarchy", true);
        s_ShouldOpenHierarchyContextMenu = true;
        return true;
    };
    hCap.RestoreFn = []()
    {
        s_ShouldOpenHierarchyContextMenu = false;
        TimeGUI::CloseCurrentPopup();
    };
    EditorWorld::RegisterCaptureTarget(hCap);

    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = panel->GetDefaultDockPriority();
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = true;
    desc.ManagesOwnWindow = true;
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.OnShortcutFn = [panel](const TEString &sc, TERef<EditorLayer> ed) { return panel->OnShortcut(sc, ed); };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(SceneHierarchyPanel, BuildSceneHierarchyPanelDesc);
