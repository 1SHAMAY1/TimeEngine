#include "PreRequisites.h"
#include "Editor/Panels/SceneHierarchyPanel.hpp"
#include "EditorMode.hpp"
#include "Log.h"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "FolderComponent.hpp"
#include "EditorSaveManager.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "ViewportContextMenu.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "TimeGUI.hpp"
#include "Editor/DragDrop/DragDropManager.hpp"
#include "Editor/History/EditorCommandHistory.hpp"
#include "Editor/History/Commands/CreateEntityCommand.hpp"
#include "Editor/History/Commands/DestroyEntityCommand.hpp"

static Entity s_ContextEntity = Entity();
static bool s_ShouldOpenHierarchyContextMenu = false;

SceneHierarchyPanel::SceneHierarchyPanel() : IEditorPanel("Scene Hierarchy")
{
    m_SearchBar = CreateRef<UISearchBar>("Search entities...", "##HierarchySearchBar");
    m_CreateModalSearchBar =
        CreateRef<UISearchBar>("Search Entity or Component type...", "##CreateEntityModalSearchBar");
}

void SceneHierarchyPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    TimeGUI::Begin(GetTitle().c_str(), &m_Visible);

    m_Focused = TimeGUI::IsWindowFocused(TimeGUIFocusedFlags_RootAndChildWindows);
    m_Hovered = TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_RootAndChildWindows);

    auto activeScene = editor->GetActiveScene();
    if (!activeScene)
    {
        TimeGUI::TextDisabled("No active scene.");
        TimeGUI::End();
        return;
    }

    // Top Search Bar
    if (m_SearchBar)
    {
        m_SearchBar->Draw();
        TimeGUI::Spacing();
    }

    auto &em = activeScene->GetEntityManager();
    TEArray<EntityID> aliveEntities;
    aliveEntities.Reserve(em.GetAliveCount());
    em.ForEachAliveEntity([&](EntityID id) { aliveEntities.Add(id); });

    // ── Professional + Add Entity Button (Opens Modal Dialog) ─────────────────
    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.18f, 0.60f, 0.28f, 0.90f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.24f, 0.72f, 0.35f, 1.0f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonActive, TEVector4(0.14f, 0.48f, 0.22f, 1.0f));
    if (TimeGUI::Button("+ Add Entity", TEVector2(-1, 28)))
    {
        m_ShowCreateEntityModal = true;
        m_SelectedPresetName = "Empty Entity";
        TimeGUI::OpenPopup("Create New Entity");
    }
    TimeGUI::PopStyleColor(3);

    // ── Categorized Modal Dialog with Search Bar ──────────────────────────────
    TEVector2 displaySize = TimeGUI::GetIO().DisplaySize;
    TEVector2 centerPos = TEVector2(displaySize.x * 0.5f, displaySize.y * 0.5f);
    TimeGUI::SetNextWindowPos(centerPos, TimeGUICond_Appearing, TEVector2(0.5f, 0.5f));
    TimeGUI::SetNextWindowSize(TEVector2(880.0f, 620.0f), TimeGUICond_Appearing);
    if (TimeGUI::BeginPopupModal("Create New Entity", &m_ShowCreateEntityModal))
    {
        // 1. Search Bar at Top
        if (m_CreateModalSearchBar)
        {
            m_CreateModalSearchBar->Draw();
            TimeGUI::Spacing();
        }

        // 2. Split Area: Category Tree (Left 40%) + Details/Preview (Right 60%)
        TimeGUI::Columns(2, "CreateEntityColumns", true);
        TimeGUI::SetColumnWidth(0, 350.0f);

        TimeGUI::BeginChild("##PresetCategoryTree", TEVector2(0, 470.0f), true);

        // Standard "Empty Entity"
        if (!m_CreateModalSearchBar || m_CreateModalSearchBar->Matches("Empty Entity"))
        {
            bool isSelected = (m_SelectedPresetName == "Empty Entity");
            if (TimeGUI::Selectable("  Empty Entity", isSelected))
            {
                m_SelectedPresetName = "Empty Entity";
            }
        }

        // Group reflected ECS components by category (excluding internal components)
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
            if (TimeGUI::TreeNodeEx(category.c_str(), TimeGUITreeNodeFlags_DefaultOpen))
            {
                for (const ComponentMetadata *m : comps)
                {
                    const TEString &disp = m->DisplayName.empty() ? m->ClassName : m->DisplayName;
                    bool isSelected = (m_SelectedPresetName == disp);
                    if (TimeGUI::Selectable(("  " + disp).c_str(), isSelected))
                    {
                        m_SelectedPresetName = disp;
                    }
                }
                TimeGUI::TreePop();
            }
        }

        TimeGUI::EndChild();

        // Right Column: Details & Description
        TimeGUI::NextColumn();
        TimeGUI::BeginChild("##PresetDetails", TEVector2(0, 470.0f), true);
        TimeGUI::TextColored(TEVector4(0.35f, 0.70f, 1.0f, 1.0f), "%s", m_SelectedPresetName.c_str());
        TimeGUI::Separator();

        if (m_SelectedPresetName == "Empty Entity")
        {
            TimeGUI::TextWrapped("A blank entity with a Transform component located at the origin.");
        }
        else
        {
            TimeGUI::TextWrapped("Preset configured with components and defaults for %s.",
                                 m_SelectedPresetName.c_str());
        }

        TimeGUI::EndChild();
        TimeGUI::Columns(1);

        TimeGUI::Separator();
        TimeGUI::Spacing();

        // 3. Footer Action Buttons (Create / Cancel)
        float btnWidth = 110.0f;
        TimeGUI::SetCursorPosX(TimeGUI::GetWindowWidth() - (btnWidth * 2.0f + 24.0f));

        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.20f, 0.45f, 0.85f, 0.95f));
        if (EditorUtils::SuccessButton("Create", TEVector2(btnWidth, 28.0f)))
        {
            if (m_SelectedPresetName == "Empty Entity")
            {
                auto cmd = CreateRef<CreateEntityCommand>(activeScene, "Empty Entity");
                EditorCommandHistory::Get().ExecuteCommand(cmd);
                editor->ClearSelection();
                Entity e(cmd->GetCreatedEntityID(), &em);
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
                        auto cmd = CreateRef<CreateEntityCommand>(
                            activeScene, disp,
                            [factory](EntityID id, EntityManager *mgr)
                            {
                                if (mgr && factory)
                                    factory(mgr, id);
                            });
                        EditorCommandHistory::Get().ExecuteCommand(cmd);
                        editor->ClearSelection();
                        Entity e(cmd->GetCreatedEntityID(), &em);
                        if (e.IsValid())
                            editor->SelectEntity(e);
                        break;
                    }
                }
            }
            m_ShowCreateEntityModal = false;
            TimeGUI::CloseCurrentPopup();
        }
        TimeGUI::PopStyleColor();

        TimeGUI::SameLine(0, 8.0f);
        if (TimeGUI::Button("Cancel", TEVector2(btnWidth, 26.0f)))
        {
            m_ShowCreateEntityModal = false;
            TimeGUI::CloseCurrentPopup();
        }

        TimeGUI::EndPopup();
    }

    TimeGUI::Separator();

    // ── Entity Tree Nodes (Recursive hierarchy with action buttons) ───────────
    TimeGUI::PushStyleVar(TimeGUIStyleVar_FramePadding, TEVector2(6.0f, 6.0f));
    TimeGUI::PushStyleVar(TimeGUIStyleVar_ItemSpacing, TEVector2(4.0f, 4.0f));

    Entity entityToDelete;
    for (EntityID entityID : aliveEntities)
    {
        Entity entity(entityID, &em);
        auto *tc = em.GetComponent<TransformComponent>(entity);
        // Only draw root entities at the top level
        if (!tc || tc->Parent == 0 || !em.IsValid(tc->Parent))
        {
            DrawEntityNode(entityID, em, editor, entityToDelete);
        }
    }

    // Drop on empty hierarchy window area moves entity to scene root
    DragDropManager::ExecuteTarget(DragDropTargetContext::SceneHierarchy, (void *)0, editor);

    TimeGUI::PopStyleVar(2);

    if (entityToDelete.IsValid())
    {
        auto cmd = CreateRef<DestroyEntityCommand>(activeScene, entityToDelete);
        EditorCommandHistory::Get().ExecuteCommand(cmd);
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

            TimeGUI::TextDisabled(entityName);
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
                            meta.Factory(&em, s_ContextEntity.GetID());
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
                    Entity child = activeScene->CreateEntity("Child Entity");
                    activeScene->SetParent(child, s_ContextEntity);
                    editor->ClearSelection();
                    editor->SelectEntity(child);
                    activeScene->MarkDirty(true);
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
                                Entity child = activeScene->CreateEntity(disp);
                                if (m->Factory)
                                    m->Factory(&em, child.GetID());
                                activeScene->SetParent(child, s_ContextEntity);
                                editor->ClearSelection();
                                editor->SelectEntity(child);
                                activeScene->MarkDirty(true);
                            }
                        }
                        TimeGUI::EndMenu();
                    }
                }
                TimeGUI::EndMenu();
            }

            if (TimeGUI::MenuItem("📁 New Folder"))
            {
                Entity folder = activeScene->CreateEntity("New Folder");
                folder.AddComponent<FolderComponent>();
                if (hasEntity)
                {
                    activeScene->SetParent(folder, s_ContextEntity);
                }
                editor->ClearSelection();
                editor->SelectEntity(folder);
                activeScene->MarkDirty(true);
            }

            if (!editor->GetSelectedEntities().IsEmpty())
            {
                if (TimeGUI::MenuItem("🗂 Group Selected (Ctrl+G)"))
                {
                    Entity folder = activeScene->CreateEntity("New Folder");
                    folder.AddComponent<FolderComponent>();
                    for (Entity sel : editor->GetSelectedEntities())
                    {
                        if (sel.IsValid() && sel != folder)
                        {
                            activeScene->SetParent(sel, folder);
                        }
                    }
                    editor->ClearSelection();
                    editor->SelectEntity(folder);
                    activeScene->MarkDirty(true);
                }
            }

            if (hasEntity && em.HasComponent<FolderComponent>(s_ContextEntity))
            {
                if (TimeGUI::MenuItem("Ungroup Folder (Ctrl+Shift+G)"))
                {
                    auto *tc = em.GetComponent<TransformComponent>(s_ContextEntity);
                    if (tc)
                    {
                        Entity folderParent = tc->Parent != 0 ? Entity(tc->Parent, &em) : Entity();
                        TEArray<EntityID> childrenCopy;
                        TETransformHierarchyCollectChildren(em, s_ContextEntity.GetID(), childrenCopy);
                        for (EntityID childId : childrenCopy)
                        {
                            if (em.IsValid(childId))
                            {
                                activeScene->SetParent(Entity(childId, &em), folderParent);
                            }
                        }
                    }
                    auto cmd = CreateRef<DestroyEntityCommand>(activeScene, s_ContextEntity);
                    EditorCommandHistory::Get().ExecuteCommand(cmd);
                    editor->ClearSelection();
                }
            }

            TimeGUI::Separator();

            if (TimeGUI::MenuItem("Duplicate Entity"))
            {
                Entity dup = activeScene->CreateEntity(entityName + " (Copy)");
                if (auto *srcTC = em.GetComponent<TransformComponent>(s_ContextEntity.GetID()))
                {
                    if (auto *dstTC = em.GetComponent<TransformComponent>(dup.GetID()))
                    {
                        dstTC->Transform = srcTC->Transform;
                        dstTC->Transform.Position.x += 1.0f;
                        dstTC->Transform.Position.y -= 1.0f;
                    }
                }
                TEArray<ComponentID> srcCompIDs;
                em.GetAllComponentIDs(s_ContextEntity.GetID(), srcCompIDs);
                auto &registry = ComponentRegistry::Get();
                for (size_t i = 0; i < srcCompIDs.Num(); ++i)
                {
                    const ComponentMetadata *meta = registry.GetMetadataByID(srcCompIDs[i]);
                    if (!meta || !meta->Factory || meta->ClassName == "TagComponent" ||
                        meta->ClassName == "TransformComponent")
                        continue;
                    void *srcRaw = em.GetComponentRaw(s_ContextEntity.GetID(), srcCompIDs[i]);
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

            if (TimeGUI::MenuItem("Delete Entity (Del)"))
            {
                auto cmd = CreateRef<DestroyEntityCommand>(activeScene, s_ContextEntity);
                EditorCommandHistory::Get().ExecuteCommand(cmd);
                editor->ClearSelection();
            }
        }
        else
        {
            if (TimeGUI::MenuItem("📁 New Folder"))
            {
                Entity folder = activeScene->CreateEntity("New Folder");
                folder.AddComponent<FolderComponent>();
                editor->ClearSelection();
                editor->SelectEntity(folder);
                activeScene->MarkDirty(true);
            }
            if (!editor->GetSelectedEntities().IsEmpty())
            {
                if (TimeGUI::MenuItem("🗂 Group Selected (Ctrl+G)"))
                {
                    Entity folder = activeScene->CreateEntity("New Folder");
                    folder.AddComponent<FolderComponent>();
                    for (Entity sel : editor->GetSelectedEntities())
                    {
                        if (sel.IsValid() && sel != folder)
                        {
                            activeScene->SetParent(sel, folder);
                        }
                    }
                    editor->ClearSelection();
                    editor->SelectEntity(folder);
                    activeScene->MarkDirty(true);
                }
            }
        }
        TimeGUI::EndPopup();
    }

    TimeGUI::End();
}

void SceneHierarchyPanel::DrawEntityNode(EntityID entityID, EntityManager &em, TERef<EditorLayer> editor,
                                         Entity &entityToDelete)
{
    Entity entity(entityID, &em);
    TEString entityName = "Entity (" + TEString::FromInt64(static_cast<int64_t>(entityID)) + ")";
    if (auto *tag = em.GetComponent<TagComponent>(entity))
    {
        entityName = tag->Tag;
    }

    if (m_SearchBar && !m_SearchBar->Matches(entityName))
        return;

    EditorMode *activeMode = EditorModeRegistry::GetActiveMode();
    const bool canSelect = (!activeMode || activeMode->CanSelectEntity(entity));
    bool isSelected = canSelect && (editor->GetSelectedEntities().find(entity) != editor->GetSelectedEntities().end());

    auto *tc = em.GetComponent<TransformComponent>(entity);
    bool hasChildren = tc && tc->HasChildren();

    TimeGUITreeNodeFlags flags = TimeGUITreeNodeFlags_OpenOnArrow | TimeGUITreeNodeFlags_SpanAvailWidth |
                                 TimeGUITreeNodeFlags_FramePadding | TimeGUITreeNodeFlags_AllowOverlap;
    if (isSelected)
        flags |= TimeGUITreeNodeFlags_Selected;
    bool isFolder = em.HasComponent<FolderComponent>(entity);
    if (isFolder)
    {
        entityName = "📁 " + entityName;
    }
    else if (!hasChildren)
    {
        flags |= TimeGUITreeNodeFlags_Leaf;
    }

    if (!canSelect)
    {
        TimeGUI::PushStyleColor(TimeGUICol_Text, TEVector4(0.50f, 0.54f, 0.60f, 0.55f));
    }
    bool nodeOpen = TimeGUI::TreeNodeEx((void *)(uintptr_t)entityID, (int)flags, entityName);
    if (!canSelect)
    {
        TimeGUI::PopStyleColor();
    }

    // Drag Source & Drop Target
    if (canSelect)
    {
        DragDropManager::BeginSourceEntity((uint64_t)entityID, entityName);
        DragDropManager::ExecuteTarget(DragDropTargetContext::SceneHierarchy, (void *)(uintptr_t)entityID, editor);
    }

    // Left Click = Selection
    if (canSelect && TimeGUI::IsItemClicked(0))
    {
        bool multiSelect = TimeGUI::GetIO().KeyCtrl;
        editor->SelectEntity(entity, false, multiSelect);
    }
    if (!canSelect && TimeGUI::IsItemHovered())
    {
        TimeGUI::SetTooltip("Not selectable in " + activeMode->GetName() + " mode");
    }
    // Right Click = Select & Open Context Menu
    if (canSelect && TimeGUI::IsItemClicked(1))
    {
        editor->SelectEntity(entity, false, false);
        s_ContextEntity = entity;
        s_ShouldOpenHierarchyContextMenu = true;
    }

    if (canSelect)
    {
        // Right-aligned action buttons on the same row
        float btnSize = 22.0f;
        float spacing = 4.0f;
        TimeGUI::SameLine(TimeGUI::GetWindowWidth() - (btnSize * 2.0f + spacing + 24.0f));

        // 1. '+' Action Button (Launches Context Menu for this entity)
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.20f, 0.25f, 0.35f, 0.70f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.24f, 0.65f, 0.35f, 0.95f));
        if (EditorUtils::SuccessButton(
                (TEString("##AddAction_") + TEString::FromInt64(static_cast<int64_t>(entityID))).c_str(),
                TEVector2(btnSize, btnSize)))
        {
            TE_CORE_INFO("[Hierarchy] '+' button clicked on entity '{0}' (ID: {1})", entityName, (uint64_t)entityID);
            editor->SelectEntity(entity, false, false);
            s_ContextEntity = entity;
            s_ShouldOpenHierarchyContextMenu = true;
        }
        TEVector2 addMin = TimeGUI::GetItemRectMin();
        TEVector2 addCenter = TEVector2(addMin.x + btnSize * 0.5f, addMin.y + btnSize * 0.5f);
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(addCenter.x - 7.0f, addCenter.y - 7.0f),
                                    TEVector2(addCenter.x + 7.0f, addCenter.y + 7.0f), 0xFFFFFFFF);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Add Component / Action");
        TimeGUI::PopStyleColor(2);

        TimeGUI::SameLine(0, spacing);

        // 2. Red 'X' Delete Button
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.65f, 0.18f, 0.18f, 0.70f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.85f, 0.22f, 0.22f, 0.95f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonActive, TEVector4(0.50f, 0.12f, 0.12f, 1.0f));
        if (TimeGUI::Button((TEString("##DelAction_") + TEString::FromInt64(static_cast<int64_t>(entityID))).c_str(),
                            TEVector2(btnSize, btnSize)))
        {
            TE_CORE_INFO("[Hierarchy] 'X' remove button clicked on entity '{0}' (ID: {1})", entityName,
                         (uint64_t)entityID);
            entityToDelete = entity;
        }
        TEVector2 delMin = TimeGUI::GetItemRectMin();
        TEVector2 delCenter = TEVector2(delMin.x + btnSize * 0.5f, delMin.y + btnSize * 0.5f);
        UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(delCenter.x - 7.0f, delCenter.y - 7.0f),
                                    TEVector2(delCenter.x + 7.0f, delCenter.y + 7.0f), 0xFFFFFFFF);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Delete Entity");
        TimeGUI::PopStyleColor(3);
    }

    if (nodeOpen)
    {
        if (tc)
        {
            TETransformHierarchyForEachChild(em, entityID,
                                             [&](EntityID childID)
                                             {
                                                 if (em.IsValid(childID))
                                                 {
                                                     DrawEntityNode(childID, em, editor, entityToDelete);
                                                 }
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
            Entity folder = activeScene->CreateEntity("New Folder");
            folder.AddComponent<FolderComponent>();
            for (Entity sel : editor->GetSelectedEntities())
            {
                if (sel.IsValid() && sel != folder)
                {
                    activeScene->SetParent(sel, folder);
                }
            }
            editor->ClearSelection();
            editor->SelectEntity(folder);
            activeScene->MarkDirty(true);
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
            for (Entity sel : editor->GetSelectedEntities())
            {
                if (sel.IsValid() && em.HasComponent<FolderComponent>(sel))
                {
                    auto *tc = em.GetComponent<TransformComponent>(sel);
                    if (tc)
                    {
                        Entity folderParent = tc->Parent != 0 ? Entity(tc->Parent, &em) : Entity();
                        TEArray<EntityID> childrenCopy;
                        TETransformHierarchyCollectChildren(em, sel.GetID(), childrenCopy);
                        for (EntityID childId : childrenCopy)
                        {
                            if (em.IsValid(childId))
                            {
                                activeScene->SetParent(Entity(childId, &em), folderParent);
                            }
                        }
                    }
                    auto cmd = CreateRef<DestroyEntityCommand>(activeScene, sel);
                    EditorCommandHistory::Get().ExecuteCommand(cmd);
                }
            }
            editor->ClearSelection();
            return true;
        }
        return false;
    }
    return false;
}

TE_REGISTER_EDITOR_PANEL(SceneHierarchyPanel);
