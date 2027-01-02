#include "PreRequisites.h"
#include "Editor/Panels/InspectorPanel.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Project/Project.hpp"
#include "ComponentRegistry.hpp"
#include "PropertyDrawers.hpp"
#include "Reflection/TEReflection.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "TScriptAsset.hpp"
#include "EditorUtils.hpp"
#include "ECS/ScriptComponent.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"

static void DrawEntityTScriptSlots(EntityManager &em, EntityID entityID, TERef<Scene> activeScene)
{
    ScopedID entityScope(TEString::FromInt64(static_cast<int64_t>(entityID)));
    const UITheme theme = TimeGUI::GetTheme();

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("TScript Slots");

    auto *sc = em.GetComponent<ScriptComponent>(entityID);
    int toRemove = -1;
    if (sc)
    {
        auto &scripts = sc->Scripts;
        for (int i = 0; i < static_cast<int>(scripts.Num()); i++)
        {
            auto &slot = scripts[static_cast<size_t>(i)];
            auto asset = AssetManager::GetAsset<TScriptAsset>(slot.ScriptHandle);
            TEString scriptName =
                asset ? asset->GetName() : ("Script #" + TEString::FromInt64(static_cast<int64_t>(slot.ScriptHandle)));

            ScopedID slotScope(i);
            if (ScopedRow slotRow{6.0f})
            {
                if (TimeGUI::Checkbox("##Enabled", &slot.Enabled))
                {
                    if (activeScene)
                        activeScene->MarkDirty(true);
                }
                TimeGUI::TextColored(theme.Accent, scriptName);
                if (EditorUtils::DangerIconButton("Remove", "UI/DeleteIcon"))
                    toRemove = i;
            }
        }

        if (toRemove >= 0)
        {
            sc->RemoveScriptAt(static_cast<size_t>(toRemove));
            if (activeScene)
                activeScene->MarkDirty(true);
        }
    }

    TEString popupName = "AddScriptPopup_" + TEString::FromInt64(static_cast<int64_t>(entityID));
    if (TimeGUI::Button("+ Add Script##Btn"))
        TimeGUI::OpenPopup(popupName);

    // Drag Drop target on "+ Add Script" button accepting TScript (.teasset) assets
    if (ScopedDragTarget target{})
    {
        const TimeGUIDragDropPayload payload = TimeGUI::AcceptDragDropPayload(TE_DND_ASSET_PATH);
        if (payload.Active && payload.Data)
        {
            TEString path(static_cast<const char *>(payload.Data), payload.DataSize);
            if (path.EndsWith(".teasset", ESearchCase::IgnoreCase) && AssetRegistry::MatchesAssetType(path, "TScript"))
            {
                AssetHandle handle = AssetManager::LoadAsset(path);
                if (handle != 0)
                {
                    auto *targetSC = em.GetComponent<ScriptComponent>(entityID);
                    if (!targetSC)
                        targetSC = em.AddComponent<ScriptComponent>(entityID);
                    if (targetSC)
                        targetSC->AddScript(handle);
                    if (activeScene)
                        activeScene->MarkDirty(true);
                }
            }
        }
    }

    if (ScopedPopup popup{popupName})
    {
        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            auto files = TEFileSystem::GetFiles(assetDir, ".teasset", true);
            bool foundAny = false;
            for (const auto &file : files)
            {
                if (AssetRegistry::MatchesAssetType(file, "TScript"))
                {
                    foundAny = true;
                    if (TimeGUI::MenuItem(file.GetFilename()))
                    {
                        AssetHandle handle = AssetManager::LoadAsset(file);
                        auto *targetSC = em.GetComponent<ScriptComponent>(entityID);
                        if (!targetSC)
                            targetSC = em.AddComponent<ScriptComponent>(entityID);
                        if (targetSC)
                            targetSC->AddScript(handle);
                        if (activeScene)
                            activeScene->MarkDirty(true);
                    }
                }
            }
            if (!foundAny)
                TimeGUI::TextMuted("No Script (.teasset) files found.");
        }
        else
        {
            TimeGUI::TextMuted("No asset directory loaded.");
        }
    }
}

InspectorPanel::InspectorPanel()
{
    m_SearchBar = CreateRef<UISearchBar>("Search properties...", "##InspectorSearchBar");
}

void InspectorPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    WindowConfig wcfg;
    wcfg.Open = &m_Visible;
    ScopedWindow win{GetTitle(), wcfg};
    if (!win)
        return;

    const UITheme theme = TimeGUI::GetTheme();
    auto activeScene = editor->GetActiveScene();
    if (!activeScene)
    {
        TimeGUI::TextMuted("No active scene.");
        return;
    }

    const auto &selectedEntities = editor->GetSelectedEntities();
    if (selectedEntities.IsEmpty() && (m_ShouldOpenAddComponentPopup || m_AddComponentCaptureStage > 0))
    {
        EntityID firstAlive = NullEntity;
        activeScene->GetEntityManager().ForEachAliveEntity(
            [&](EntityID id)
            {
                if (firstAlive == NullEntity)
                    firstAlive = id;
            });
        if (firstAlive != NullEntity)
            editor->SelectEntity(Entity(firstAlive, &activeScene->GetEntityManager()));
    }
    const auto &activeSelection = editor->GetSelectedEntities();
    if (activeSelection.IsEmpty())
    {
        TimeGUI::TextMuted("Select an entity to view properties.");
        return;
    }

    Entity primaryEntity = *activeSelection.begin();
    auto &em = activeScene->GetEntityManager();

    // ── Entity Header ────────────────────────────────────────────────────────
    TEString tagStr = "Entity";
    if (auto *tag = em.GetComponent<TagComponent>(primaryEntity))
        tagStr = tag->Tag;

    const TEString prevTagStr = tagStr;
    if (TimeGUI::InputText("##EntityTagInput", tagStr))
    {
        if (auto *tag = em.GetComponent<TagComponent>(primaryEntity))
        {
            if (tagStr != prevTagStr)
            {
                TEString beforeSnap;
                TEString afterSnap;
                if (editor->GetSceneState() == EditorLayer::SceneState::Edit)
                    SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity, beforeSnap);
                tag->Tag = tagStr;
                activeScene->MarkDirty(true);
                if (editor->GetSceneState() == EditorLayer::SceneState::Edit)
                {
                    SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity, afterSnap);
                    const uint64_t mergeKey =
                        EditorUndoActions::MixKey(0x5441474544495401ull, static_cast<uint64_t>(primaryEntity.GetID()));
                    EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                        "Rename Entity", activeScene, primaryEntity.GetID(), beforeSnap, afterSnap, mergeKey));
                }
            }
        }
    }

    TimeGUI::Separator();

    // Search bar for properties
    if (m_SearchBar)
    {
        m_SearchBar->Draw();
        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
    }

    // ── Render Attached Components ───────────────────────────────────────────
    TEArray<ComponentID> compIDs;
    em.GetAllComponentIDs(primaryEntity.GetID(), compIDs);
    auto &registry = ComponentRegistry::Get();
    for (size_t ci = 0; ci < compIDs.Num(); ++ci)
    {
        const ComponentID cid = compIDs[ci];
        void *comp = em.GetComponentRaw(primaryEntity.GetID(), cid);
        if (!comp)
            continue;

        const ComponentMetadata *meta = registry.GetMetadataByID(cid);
        TEString compName = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(cid));
        if (compName == "ScriptComponent" || compName == "WorldTransformComponent" || compName == "TagComponent")
            continue;
        TEString displayName = (meta && !meta->DisplayName.empty()) ? meta->DisplayName : compName;

        bool compMatchesSearch = !m_SearchBar || m_SearchBar->Matches(displayName) || m_SearchBar->Matches(compName);
        if (!compMatchesSearch)
        {
            bool anyPropMatches = false;
            if (meta)
            {
                for (const auto &prop : meta->Properties)
                {
                    if (m_SearchBar->Matches(prop.DisplayName) || m_SearchBar->Matches(prop.Name))
                    {
                        anyPropMatches = true;
                        break;
                    }
                }
                if (!anyPropMatches)
                {
                    for (const auto &action : meta->EditorActions)
                    {
                        if (m_SearchBar->Matches(action.Label) || m_SearchBar->Matches(action.Category))
                        {
                            anyPropMatches = true;
                            break;
                        }
                    }
                }
            }
            if (!anyPropMatches)
            {
                if (const TEClass *reflCls = TEReflectionRegistry::Get().FindClass(compName))
                {
                    if (reflCls->HasEditorMethods())
                    {
                        const TEArray<TEFunctionDesc> &methods = reflCls->GetMethods();
                        const TEArray<uint32_t> &indices = reflCls->GetEditorMethodIndices();
                        for (size_t ai = 0; ai < indices.Num(); ++ai)
                        {
                            const uint32_t mIdx = indices[ai];
                            if (mIdx >= methods.Num())
                                continue;
                            const TEFunctionDesc &m = methods[mIdx];
                            const TEString &label = m.DisplayName.IsEmpty() ? m.Name : m.DisplayName;
                            if (m_SearchBar->Matches(label) || m_SearchBar->Matches(m.Name) ||
                                m_SearchBar->Matches(m.Category))
                            {
                                anyPropMatches = true;
                                break;
                            }
                        }
                    }
                }
            }
            if (!anyPropMatches)
                continue;
        }

        TEString headerLabel = displayName + "###" + compName + "_" + TEString::FromInt(static_cast<int>(cid));
        bool isProtected = (compName == "TransformComponent" || compName == "TagComponent");

        TimeGUI::BeginRow(4.0f);
        bool headerOpen = TimeGUI::CollapsingHeader(headerLabel, true);
        if (!isProtected)
        {
            const float btnSize = 20.0f;
            bool delClicked = TimeGUI::InvisibleButton(
                "##DelComp_" + compName + "_" + TEString::FromInt(static_cast<int>(cid)), TEVector2(btnSize, btnSize));
            bool delHovered = TimeGUI::IsItemHovered();
            const TEVector4 btnRect = TimeGUI::GetItemRect();
            const TimeGUIDrawList dl = TimeGUI::GetDrawList();
            const TEVector2 bMin(btnRect.x, btnRect.y);
            const TEVector2 bMax(btnRect.x + btnSize, btnRect.y + btnSize);
            if (delHovered)
                dl.AddRectFilled(bMin, bMax, TEColor(theme.Error.r, theme.Error.g, theme.Error.b, 0.72f), 4.0f);
            const uint32_t iconTint = delHovered ? 0xFFFFFFFF : 0xDC6E6ED2;
            if (!UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(bMin.x + 2.0f, bMin.y + 2.0f),
                                             TEVector2(bMax.x - 2.0f, bMax.y - 2.0f), iconTint))
            {
                dl.AddText(TEVector2(bMin.x + 5.0f, bMin.y + 2.0f), "X", delHovered ? theme.TextPrimary : theme.Error);
            }
            if (delClicked)
            {
                editor->QueueComponentDeletion(primaryEntity.GetID(), cid);
                activeScene->MarkDirty(true);
            }
            if (delHovered)
            {
                TimeGUI::BeginTooltip();
                TimeGUI::Text("Remove Component");
                TimeGUI::EndTooltip();
            }
        }
        TimeGUI::EndRow();

        if (headerOpen)
        {
            TimeGUI::PushID(headerLabel);
            if (meta)
            {
                const TEClass *reflCls = TEReflectionRegistry::Get().FindClass(compName);
                for (const auto &prop : meta->Properties)
                {
                    if (prop.Condition && !prop.Condition(comp))
                        continue;

                    if (compName == "TransformComponent" && prop.Name == "Parent")
                        continue;

                    if (meta->IsPropertyHidden(prop.Name))
                        continue;

                    if (m_SearchBar && !compMatchesSearch && !m_SearchBar->Matches(prop.DisplayName) &&
                        !m_SearchBar->Matches(prop.Name))
                        continue;

                    if (prop.DrawFunc)
                    {
                        const TEProperty *reflProp = reflCls ? reflCls->FindProperty(prop.Name) : nullptr;
                        const bool readOnly = reflProp && reflProp->IsReadOnly();
                        TEPropertyDrawContext propCtx =
                            reflProp ? TEPropertyDrawContext::FromProperty(*reflProp) : TEPropertyDrawContext{};
                        TEString beforePropSnap;
                        const bool trackUndo = (editor->GetSceneState() == EditorLayer::SceneState::Edit && !readOnly);
                        if (trackUndo && prop.SerializeFunc)
                        {
                            // Lightweight pre-edit capture only serialized into full entity snapshot when edited
                            beforePropSnap = prop.SerializeFunc(comp);
                        }
                        TimeGUI::PushID(prop.Name);
                        bool edited = false;
                        {
                            ScopedDisabled dis(readOnly);
                            ScopedPropertyDrawContext ctxGuard(reflProp ? &propCtx : nullptr);
                            edited = prop.DrawFunc(comp, prop.DisplayName);
                        }
                        TimeGUI::PopID();
                        if (reflProp && !reflProp->GetTooltip().IsEmpty() && TimeGUI::IsItemHovered())
                            TimeGUI::SetTooltip(reflProp->GetTooltip());
                        if (edited)
                        {
                            TEString afterPropSnap;
                            if (trackUndo && prop.SerializeFunc)
                                afterPropSnap = prop.SerializeFunc(comp);
                            if (trackUndo && prop.SerializeFunc && prop.DeserializeFunc &&
                                afterPropSnap != beforePropSnap)
                            {
                                TEString afterEntitySnap;
                                TEString beforeEntitySnap;
                                SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity,
                                                                         afterEntitySnap);
                                prop.DeserializeFunc(comp, beforePropSnap);
                                SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity,
                                                                         beforeEntitySnap);
                                prop.DeserializeFunc(comp, afterPropSnap);
                                const uint64_t mergeKey = EditorUndoActions::MixString(
                                    EditorUndoActions::MixKey(static_cast<uint64_t>(primaryEntity.GetID()),
                                                              static_cast<uint64_t>(cid)),
                                    prop.Name);
                                EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                                    "Edit " + displayName + "." + prop.DisplayName, activeScene, primaryEntity.GetID(),
                                    beforeEntitySnap, afterEntitySnap, mergeKey));
                            }
                            if (meta->OnPropertyChanged)
                                meta->OnPropertyChanged(&em, primaryEntity.GetID(), comp, prop.Name);
                            activeScene->MarkDirty(true);
                        }
                        else if (TimeGUI::IsItemActive())
                        {
                            activeScene->MarkDirty(true);
                        }
                    }
                }

                if (meta->InspectorDrawer)
                {
                    meta->InspectorDrawer(&em, primaryEntity.GetID(), comp);
                    if (TimeGUI::IsItemActive())
                        activeScene->MarkDirty(true);
                }
            }

            const bool trackActionUndo = (editor->GetSceneState() == EditorLayer::SceneState::Edit);
            const TEString actionFilter = (m_SearchBar && !compMatchesSearch) ? m_SearchBar->GetQuery() : TEString();
            TEString beforeActionSnap;

            TEPropertyDrawerRegistry::Get().DrawEditorActions(
                compName, comp, actionFilter,
                [&](const TEString &)
                {
                    if (trackActionUndo)
                        SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity, beforeActionSnap);
                },
                [&](const TEString &label)
                {
                    if (trackActionUndo)
                    {
                        TEString afterActionSnap;
                        SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity, afterActionSnap);
                        if (afterActionSnap != beforeActionSnap)
                        {
                            EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                                displayName + "." + label, activeScene, primaryEntity.GetID(), beforeActionSnap,
                                afterActionSnap));
                        }
                    }
                    activeScene->MarkDirty(true);
                });

            if (meta && !meta->EditorActions.IsEmpty())
            {
                ScopedID metaActionScope("__EditorActions");
                bool rowOpen = false;
                int32 rowCount = 0;
                TEString lastCat;
                auto closeRow = [&]()
                {
                    if (rowOpen)
                    {
                        TimeGUI::EndRow();
                        rowOpen = false;
                        rowCount = 0;
                    }
                };

                for (size_t ai = 0; ai < meta->EditorActions.Num(); ++ai)
                {
                    const ComponentEditorAction &action = meta->EditorActions[ai];
                    if (!action.Invoke)
                        continue;
                    if (m_SearchBar && !compMatchesSearch && !m_SearchBar->Matches(action.Label) &&
                        !m_SearchBar->Matches(action.Category))
                        continue;

                    if (!action.Category.IsEmpty() && action.Category != lastCat)
                    {
                        closeRow();
                        lastCat = action.Category;
                        TimeGUIToolkit::SectionHeader(lastCat);
                    }

                    if (!rowOpen)
                    {
                        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                        TimeGUI::BeginRow(6.0f);
                        rowOpen = true;
                        rowCount = 0;
                    }

                    const TEString btnLabel = action.Label + "##meta_" + TEString::FromInt(static_cast<int32>(ai));
                    const bool clicked = TimeGUI::Button(btnLabel);
                    if (!action.Tooltip.IsEmpty() && TimeGUI::IsItemHovered())
                        TimeGUI::SetTooltip(action.Tooltip);

                    if (clicked)
                    {
                        TEString beforeSnap;
                        if (trackActionUndo && action.ModifiesScene)
                            SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity, beforeSnap);
                        action.Invoke(&em, primaryEntity.GetID(), comp);
                        if (action.ModifiesScene)
                        {
                            if (trackActionUndo)
                            {
                                TEString afterSnap;
                                SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity, afterSnap);
                                if (afterSnap != beforeSnap)
                                {
                                    EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                                        displayName + "." + action.Label, activeScene, primaryEntity.GetID(),
                                        beforeSnap, afterSnap));
                                }
                            }
                            activeScene->MarkDirty(true);
                        }
                    }

                    ++rowCount;
                    if (rowCount >= 2)
                        closeRow();
                }
                closeRow();
            }

            TimeGUI::PopID();
        }
    }

    DrawEntityTScriptSlots(em, primaryEntity.GetID(), activeScene);

    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

    // ── Add Component Button ─────────────────────────────────────────────────
    const TEVector2 popupSize(468.0f, 500.0f);
    const TEVector2 disp = TimeGUI::GetDisplaySize();
    auto computePopupPos = [&](const TEVector4 &btnRect) -> TEVector2
    {
        const float maxX = Max(8.0f, disp.x - popupSize.x - 8.0f);
        const float maxY = Max(68.0f, disp.y - popupSize.y - 8.0f);
        if (btnRect.z > 0.0f && btnRect.w > 0.0f)
        {
            const float px = Clamp(btnRect.x + btnRect.z - popupSize.x, 8.0f, maxX);
            float py = btnRect.y + btnRect.w + 4.0f;
            if (py + popupSize.y > disp.y - 8.0f)
                py = btnRect.y - popupSize.y - 4.0f;
            return TEVector2(px, Clamp(py, 68.0f, maxY));
        }
        // Button scrolled outside Properties panel viewport: anchor cleanly right-aligned over Properties
        return TEVector2(maxX, Clamp(disp.y - popupSize.y - 16.0f, 68.0f, maxY));
    };

    bool addClicked = TimeGUI::Button("   Add Component", TEVector2(TimeGUI::GetContentWidth(), 28.0f));
    const TEVector4 abRect = TimeGUI::GetItemRect();
    {
        m_LastAddComponentAnchor = computePopupPos(abRect);
        const TEVector2 center(abRect.x + abRect.z * 0.5f - 54.0f, abRect.y + abRect.w * 0.5f);
        const TimeGUIDrawList dl = TimeGUI::GetDrawList();
        UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(center.x - 8.0f, center.y - 8.0f),
                                    TEVector2(center.x + 8.0f, center.y + 8.0f), 0xF5FFFFFF);
    }
    if (m_AddComponentCaptureStage == 2)
    {
        TimeGUI::SetAuditPointer(m_LastAddComponentAnchor, false, false, false);
        m_AddComponentCaptureStage = 1;
    }
    else if (addClicked || m_ShouldOpenAddComponentPopup || m_AddComponentCaptureStage == 1)
    {
        m_AddComponentFilter.Clear();
        m_AddComponentCategory = "All";
        m_ShowAddComponentFilters = false;
        TimeGUI::OpenSizedPopup("AddComponentPopup", computePopupPos(abRect));
        m_ShouldOpenAddComponentPopup = false;
        m_AddComponentCaptureStage = 0;
    }

    if (TimeGUI::BeginSizedPopup("AddComponentPopup", popupSize))
    {
        const UITheme theme = TimeGUI::GetTheme();
        const float innerW = popupSize.x - 16.0f;
        const TimeGUIDrawList popupDl = TimeGUI::GetDrawList();

        // Collect all visible non-UI components and categories (strictly from TE_CLASS metadata)
        TEArray<TEString> categories;
        categories.Add("All");
        TEArray<const ComponentMetadata *> allComps;
        for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
        {
            if (meta.IsInternal || !meta.Factory || meta.Category == "UI")
                continue;
            const TEString cat = meta.Category.IsEmpty() ? TEString("General") : meta.Category;
            if (!categories.Contains(cat))
                categories.Add(cat);
            allComps.Add(&meta);
        }
        if (categories.Num() > 2)
        {
            TEArray<TEString> tail;
            for (size_t i = 1; i < categories.Num(); ++i)
                tail.Add(categories[i]);
            tail.Sort([](const TEString &a, const TEString &b) { return a < b; });
            categories.Clear();
            categories.Add("All");
            for (size_t i = 0; i < tail.Num(); ++i)
                categories.Add(tail[i]);
        }

        // Single clean top bar: SearchIcon + Search input + FilterIcon toggle button
        const bool hasActiveFilter = (m_AddComponentCategory != "All");
        {
            constexpr float iconBoxW = 20.0f;
            constexpr float filterBtnW = 28.0f;
            constexpr float rowGap = 6.0f;
            TimeGUI::BeginRow(rowGap, 26.0f, UIAlign::Center, UIRowFlags::Shrink);
            TimeGUI::Spacer(TEVector2(iconBoxW, 20.0f));
            const TEVector4 sr = TimeGUI::GetItemRect();
            if (sr.z > 0.0f && sr.w > 0.0f)
            {
                const float cx = sr.x + sr.z * 0.5f;
                const float cy = sr.y + sr.w * 0.5f;
                UIIconAtlas::Get().DrawIcon(popupDl, "UI/SearchIcon", TEVector2(cx - 7.0f, cy - 7.0f),
                                            TEVector2(cx + 7.0f, cy + 7.0f), 0xCC9BA5B4);
            }
            const float searchW = Max(120.0f, innerW - iconBoxW - filterBtnW - rowGap * 2.0f - 2.0f);
            TimeGUI::InputTextWithHint("##AddCompFilter", "Search components...", m_AddComponentFilter,
                                       UIDimension::Px(searchW));

            ButtonConfig filterBtnCfg;
            filterBtnCfg.Width = UIDimension::Px(filterBtnW);
            filterBtnCfg.Height = UIDimension::Px(24.0f);
            filterBtnCfg.Tooltip = hasActiveFilter ? ("Filter: " + m_AddComponentCategory + " (click to change)")
                                                   : TEString("Filter by category");
            if (m_ShowAddComponentFilters || hasActiveFilter)
            {
                filterBtnCfg.NormalBg = TEColor(theme.Accent.r, theme.Accent.g, theme.Accent.b, 0.24f);
                filterBtnCfg.HoveredBg = TEColor(theme.Accent.r, theme.Accent.g, theme.Accent.b, 0.36f);
                filterBtnCfg.ActiveBg = TEColor(theme.Accent.r, theme.Accent.g, theme.Accent.b, 0.48f);
            }
            if (TimeGUI::Button("##AddCompFilterToggle", filterBtnCfg))
                m_ShowAddComponentFilters = !m_ShowAddComponentFilters;
            const TEVector4 fr = TimeGUI::GetItemRect();
            if (fr.z > 0.0f && fr.w > 0.0f)
            {
                const float cx = fr.x + fr.z * 0.5f;
                const float cy = fr.y + fr.w * 0.5f;
                const uint32_t filterCol = (m_ShowAddComponentFilters || hasActiveFilter) ? 0xFF6BA6FFu : 0xCC9BA5B4u;
                UIIconAtlas::Get().DrawIcon(popupDl, "UI/FilterIcon", TEVector2(cx - 7.0f, cy - 7.0f),
                                            TEVector2(cx + 7.0f, cy + 7.0f), filterCol);
            }
            TimeGUI::EndRow();
        }

        // Collapsible category filter tray (hidden by default so the popup stays minimal)
        float extraHeaderH = 0.0f;
        if (m_ShowAddComponentFilters)
        {
            constexpr float pillGap = 4.0f;
            constexpr float pillH = 22.0f;
            constexpr float pillRowStride = 26.0f;
            TEArray<TEArray<size_t>> pillRows;
            {
                TEArray<size_t> curRow;
                float rowX = 0.0f;
                for (size_t ci = 0; ci < categories.Num(); ++ci)
                {
                    const float estW = Max(38.0f, TimeGUI::CalcTextSize(categories[ci]).x + 20.0f);
                    if (!curRow.IsEmpty() && (rowX + estW > innerW - 4.0f))
                    {
                        pillRows.Add(curRow);
                        curRow.Clear();
                        rowX = 0.0f;
                    }
                    curRow.Add(ci);
                    rowX += estW + pillGap;
                }
                if (!curRow.IsEmpty())
                    pillRows.Add(curRow);
            }
            TimeGUI::Separator();
            for (size_t ri = 0; ri < pillRows.Num(); ++ri)
            {
                TimeGUI::BeginRow(pillGap, pillH, UIAlign::Center, UIRowFlags::Shrink);
                for (size_t k = 0; k < pillRows[ri].Num(); ++k)
                {
                    const TEString &cat = categories[pillRows[ri][k]];
                    const bool active = (m_AddComponentCategory == cat);
                    const float pillW = Max(38.0f, TimeGUI::CalcTextSize(cat).x + 20.0f);
                    ButtonConfig pillCfg;
                    pillCfg.Width = UIDimension::Px(pillW);
                    pillCfg.Height = UIDimension::Px(20.0f);
                    if (active)
                    {
                        pillCfg.NormalBg = theme.Accent;
                        pillCfg.HoveredBg = theme.AccentHover;
                        pillCfg.ActiveBg = theme.WidgetActive;
                        pillCfg.TextColor = TEColor::White();
                    }
                    if (TimeGUI::Button(cat + "##AddCat_" + cat, pillCfg))
                    {
                        m_AddComponentCategory = cat;
                        m_ShowAddComponentFilters = false;
                    }
                }
                TimeGUI::EndRow();
            }
            extraHeaderH = 8.0f + static_cast<float>(pillRows.Num()) * (pillRowStride + 2.0f);
        }
        else if (hasActiveFilter)
        {
            TimeGUI::BeginRow(6.0f, 22.0f, UIAlign::Center, UIRowFlags::Shrink);
            TimeGUI::TextMuted("Category:");
            TimeGUI::TextColored(theme.Accent, m_AddComponentCategory);
            ButtonConfig clearCfg;
            clearCfg.Width = UIDimension::Fit();
            clearCfg.Height = UIDimension::Px(18.0f);
            if (TimeGUI::Button("Clear##ClearAddCompCat", clearCfg))
                m_AddComponentCategory = "All";
            TimeGUI::EndRow();
            extraHeaderH = 26.0f;
        }
        TimeGUI::Separator();

        // Filter & group visible components strictly by TE_CLASS Category metadata (like AssetEditorHost)
        struct CategoryGroup
        {
            TEString Name;
            TEArray<const ComponentMetadata *> Items;
        };
        TEArray<CategoryGroup> groups;
        const TEString filterLower = m_AddComponentFilter.ToLower();
        for (size_t ci = 1; ci < categories.Num(); ++ci)
        {
            const TEString &catName = categories[ci];
            if (m_AddComponentCategory != "All" && catName != m_AddComponentCategory)
                continue;

            CategoryGroup grp;
            grp.Name = catName;
            for (size_t i = 0; i < allComps.Num(); ++i)
            {
                const ComponentMetadata *meta = allComps[i];
                const TEString metaCat = meta->Category.IsEmpty() ? TEString("General") : meta->Category;
                if (metaCat != catName)
                    continue;
                const TEString &disp = meta->DisplayName.IsEmpty() ? meta->ClassName : meta->DisplayName;
                if (!filterLower.IsEmpty() && !disp.ToLower().Contains(filterLower) &&
                    !metaCat.ToLower().Contains(filterLower) && !meta->ClassName.ToLower().Contains(filterLower))
                    continue;
                grp.Items.Add(meta);
            }
            if (!grp.Items.IsEmpty())
            {
                grp.Items.Sort(
                    [](const ComponentMetadata *a, const ComponentMetadata *b)
                    {
                        const TEString &da = a->DisplayName.IsEmpty() ? a->ClassName : a->DisplayName;
                        const TEString &db = b->DisplayName.IsEmpty() ? b->ClassName : b->DisplayName;
                        return da < db;
                    });
                groups.Add(grp);
            }
        }

        const float listH = Max(140.0f, popupSize.y - 54.0f - extraHeaderH);
        if (ScopedPanel gridPanel{"##AddCompGrid", TEVector2(innerW, listH), false})
        {
            if (groups.IsEmpty())
            {
                TimeGUI::Spacer(TEVector2(0.0f, 16.0f));
                TimeGUI::TextMuted("No matching components.");
            }
            else
            {
                constexpr int32_t kCols = 3;
                constexpr float kGap = 6.0f;
                const float cardW = Max(104.0f, (innerW - 18.0f - kGap * (kCols - 1)) / static_cast<float>(kCols));
                const float cardH = 66.0f;
                const TimeGUIDrawList dl = TimeGUI::GetDrawList();

                for (size_t gi = 0; gi < groups.Num(); ++gi)
                {
                    const CategoryGroup &grp = groups[gi];
                    if (gi > 0)
                        TimeGUI::Spacer(TEVector2(0.0f, 6.0f));

                    TimeGUI::BeginRow(6.0f, 18.0f, UIAlign::Center, UIRowFlags::Shrink);
                    TimeGUI::TextColored(theme.Accent, grp.Name);
                    TimeGUI::TextMuted("(" + TEString::FromUInt64(grp.Items.Num()) + ")");
                    TimeGUI::EndRow();

                    for (size_t idx = 0; idx < grp.Items.Num(); idx += static_cast<size_t>(kCols))
                    {
                        TimeGUI::BeginRow(kGap, cardH, UIAlign::Center, UIRowFlags::Shrink);
                        for (int32_t col = 0; col < kCols && (idx + static_cast<size_t>(col)) < grp.Items.Num(); ++col)
                        {
                            const ComponentMetadata *meta = grp.Items[idx + static_cast<size_t>(col)];
                            const TEString &disp = meta->DisplayName.IsEmpty() ? meta->ClassName : meta->DisplayName;
                            TEString shortLabel = disp;
                            const float maxLabelW = cardW - 14.0f;
                            if (TimeGUI::CalcTextSize(shortLabel).x > maxLabelW)
                            {
                                while (shortLabel.Length() > 3 &&
                                       TimeGUI::CalcTextSize(shortLabel + "..").x > maxLabelW)
                                {
                                    shortLabel = shortLabel.Left(shortLabel.Length() - 1);
                                }
                                shortLabel += "..";
                            }
                            const bool hasIcon =
                                !meta->IconKey.IsEmpty() && (UIIconAtlas::Get().Find(meta->IconKey) != nullptr);

                            ButtonConfig cardCfg;
                            cardCfg.Width = UIDimension::Px(cardW);
                            cardCfg.Height = UIDimension::Px(cardH);
                            cardCfg.NormalBg =
                                TEColor(theme.WidgetBase.r, theme.WidgetBase.g, theme.WidgetBase.b, 0.72f);
                            cardCfg.HoveredBg = TEColor(theme.Accent.r, theme.Accent.g, theme.Accent.b, 0.22f);
                            cardCfg.ActiveBg = TEColor(theme.Accent.r, theme.Accent.g, theme.Accent.b, 0.34f);
                            cardCfg.TextColor = TEColor(0.0f, 0.0f, 0.0f, 0.0f);

                            const bool picked = TimeGUI::Button("##CompCard_" + meta->ClassName, cardCfg);
                            const TEVector4 rect = TimeGUI::GetItemRect();
                            const bool hovered = TimeGUI::IsItemHovered();

                            if (rect.z > 0.0f && rect.w > 0.0f)
                            {
                                const TEVector2 rMin(rect.x, rect.y);
                                const TEVector2 rMax(rect.x + rect.z, rect.y + rect.w);
                                const TEColor borderCol = hovered ? theme.Accent : TEColor(1.0f, 1.0f, 1.0f, 0.08f);
                                dl.AddRect(rMin, rMax, borderCol, 6.0f, 1.0f);

                                // Strict ComponentMetadata::IconKey only (zero category fallback)
                                const float textY = hasIcon ? (rect.y + 42.0f) : (rect.y + (rect.w - 14.0f) * 0.5f);
                                if (hasIcon)
                                {
                                    const float iconSz = 24.0f;
                                    const float ix = rect.x + (rect.z - iconSz) * 0.5f;
                                    const float iy = rect.y + 10.0f;
                                    UIIconAtlas::Get().DrawIcon(dl, meta->IconKey, TEVector2(ix, iy),
                                                                TEVector2(ix + iconSz, iy + iconSz), 0xFFE6ECF5);
                                }

                                const TEVector2 tSize = TimeGUI::CalcTextSize(shortLabel);
                                const float tx = rect.x + Max(4.0f, (rect.z - tSize.x) * 0.5f);
                                dl.AddText(TEVector2(tx, textY), shortLabel,
                                           hovered ? TEColor::White() : theme.TextPrimary, 12.0f);
                            }

                            if (hovered)
                            {
                                TimeGUI::SetTooltip(disp + "\nCategory: " + grp.Name + "\nType: " + meta->ClassName);
                            }

                            if (picked)
                            {
                                TEString beforeSnap;
                                TEString afterSnap;
                                const bool trackUndo = (editor->GetSceneState() == EditorLayer::SceneState::Edit);
                                if (trackUndo)
                                    SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity,
                                                                             beforeSnap);
                                meta->Factory(&em, primaryEntity.GetID());
                                if (trackUndo)
                                {
                                    SceneSerializer::SerializeEntityToString(activeScene.get(), primaryEntity,
                                                                             afterSnap);
                                    EditorWorld::GetUndoHistory().PushExecuted(EditorUndoActions::MakeEntitySnapshot(
                                        "Add Component: " + disp, activeScene, primaryEntity.GetID(), beforeSnap,
                                        afterSnap));
                                }
                                activeScene->MarkDirty(true);
                                TimeGUI::CloseSizedPopup("AddComponentPopup");
                            }
                        }
                        TimeGUI::EndRow();
                    }
                }
            }
        }
        TimeGUI::EndSizedPopup();
    }
}

static EditorPanelComponent BuildInspectorPanelDesc()
{
    auto panel = CreateRef<InspectorPanel>();
    UICaptureTargetDesc cap;
    cap.TargetId = "popup/add_component";
    cap.Category = EUICaptureCategory::Popup;
    cap.Description = "Inspector Add Component Popup";
    cap.WarmupFrames = 7u;
    cap.SupportsInputAudit = true;
    cap.PrepareFn = [panel](const TEString &)
    {
        EditorWorld::SetPanelOpen("Inspector", true);
        panel->RequestOpenAddComponentForCapture();
        return true;
    };
    cap.RestoreFn = [panel]()
    {
        panel->ClearAddComponentCapture();
        TimeGUI::ClearAuditPointer();
        TimeGUI::CloseSizedPopup("AddComponentPopup");
    };
    EditorWorld::RegisterCaptureTarget(cap);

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
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(InspectorPanel, BuildInspectorPanelDesc);
