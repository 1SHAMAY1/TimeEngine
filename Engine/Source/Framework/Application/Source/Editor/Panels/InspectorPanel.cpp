#include "PreRequisites.h"
#include "Editor/Panels/InspectorPanel.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Project/Project.hpp"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "TilemapComponent.hpp"
#include "SubSceneComponent.hpp"
#include "EditorMode.hpp"
#include "Editor/Modes/TilemapPainterMode.hpp"
#include "TScriptAsset.hpp"
#include "EditorSaveManager.hpp"
#include "EditorUtils.hpp"
#include "ECS/ScriptComponent.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Editor/DragDrop/DragDropManager.hpp"

static void DrawEntityTScriptSlots(EntityManager &em, EntityID entityID, TERef<Scene> activeScene)
{
    TimeGUI::PushID(TEString::FromInt64(static_cast<int64_t>(entityID)));

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(0.9f, 0.75f, 0.3f, 1.0f), "TScript Slots");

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

            TimeGUI::PushID(i);
            if (TimeGUI::Checkbox("##Enabled", &slot.Enabled))
            {
                if (activeScene)
                    activeScene->MarkDirty(true);
            }
            TimeGUI::SameLine();
            TimeGUI::TextColored(TEColor(0.85f, 0.65f, 1.0f, 1.0f), "%s", scriptName.c_str());
            TimeGUI::SameLine();
            if (TimeGUI::SmallButton("Remove"))
            {
                toRemove = i;
            }
            TimeGUI::PopID();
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
    {
        TimeGUI::OpenPopup(popupName);
    }

    // Drag Drop target on "+ Add Script" button accepting TScript (.teasset) assets
    if (TimeGUI::BeginDragDropTarget())
    {
        if (const auto *payload = TimeGUI::AcceptDragDropPayload(TE_DND_ASSET_PATH))
        {
            TEString path((const char *)payload->Data, payload->DataSize);
            if (path.EndsWith(".teasset", ESearchCase::IgnoreCase) &&
                AssetRegistry::MatchesAssetType(path, "TScript"))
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
        TimeGUI::EndDragDropTarget();
    }

    if (TimeGUI::BeginPopup(popupName))
    {
        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.empty() && TEFileSystem::Exists(assetDir))
        {
            auto files = TEFileSystem::GetFiles(assetDir, ".teasset", true);
            bool foundAny = false;
            for (const auto &file : files)
            {
                if (AssetRegistry::MatchesAssetType(file, "TScript"))
                {
                    foundAny = true;
                    if (TimeGUI::MenuItem(file.GetFilename().c_str()))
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
            {
                TimeGUI::TextDisabled("No Script (.teasset) files found.");
            }
        }
        else
        {
            TimeGUI::TextDisabled("No asset directory loaded.");
        }
        TimeGUI::EndPopup();
    }

    TimeGUI::PopID();
}

InspectorPanel::InspectorPanel() : IEditorPanel("Inspector")
{
    m_SearchBar = CreateRef<UISearchBar>("Search properties...", "##InspectorSearchBar");
}

void InspectorPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    TimeGUI::Begin(GetTitle().c_str(), &m_Visible);

    auto activeScene = editor->GetActiveScene();
    if (!activeScene)
    {
        TimeGUI::TextDisabled("No active scene.");
        TimeGUI::End();
        return;
    }

    const auto &selectedEntities = editor->GetSelectedEntities();
    if (selectedEntities.empty())
    {
        TimeGUI::TextDisabled("Select an entity to view properties.");
        TimeGUI::End();
        return;
    }

    Entity primaryEntity = *selectedEntities.begin();
    auto &em = activeScene->GetEntityManager();

    // ── Entity Header ────────────────────────────────────────────────────────
    TEString tagStr = "Entity";
    if (auto *tag = em.GetComponent<TagComponent>(primaryEntity))
    {
        tagStr = tag->Tag;
    }

    TimeGUI::SetNextItemWidth(-1);
    if (TimeGUI::InputText("##EntityTagInput", tagStr))
    {
        if (auto *tag = em.GetComponent<TagComponent>(primaryEntity))
        {
            tag->Tag = tagStr;
            activeScene->MarkDirty(true);
        }
    }

    TimeGUI::Separator();

    // Search bar for properties
    if (m_SearchBar)
    {
        m_SearchBar->Draw();
        TimeGUI::Spacing();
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
            }
            if (!anyPropMatches)
                continue;
        }

        TEString headerLabel = displayName + "###" + compName + "_" + TEString::FromInt(static_cast<int>(cid));
        bool isProtected = (compName == "TransformComponent" || compName == "TagComponent");

        bool headerOpen = TimeGUI::CollapsingHeader(headerLabel, TimeGUITreeNodeFlags_DefaultOpen);
        if (!isProtected)
        {
            TEVector2 hdrMin = TimeGUI::GetItemRectMin();
            TEVector2 hdrMax = TimeGUI::GetItemRectMax();
            float btnSize = Max(16.0f, (hdrMax.y - hdrMin.y) - 4.0f);
            float btnX = hdrMax.x - btnSize - 4.0f;
            float btnY = hdrMin.y + (hdrMax.y - hdrMin.y - btnSize) * 0.5f;
            TEVector2 prevCursor = TimeGUI::GetCursorScreenPos();
            TimeGUI::SetCursorScreenPos(TEVector2(btnX, btnY));
            bool delClicked = TimeGUI::InvisibleButton(
                (TEString("##DelComp_") + compName + "_" + TEString::FromInt(static_cast<int>(cid))).c_str(),
                TEVector2(btnSize, btnSize));
            bool delHovered = TimeGUI::IsItemHovered();
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            TEVector2 iMin(btnX + 2.0f, btnY + 2.0f);
            TEVector2 iMax(btnX + btnSize - 2.0f, btnY + btnSize - 2.0f);
            if (delHovered)
                dl.AddRectFilled(TEVector2(btnX, btnY), TEVector2(btnX + btnSize, btnY + btnSize),
                                 TIMEGUI_COL32(215, 60, 60, 180), 4.0f);
            uint32_t iconTint = delHovered ? TIMEGUI_COL32(255, 255, 255, 255) : TIMEGUI_COL32(210, 110, 110, 220);
            if (!UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", iMin, iMax, iconTint))
            {
                dl.AddText(iMin, iconTint, "X");
            }
            if (delClicked)
            {
                editor->QueueComponentDeletion(primaryEntity.GetID(), cid);
                activeScene->MarkDirty(true);
            }
            if (delHovered)
            {
                TimeGUI::SetTooltip("Remove Component");
            }
            TimeGUI::SetCursorScreenPos(prevCursor);
        }

        if (headerOpen)
        {
            TimeGUI::PushID(headerLabel);
            if (meta)
            {
                for (const auto &prop : meta->Properties)
                {
                    if (prop.Condition && !prop.Condition(comp))
                        continue;

                    if (compName == "TransformComponent" && prop.Name == "Parent")
                        continue;

                    if (compName == "TilemapComponent" &&
                        (prop.Name == "TileSetHandle" || prop.Name == "MaterialHandle"))
                        continue;

                    if (m_SearchBar && !compMatchesSearch && !m_SearchBar->Matches(prop.DisplayName) &&
                        !m_SearchBar->Matches(prop.Name))
                        continue;

                    if (prop.DrawFunc)
                    {
                        TimeGUI::PushID(prop.Name.c_str());
                        bool edited = prop.DrawFunc(comp, prop.DisplayName);
                        TimeGUI::PopID();
                        if (edited || TimeGUI::IsItemDeactivatedAfterEdit())
                        {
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
                    if (TimeGUI::IsItemDeactivatedAfterEdit() || TimeGUI::IsItemActive())
                    {
                        activeScene->MarkDirty(true);
                    }
                }
            }

            if (compName == "TilemapComponent")
            {
                auto *tm = static_cast<TilemapComponent *>(comp);
                TimeGUI::Spacing();
                TilemapPainterMode::DrawTileSetAssetPicker("TileSet Asset", tm, activeScene);
                TilemapPainterMode::DrawMaterialAssetPicker("Material Asset", tm, activeScene);
                TimeGUI::Spacing();
                if (TimeGUI::Button("Open Tilemap Painter"))
                {
                    EditorModeRegistry::SetActiveMode("Tilemap Painter");
                }
                TimeGUI::SameLine();
                if (TimeGUI::Button("Rebuild Colliders"))
                {
                    tm->RebuildColliders(&em, primaryEntity.GetID());
                    activeScene->MarkDirty(true);
                }
            }
            else if (compName == "SubSceneComponent")
            {
                auto *ss = static_cast<SubSceneComponent *>(comp);
                TimeGUI::Spacing();
                if (TimeGUI::Button("Reload Sub-Scene"))
                {
                    ss->Reload(&em, primaryEntity.GetID());
                    activeScene->MarkDirty(true);
                }
                TimeGUI::SameLine();
                if (TimeGUI::Button("Clear Instance"))
                {
                    ss->ClearInstance(&em);
                    activeScene->MarkDirty(true);
                }
            }

            TimeGUI::PopID();
        }
    }

    DrawEntityTScriptSlots(em, primaryEntity.GetID(), activeScene);

    TimeGUI::Spacing();

    // ── Add Component Button ─────────────────────────────────────────────────
    TimeGUI::PushButtonTint(TEVector4(0.18f, 0.62f, 0.42f, 1.0f));
    bool addClicked = TimeGUI::Button("   Add Component", TEVector2(-1, 28));
    TimeGUI::PopButtonTint();
    {
        TEVector2 abMin = TimeGUI::GetItemRectMin();
        TEVector2 abMax = TimeGUI::GetItemRectMax();
        TEVector2 center((abMin.x + abMax.x) * 0.5f - 54.0f, (abMin.y + abMax.y) * 0.5f);
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(center.x - 8.0f, center.y - 8.0f),
                                    TEVector2(center.x + 8.0f, center.y + 8.0f), TIMEGUI_COL32(255, 255, 255, 245));
    }
    if (addClicked)
    {
        m_AddComponentFilter.Clear();
        TimeGUI::OpenPopup("AddComponentPopup");
    }

    if (TimeGUI::BeginPopup("AddComponentPopup"))
    {
        TimeGUI::SetNextItemWidth(250.0f);
        TimeGUI::InputTextWithHint("##AddCompFilter", "Search components...", m_AddComponentFilter);
        TimeGUI::Separator();

        TEMap<TEString, TEArray<const ComponentMetadata *>> categorized;
        for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
        {
            if (meta.IsInternal || !meta.Factory)
                continue;
            if (meta.Category == "UI")
                continue;

            const TEString &disp = meta.DisplayName.empty() ? className : meta.DisplayName;
            const TEString cat = meta.Category.empty() ? TEString("General") : meta.Category;
            if (!m_AddComponentFilter.IsEmpty())
            {
                TEString filterLower = m_AddComponentFilter.ToLower();
                if (!disp.ToLower().Contains(filterLower) && !cat.ToLower().Contains(filterLower) &&
                    !className.ToLower().Contains(filterLower))
                    continue;
            }
            categorized[cat].Add(&meta);
        }

        TEArray<TEString> sortedCats;
        for (const auto &[cat, _] : categorized)
            sortedCats.Add(cat);
        sortedCats.Sort([](const TEString &a, const TEString &b) { return a < b; });

        TimeGUI::BeginChild("##AddCompList", TEVector2(260.0f, 320.0f), false);
        for (size_t ci = 0; ci < sortedCats.Num(); ++ci)
        {
            const TEString &cat = sortedCats[ci];
            auto &comps = categorized[cat];
            comps.Sort(
                [](const ComponentMetadata *a, const ComponentMetadata *b)
                {
                    const TEString &da = a->DisplayName.empty() ? a->ClassName : a->DisplayName;
                    const TEString &db = b->DisplayName.empty() ? b->ClassName : b->DisplayName;
                    return da < db;
                });

            if (TimeGUI::TreeNodeEx(cat.c_str(), TimeGUITreeNodeFlags_DefaultOpen))
            {
                for (size_t mi = 0; mi < comps.Num(); ++mi)
                {
                    const ComponentMetadata *meta = comps[mi];
                    TEString label =
                        (meta->DisplayName.empty() ? meta->ClassName : meta->DisplayName) + "##" + meta->ClassName;
                    if (TimeGUI::Selectable(label.c_str()))
                    {
                        meta->Factory(&em, primaryEntity.GetID());
                        activeScene->MarkDirty(true);
                        TimeGUI::CloseCurrentPopup();
                    }
                }
                TimeGUI::TreePop();
            }
        }
        TimeGUI::EndChild();
        TimeGUI::EndPopup();
    }

    TimeGUI::End();
}

TE_REGISTER_EDITOR_PANEL(InspectorPanel);
