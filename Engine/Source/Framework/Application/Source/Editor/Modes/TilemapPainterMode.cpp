#include "PreRequisites.h"
#include "Editor/Modes/TilemapPainterMode.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Project/Project.hpp"
#include "TileSetAsset.hpp"
#include "Scene.hpp"
#include "SceneManager.hpp"
#include "EntityManager.hpp"
#include "GameplayUtils.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "TimeGUI.hpp"
#include "Input.hpp"
#include "EngineTypes/TESet.hpp"
#include "Utils/TEFileSystem.hpp"

static bool MatchesTypedAssetFile(const TEString &filePath, const TEArray<TEString> &directExts,
                                  const TEArray<TEString> &teAssetTypes)
{
    TEString ext = filePath.GetExtension();
    for (size_t i = 0; i < directExts.Num(); ++i)
    {
        if (ext.Equals(directExts[i], ESearchCase::IgnoreCase))
            return true;
    }

    if (ext.Equals(".teasset", ESearchCase::IgnoreCase) && !teAssetTypes.IsEmpty())
    {
        TEString line1Type = AssetManager::ParseTeAssetLine1Type(filePath);
        for (size_t i = 0; i < teAssetTypes.Num(); ++i)
        {
            if (line1Type.Equals(teAssetTypes[i], ESearchCase::IgnoreCase))
                return true;
        }
    }
    return false;
}

static TEString FindStarterResourcesAssetsDir()
{
    TEString cur = TEFileSystem::GetCurrentWorkingDirectory();
    for (int depth = 0; depth < 6; ++depth)
    {
        TEString candidate = cur / "Resources" / "Assets";
        if (TEFileSystem::Exists(candidate))
            return candidate;
        if (!cur.HasParentPath())
            break;
        cur = cur.GetParentPath();
    }
    return "";
}

static bool DrawIconOrTextButton(const char *id, const char *atlasKey, const char *fallbackLabel, const char *tooltip,
                                 bool active, const TEVector2 &size)
{
    (void)active;
    bool clicked = false;
    auto &atlas = UIIconAtlas::Get();
    const UIAtlasEntry *entry = (atlasKey && atlas.IsInitialized()) ? atlas.Find(atlasKey) : nullptr;
    TimeGUITextureID texID = entry ? atlas.GetTextureID() : 0;

    if (entry && texID)
    {
        TEVector2 iconSize(size.x - 8.0f, size.y - 8.0f);
        if (iconSize.x < 14.0f)
            iconSize.x = 14.0f;
        if (iconSize.y < 14.0f)
            iconSize.y = 14.0f;
        clicked = TimeGUI::ImageButton(id, texID, iconSize, entry->UVMin, entry->UVMax);
    }
    else
    {
        TEString btnLabel = TEString(fallbackLabel) + id;
        clicked = TimeGUI::Button(btnLabel.c_str(), size);
    }



    if (tooltip && TimeGUI::IsItemHovered())
    {
        TimeGUI::SetTooltip(tooltip);
    }
    return clicked;
}

static bool DrawTypedAssetPicker(const char *label, AssetHandle &handle, const char *emptyLabel,
                                 const TEArray<TEString> &directExts, const TEArray<TEString> &teAssetTypes,
                                 const TERef<Scene> &scene)
{
    bool changed = false;
    TEString currentName = emptyLabel;
    if (handle != 0)
    {
        TEString path = AssetRegistry::GetPath(handle);
        if (!path.empty())
            currentName = path.GetStem();
        else
            currentName = "Asset #" + TEString::FromInt64(static_cast<int64_t>(handle));
    }

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text(label);

    TEString comboId = TEString("##Picker_") + label;
    if (TimeGUI::BeginCombo(comboId.c_str(), currentName.c_str()))
    {
        if (TimeGUI::Selectable("[None]", handle == 0))
        {
            handle = 0;
            changed = true;
        }

        TEArray<TEString> searchRoots;
        TEString projAssets = Project::GetAssetDirectory();
        if (!projAssets.empty() && TEFileSystem::Exists(projAssets))
            searchRoots.Add(projAssets);

        TEString engineAssets = FindStarterResourcesAssetsDir();
        if (!engineAssets.empty() && engineAssets.LexicallyNormal() != projAssets.LexicallyNormal())
            searchRoots.Add(engineAssets);

        TESet<TEString> seen;
        bool foundAny = false;
        for (size_t r = 0; r < searchRoots.Num(); ++r)
        {
            TEArray<TEString> files = TEFileSystem::GetFiles(searchRoots[r], "", true);
            for (size_t i = 0; i < files.Num(); ++i)
            {
                const TEString &filePath = files[i];
                if (!MatchesTypedAssetFile(filePath, directExts, teAssetTypes))
                    continue;

                TEString norm = filePath.LexicallyNormal();
                if (seen.Contains(norm))
                    continue;
                seen.Add(norm);
                foundAny = true;

                TEString itemLabel = filePath.GetStem() + filePath.GetExtension() + "##" + norm;
                bool isSelected =
                    (handle != 0 && AssetRegistry::GetPath(handle).LexicallyNormal() == norm);
                if (TimeGUI::Selectable(itemLabel.c_str(), isSelected))
                {
                    AssetHandle loaded = AssetManager::LoadAsset(filePath);
                    handle = (loaded != 0) ? loaded : AssetRegistry::RegisterPath(filePath);
                    changed = true;
                }
            }
        }

        if (!foundAny)
        {
            TimeGUI::TextMuted("No matching assets found.");
        }
        TimeGUI::EndCombo();
    }

    if (TimeGUI::BeginDragDropTarget())
    {
        auto payload = TimeGUI::AcceptDragDropPayload("TE_DND_ASSET_PATH");
        if (payload.Active && payload.Data)
        {
            TEString droppedPath(static_cast<const char *>(payload.Data), payload.DataSize);
            if (MatchesTypedAssetFile(droppedPath, directExts, teAssetTypes))
            {
                AssetHandle loaded = AssetManager::LoadAsset(droppedPath);
                handle = (loaded != 0) ? loaded : AssetRegistry::RegisterPath(droppedPath);
                changed = true;
            }
        }
        TimeGUI::EndDragDropTarget();
    }

    if (handle != 0)
    {
        TEString clearId = TEString("X##Clear_") + label;
        if (TimeGUI::Button(clearId.c_str()))
        {
            handle = 0;
            changed = true;
        }
    }
    TimeGUI::EndRow();

    if (changed && scene)
    {
        scene->MarkDirty(true);
    }
    return changed;
}

static TileSetAsset *ResolveTileSetAsset(AssetHandle handle)
{
    if (handle == 0)
        return nullptr;

    TileSetAsset *asset = AssetManager::GetAssetData<TileSetAsset>(handle);
    if (!asset)
    {
        TEString path = AssetRegistry::GetPath(handle);
        if (!path.empty())
        {
            AssetHandle loaded = AssetManager::LoadAsset(path);
            if (loaded != 0)
                asset = AssetManager::GetAssetData<TileSetAsset>(loaded);
        }
    }
    return asset;
}

bool TilemapPainterMode::DrawTileSetAssetPicker(const char *label, TilemapComponent *tilemap, const TERef<Scene> &scene)
{
    if (!tilemap)
        return false;

    TEArray<TEString> directExts;
    directExts.Add(".teasset");

    TEArray<TEString> teAssetTypes;
    teAssetTypes.Add("TileSet");
    teAssetTypes.Add("TileSetAsset");

    AssetHandle handle = tilemap->GetTileSetHandle();
    bool changed =
        DrawTypedAssetPicker(label, handle, "[None - Select TileSet]", directExts, teAssetTypes, scene);
    if (changed)
    {
        tilemap->SetTileSetHandle(handle);
    }
    return changed;
}

bool TilemapPainterMode::DrawMaterialAssetPicker(const char *label, TilemapComponent *tilemap,
                                                 const TERef<Scene> &scene)
{
    if (!tilemap)
        return false;

    TEArray<TEString> directExts;
    TEArray<TEString> teAssetTypes;
    teAssetTypes.Add("Material");
    teAssetTypes.Add("MaterialInstance");

    return DrawTypedAssetPicker(label, tilemap->MaterialHandle, "[None - Select Material]", directExts, teAssetTypes,
                                scene);
}

static EditorUndoEntry BuildTilemapStrokeUndoEntry(const TERef<Scene> &scene, EntityID entityID,
                                                   const TEString &description,
                                                   const TEArray<TileChangeEntry> &changes)
{
    EditorUndoEntry entry;
    entry.Label = description;
    entry.DoFn = [scene, entityID, changes]()
    {
        if (!scene)
            return;
        auto *tilemap = scene->GetEntityManager().GetComponent<TilemapComponent>(entityID);
        if (!tilemap)
            return;
        for (const auto &c : changes)
        {
            tilemap->SetTileOnLayer(c.LayerIndex, c.X, c.Y, c.After.TileID, c.After.FlipH, c.After.FlipV,
                                    c.After.RotationSteps);
        }
        if (tilemap->AutoColliders && tilemap->AreCollidersDirty())
            tilemap->RebuildColliders(&scene->GetEntityManager(), entityID);
        scene->MarkDirty(true);
    };
    entry.UndoFn = [scene, entityID, changes]()
    {
        if (!scene)
            return;
        auto *tilemap = scene->GetEntityManager().GetComponent<TilemapComponent>(entityID);
        if (!tilemap)
            return;
        for (size_t i = changes.Num(); i > 0; --i)
        {
            const auto &c = changes[i - 1];
            tilemap->SetTileOnLayer(c.LayerIndex, c.X, c.Y, c.Before.TileID, c.Before.FlipH, c.Before.FlipV,
                                    c.Before.RotationSteps);
        }
        if (tilemap->AutoColliders && tilemap->AreCollidersDirty())
            tilemap->RebuildColliders(&scene->GetEntityManager(), entityID);
        scene->MarkDirty(true);
    };
    return entry;
}

void TilemapPainterMode::OnEnter()
{
    m_PanelOpen = true;
    m_AnimPreviewTimer = 0.0f;
}

void TilemapPainterMode::OnUpdate(float dt)
{
    if (dt > 0.0f && dt < 0.25f)
    {
        m_AnimPreviewTimer += dt;
    }
}

bool TilemapPainterMode::CanSelectEntity(const Entity &entity) const
{
    return entity.IsValid() && entity.HasComponent<TilemapComponent>();
}

void TilemapPainterMode::OnExit()
{
    m_IsPaintingStroke = false;
    m_StrokeBeforeChunks.Clear();
}

static float ComputeTilemapSplitWidth(float viewportWidth)
{
    float splitWidth = viewportWidth * 0.36f;
    if (splitWidth < 310.0f)
        splitWidth = 310.0f;
    if (splitWidth > 460.0f)
        splitWidth = 460.0f;
    if (splitWidth > viewportWidth - 120.0f)
        splitWidth = viewportWidth - 120.0f;
    return splitWidth;
}

float TilemapPainterMode::GetViewportLeftInset(float viewportWidth) const
{
    if (!m_PanelOpen || viewportWidth <= 100.0f)
        return 0.0f;
    return ComputeTilemapSplitWidth(viewportWidth);
}

TilemapComponent *TilemapPainterMode::ResolveTargetTilemap(EditorLayer *editor, EntityID &outEntityID) const
{
    outEntityID = 0;
    if (!editor)
        return nullptr;

    TERef<Scene> scene = editor->GetActiveScene();
    if (!scene)
        return nullptr;

    auto &em = scene->GetEntityManager();
    const auto &selected = editor->GetSelectedEntities();
    if (!selected.empty())
    {
        Entity primary = *selected.begin();
        if (auto *tilemap = em.GetComponent<TilemapComponent>(primary.GetID()))
        {
            outEntityID = primary.GetID();
            return tilemap;
        }
    }

    TilemapComponent *found = nullptr;
    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (found)
                return;
            if (auto *cand = em.GetComponent<TilemapComponent>(id))
            {
                outEntityID = id;
                found = cand;
            }
        });
    return found;
}

void TilemapPainterMode::DrawTargetTilemapPicker(EditorLayer *editor, const TERef<Scene> &scene,
                                                 EntityID &inOutTargetEntity, TilemapComponent *&inOutTilemap)
{
    if (!editor || !scene)
        return;

    auto &em = scene->GetEntityManager();

    // Collect every entity in the scene that has a TilemapComponent
    TEArray<EntityID> tilemapEntities;
    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (em.GetComponent<TilemapComponent>(id) != nullptr)
            {
                tilemapEntities.Add(id);
            }
        });

    auto *curTag = em.GetComponent<TagComponent>(inOutTargetEntity);
    TEString currentName = curTag ? curTag->Tag : ("Tilemap #" + TEString::FromInt64(static_cast<int64_t>(inOutTargetEntity)));

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Target");

    if (TimeGUI::BeginCombo("##TargetTilemapCombo", currentName.c_str()))
    {
        for (size_t i = 0; i < tilemapEntities.Num(); ++i)
        {
            EntityID candID = tilemapEntities[i];
            auto *candTag = em.GetComponent<TagComponent>(candID);
            TEString label =
                (candTag ? candTag->Tag : TEString("Tilemap")) + "##TM_" + TEString::FromInt64(static_cast<int64_t>(candID));
            bool isSelected = (candID == inOutTargetEntity);
            if (TimeGUI::Selectable(label.c_str(), isSelected))
            {
                inOutTargetEntity = candID;
                inOutTilemap = em.GetComponent<TilemapComponent>(candID);
                m_ActiveLayer = 0;
                m_LastTargetEntity = candID;
                editor->SelectEntity(Entity(candID, &em));
            }
        }
        TimeGUI::EndCombo();
    }

    if (DrawIconOrTextButton("##AddTilemapEntity", "UI/AddIcon", "+", "Create New Tilemap Entity", false,
                             TEVector2(26.0f, 22.0f)))
    {
        TEString newName = "Tilemap Layer";
        if (!tilemapEntities.IsEmpty())
        {
            newName += " " + TEString::FromInt(static_cast<int>(tilemapEntities.Num() + 1));
        }
        Entity e = scene->CreateEntity(newName);
        auto *newTM = e.AddComponent<TilemapComponent>();
        scene->MarkDirty(true);
        editor->SelectEntity(e);
        inOutTargetEntity = e.GetID();
        inOutTilemap = newTM;
        m_ActiveLayer = 0;
        m_LastTargetEntity = e.GetID();
    }
    TimeGUI::EndRow();
}

TEVector4 TilemapPainterMode::ResolvePreviewUV(const TileSetAsset *tileSet, int tileID) const
{
    if (!tileSet)
        return TEVector4(0.0f, 0.0f, 1.0f, 1.0f);

    if (const auto *anim = tileSet->FindAnimatedTile(tileID))
    {
        if (anim->FrameTileIDs.Num() > 0 && anim->FrameRate > 0.0f)
        {
            int frameIdx =
                static_cast<int>(m_AnimPreviewTimer * anim->FrameRate) % static_cast<int>(anim->FrameTileIDs.Num());
            if (frameIdx < 0)
                frameIdx = 0;
            int targetID = anim->FrameTileIDs[static_cast<size_t>(frameIdx)];
            if (const auto *frameTile = tileSet->FindTile(targetID))
                return frameTile->UVRect;
        }
    }

    if (const auto *tile = tileSet->FindTile(tileID))
        return tile->UVRect;

    return TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
}

void TilemapPainterMode::DrawToolStrip()
{
    struct ToolDef
    {
        TilemapBrushTool Tool;
        const char *Id;
        const char *IconKey;
        const char *Fallback;
        const char *Tip;
    };

    static const ToolDef s_Tools[] = {
        {TilemapBrushTool::Brush, "##ToolBrush", "SpriteTools/PenIcon", "B", "Brush (Paint Tile)"},
        {TilemapBrushTool::Erase, "##ToolErase", "SpriteTools/EraserIcon", "E", "Erase (Clear Tile)"},
        {TilemapBrushTool::RectFill, "##ToolRect", "SpriteTools/RectIcon", "R", "Rectangle Fill"},
        {TilemapBrushTool::FloodFill, "##ToolFlood", "SpriteTools/BucketIcon", "G", "Flood Fill"},
        {TilemapBrushTool::Autotile, "##ToolAuto", "SpriteTools/MagicWandIcon", "A", "Wang 47-Tile Autotile"},
        {TilemapBrushTool::Eyedropper, "##ToolPick", "SpriteTools/ColorPickerIcon", "I", "Eyedropper (Alt+Click)"},
        {TilemapBrushTool::Prop, "##ToolProp", "UI/PackageIcon", "P", "Multi-Tile Prop Stamp"},
    };

    TimeGUI::BeginRow(4.0f);
    for (size_t i = 0; i < 7; ++i)
    {
        bool active = (m_ActiveTool == s_Tools[i].Tool);
        if (DrawIconOrTextButton(s_Tools[i].Id, s_Tools[i].IconKey, s_Tools[i].Fallback, s_Tools[i].Tip, active,
                                 TEVector2(30.0f, 28.0f)))
        {
            m_ActiveTool = s_Tools[i].Tool;
        }
    }
    TimeGUI::EndRow();
}

void TilemapPainterMode::DrawBrushTransformBar()
{
    TimeGUI::BeginRow(6.0f);
    TimeGUI::Checkbox("Flip H", &m_FlipH);
    TimeGUI::Checkbox("Flip V", &m_FlipV);
    if (TimeGUI::Button("Q -90"))
    {
        m_RotationSteps = (m_RotationSteps + 3) % 4;
    }
    if (TimeGUI::Button("W +90"))
    {
        m_RotationSteps = (m_RotationSteps + 1) % 4;
    }
    TimeGUI::TextMuted(TEString::Format("%d deg", m_RotationSteps * 90));
    TimeGUI::EndRow();
}

void TilemapPainterMode::DrawLayersList(TilemapComponent *tilemap, const TERef<Scene> &scene)
{
    if (!tilemap)
        return;

    if (m_ActiveLayer >= tilemap->GetLayerCount() && tilemap->GetLayerCount() > 0)
        m_ActiveLayer = tilemap->GetLayerCount() - 1;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.75f, 0.85f, 0.95f, 1.0f), "Tilemap Layers");
    if (EditorUtils::SuccessIconButton("Layer##AddTilemapLayer", "UI/AddIcon"))
    {
        int newIdx = tilemap->AddLayer("Layer " + TEString::FromInt(static_cast<int>(tilemap->GetLayerCount())),
                                       static_cast<int>(tilemap->GetLayerCount()), false);
        m_ActiveLayer = static_cast<size_t>(newIdx);
        if (scene)
            scene->MarkDirty(true);
    }
    TimeGUI::EndRow();

    for (size_t i = 0; i < tilemap->GetLayerCount(); ++i)
    {
        TilemapLayer *layer = tilemap->GetLayer(i);
        if (!layer)
            continue;

        TimeGUI::PushID(static_cast<int>(i));
        TimeGUI::BeginRow(4.0f);

        bool vis = layer->bIsVisible;
        if (TimeGUI::Checkbox("##Vis", &vis))
        {
            tilemap->SetLayerVisibility(i, vis);
            if (scene)
                scene->MarkDirty(true);
        }
        if (TimeGUI::IsItemHovered())
        {
            TimeGUI::SetTooltip("Layer Visible");
        }

        bool col = layer->bIsCollidable;
        if (TimeGUI::Checkbox("##Col", &col))
        {
            tilemap->SetLayerCollidable(i, col);
            if (scene)
                scene->MarkDirty(true);
        }
        if (TimeGUI::IsItemHovered())
        {
            TimeGUI::SetTooltip("Layer Collidable");
        }

        bool isSelected = (m_ActiveLayer == i);
        TEString rowLabel = layer->Name + " [Z:" + TEString::FromInt(layer->ZIndex) + "]##LayerSel";
        if (TimeGUI::Selectable(rowLabel, isSelected))
        {
            m_ActiveLayer = i;
        }
        TimeGUI::EndRow();

        if (isSelected && tilemap->GetLayerCount() > 1)
        {
            TimeGUI::BeginRow(4.0f);
            if (DrawIconOrTextButton("##LayerUp", "UI/UpArrowIcon", "Up", "Move Layer Up", false,
                                     TEVector2(24.0f, 20.0f)) &&
                i > 0)
            {
                tilemap->MoveLayer(i, i - 1);
                m_ActiveLayer = i - 1;
                if (scene)
                    scene->MarkDirty(true);
            }
            if (DrawIconOrTextButton("##LayerDown", "UI/DownArrowIcon", "Dn", "Move Layer Down", false,
                                     TEVector2(24.0f, 20.0f)) &&
                i + 1 < tilemap->GetLayerCount())
            {
                tilemap->MoveLayer(i, i + 1);
                m_ActiveLayer = i + 1;
                if (scene)
                    scene->MarkDirty(true);
            }
            if (DrawIconOrTextButton("##LayerDel", "UI/DeleteIcon", "Del", "Delete Layer", false,
                                     TEVector2(24.0f, 20.0f)))
            {
                tilemap->RemoveLayer(i);
                if (m_ActiveLayer >= tilemap->GetLayerCount() && tilemap->GetLayerCount() > 0)
                    m_ActiveLayer = tilemap->GetLayerCount() - 1;
                if (scene)
                    scene->MarkDirty(true);
                TimeGUI::EndRow();
                TimeGUI::PopID();
                break;
            }
            TimeGUI::EndRow();
        }

        TimeGUI::PopID();
    }

    if (TilemapLayer *active = tilemap->GetLayer(m_ActiveLayer))
    {
        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
        TimeGUI::PushID("ActiveLayerEdit");
        TimeGUI::BeginRow(6.0f);
        if (TimeGUI::InputText("##LayerName", active->Name))
        {
            if (scene)
                scene->MarkDirty(true);
        }
        if (TimeGUI::IsItemHovered())
        {
            TimeGUI::SetTooltip("Active Layer Name");
        }
        if (TimeGUI::DragInt("Z##LayerZ", &active->ZIndex, 0.25f, -1000, 1000))
        {
            if (scene)
                scene->MarkDirty(true);
        }
        TimeGUI::EndRow();
        if (TimeGUI::SliderFloat("Opacity", &active->Opacity, 0.0f, 1.0f))
        {
            if (scene)
                scene->MarkDirty(true);
        }
        TimeGUI::PopID();
    }
}

void TilemapPainterMode::DrawTilesPalette(const TileSetAsset *tileSet, const TERef<Texture> &atlasTex)
{
    if (!tileSet)
    {
        TimeGUI::TextMuted("Pick a TileSet (.teasset) above.");
        return;
    }

    TimeGUI::SliderFloat("Zoom", &m_ThumbnailSize, 24.0f, 72.0f);

    const auto &tiles = tileSet->GetTiles();
    if (tiles.IsEmpty())
    {
        TimeGUI::TextMuted("No tiles defined in TileSet.");
        return;
    }

    float availW = TimeGUI::GetAvailableRegion().x;
    int cols = static_cast<int>((availW > 0.0f ? availW : 260.0f) / (m_ThumbnailSize + 8.0f));
    if (cols < 1)
        cols = 1;

    if (TimeGUI::BeginTable("TilePaletteGrid", cols))
    {
        for (const auto &entry : tiles)
        {
            TimeGUI::TableNextColumn();
            TimeGUI::PushID(entry.TileID);
            bool selected = (m_SelectedTileID == entry.TileID && m_ActiveTool == TilemapBrushTool::Brush);
            (void)selected;

            if (atlasTex)
            {
                TEVector4 uv = ResolvePreviewUV(tileSet, entry.TileID);
                TimeGUITextureID texID = TECast<TimeGUITextureID>(atlasTex->GetRendererID());
                if (TimeGUI::ImageButton(("##Tile_" + TEString::FromInt(entry.TileID)).c_str(),
                                         texID, TEVector2(m_ThumbnailSize, m_ThumbnailSize),
                                         TEVector2(uv.x, uv.y), TEVector2(uv.z, uv.w)))
                {
                    m_SelectedTileID = entry.TileID;
                    m_ActiveTool = TilemapBrushTool::Brush;
                }
            }
            else
            {
                if (TimeGUI::Button(TEString::FromInt(entry.TileID).c_str(),
                                    TEVector2(m_ThumbnailSize, m_ThumbnailSize)))
                {
                    m_SelectedTileID = entry.TileID;
                    m_ActiveTool = TilemapBrushTool::Brush;
                }
            }

            if (selected)
            {

            }
            if (TimeGUI::IsItemHovered())
            {
                TEString tip = "Tile #" + TEString::FromInt(entry.TileID) + " (" + entry.Tag + ")";
                if (entry.IsCollidable)
                    tip += " [Solid]";
                TimeGUI::SetTooltip(tip);
            }

            TimeGUI::PopID();
        }
        TimeGUI::EndTable();
    }
}

void TilemapPainterMode::DrawTerrainPalette(const TileSetAsset *tileSet, const TERef<Texture> & /*atlasTex*/)
{
    if (!tileSet)
    {
        TimeGUI::TextMuted("Pick a TileSet (.teasset) above.");
        return;
    }

    const auto &rules = tileSet->GetTerrainRules();
    if (rules.IsEmpty())
    {
        TimeGUI::TextMuted("No terrain rules defined in TileSet.");
        return;
    }

    for (const auto &[terrainID, rule] : rules)
    {
        bool selected = (m_SelectedTerrainID == terrainID && m_ActiveTool == TilemapBrushTool::Autotile);
        TEString label = rule.TerrainName + " (#" + TEString::FromInt(terrainID) + ")";
        if (TimeGUI::Selectable(label, selected))
        {
            m_SelectedTerrainID = terrainID;
            m_ActiveTool = TilemapBrushTool::Autotile;
        }
    }
}

void TilemapPainterMode::DrawPropsPalette(const TileSetAsset *tileSet, const TERef<Texture> & /*atlasTex*/)
{
    if (!tileSet)
    {
        TimeGUI::TextMuted("Pick a TileSet (.teasset) above.");
        return;
    }

    const auto &props = tileSet->GetProps();
    if (props.IsEmpty())
    {
        TimeGUI::TextMuted("No multi-tile props defined in TileSet.");
        return;
    }

    for (const auto &prop : props)
    {
        bool selected = (m_SelectedPropID == prop.PropID && m_ActiveTool == TilemapBrushTool::Prop);
        TEString label = prop.Name + " (" + TEString::FromInt(static_cast<int>(prop.Cells.Num())) + " cells)";
        if (TimeGUI::Selectable(label, selected))
        {
            m_SelectedPropID = prop.PropID;
            m_ActiveTool = TilemapBrushTool::Prop;
        }
    }
}

void TilemapPainterMode::OnTimeGUIRender() {}

void TilemapPainterMode::OnViewportSplitViewRender(EditorLayer *editor, const TEVector2 &vpMin, const TEVector2 &vpSize)
{
    if (!editor || !m_PanelOpen || vpSize.x <= 100.0f || vpSize.y <= 1.0f)
        return;

    TERef<Scene> scene = editor->GetActiveScene();
    if (!scene)
        scene = SceneManager::Get().GetActiveScene();

    float splitWidth = ComputeTilemapSplitWidth(vpSize.x);
    TEVector2 splitPos = TEVector2(vpMin.x, vpMin.y);
    TEVector2 splitSize = TEVector2(splitWidth, vpSize.y);



    if (TimeGUI::BeginWindow("Tilemap Painter", &m_PanelOpen, false, splitPos, splitSize))
    {
        TEString headerTitle = scene ? ("Tilemap Painter: " + scene->GetName()) : TEString("Tilemap Painter");
        if (headerTitle.EndsWith(".teasset"))
            headerTitle = headerTitle.Left(headerTitle.Length() - 8);
        TimeGUI::TextColored(TEColor(0.35f, 0.70f, 1.0f, 1.0f), headerTitle);
        TimeGUI::Separator();

        if (!scene)
        {
            TimeGUI::TextMuted("No active scene.");
        }
        else
        {
            EntityID targetEntity = 0;
            TilemapComponent *tilemap = ResolveTargetTilemap(editor, targetEntity);

            // Enforce strict Tilemap-only selection lock when entering or active in Tilemap Painter mode
            auto &em = scene->GetEntityManager();
            const auto &selected = editor->GetSelectedEntities();
            bool hasNonTilemapSelected = false;
            for (const Entity &sel : selected)
            {
                if (!sel.IsValid() || !sel.HasComponent<TilemapComponent>())
                {
                    hasNonTilemapSelected = true;
                    break;
                }
            }
            if (tilemap)
            {
                if (selected.empty() || hasNonTilemapSelected)
                {
                    editor->SelectEntity(Entity(targetEntity, &em));
                }
                if (targetEntity != m_LastTargetEntity)
                {
                    m_LastTargetEntity = targetEntity;
                    if (m_ActiveLayer >= tilemap->GetLayerCount())
                        m_ActiveLayer = 0;
                }
            }
            else if (hasNonTilemapSelected)
            {
                editor->ClearSelection();
            }

            if (!tilemap)
            {
                TimeGUI::TextMuted("No TilemapComponent found in the scene.");
                TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                if (EditorUtils::SuccessIconButton("Create Tilemap Layer", "UI/AddIcon", TEVector2(190.0f, 28.0f)))
                {
                    Entity e = scene->CreateEntity("Tilemap Layer");
                    e.AddComponent<TilemapComponent>();
                    scene->MarkDirty(true);
                    editor->SelectEntity(e);
                }
            }
            else
            {
                TEVector2 avail = TimeGUI::GetAvailableRegion();
                avail.y -= 36.0f;
                if (avail.y < 40.0f)
                    avail.y = 40.0f;

                if (TimeGUI::BeginPanel("##TilemapPainterContentHost", avail, false))
                {
                    DrawTargetTilemapPicker(editor, scene, targetEntity, tilemap);

                    TileSetAsset *tileSet = tilemap ? ResolveTileSetAsset(tilemap->GetTileSetHandle()) : nullptr;
                    TERef<Texture> atlasTex = (tileSet && tileSet->GetTextureAtlasHandle() != 0)
                                                  ? AssetManager::GetAsset<Texture>(tileSet->GetTextureAtlasHandle())
                                                  : nullptr;

                    DrawTileSetAssetPicker("TileSet", tilemap, scene);
                    if (!tileSet)
                    {
                        TimeGUI::TextColored(TEColor(1.0f, 0.75f, 0.3f, 1.0f), "No TileSet assigned.");
                    }

                    TimeGUI::Separator();
                    DrawToolStrip();
                    DrawBrushTransformBar();
                    TimeGUI::Separator();
                    DrawLayersList(tilemap, scene);
                    TimeGUI::Separator();

                    auto drawPaletteTab = [&](const char *label, int tabIndex)
                    {
                        bool active = (m_PaletteTab == tabIndex);
                        (void)active;
                        if (TimeGUI::Button(label))
                        {
                            m_PaletteTab = tabIndex;
                        }
                    };

                    TimeGUI::BeginRow(6.0f);
                    drawPaletteTab("Tiles", 0);
                    drawPaletteTab("Terrain", 1);
                    drawPaletteTab("Props", 2);
                    TimeGUI::EndRow();

                    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                    if (m_PaletteTab == 0)
                        DrawTilesPalette(tileSet, atlasTex);
                    else if (m_PaletteTab == 1)
                        DrawTerrainPalette(tileSet, atlasTex);
                    else
                        DrawPropsPalette(tileSet, atlasTex);

                    TimeGUI::Separator();
                    TimeGUI::BeginRow(8.0f);
                    TimeGUI::Checkbox("Show Grid", &m_ShowGrid);
                    TimeGUI::Checkbox("Auto-Rebuild", &m_AutoRebuildColliders);
                    TimeGUI::EndRow();
                }
                TimeGUI::EndPanel();

                if (TimeGUI::Button("Rebuild Colliders", TEVector2(165.0f, 26.0f)))
                {
                    tilemap->RebuildColliders(&scene->GetEntityManager(), targetEntity);
                    scene->MarkDirty(true);
                }
            }
        }
        TimeGUI::EndWindow();
    }



    if (!m_PanelOpen)
    {
        EditorWorld::SetActiveMode("Selection Mode");
    }
}

EditorModeComponent TilemapPainterMode::BuildDescriptor()
{
    auto state = CreateRef<TilemapPainterMode>();
    EditorModeComponent desc;
    desc.ModeId = "Tilemap Painter";
    desc.Name = "Tilemap Painter";
    desc.WantsSplitViewFn = [state]() { return state->WantsViewportSplitView(); };
    desc.PanelPolicyFn = [state](const TEString &panelId) { return state->IsPanelAllowed(panelId); };
    desc.CanSelectEntityFn = [state](const Entity &entity) { return state->CanSelectEntity(entity); };
    desc.GetViewportLeftInsetFn = [state](float vpW) { return state->GetViewportLeftInset(vpW); };
    desc.OnEnterFn = [state]() { state->OnEnter(); };
    desc.OnUpdateFn = [state](float dt) { state->OnUpdate(dt); };
    desc.OnTimeGUIRenderFn = [state]() { state->OnTimeGUIRender(); };
    desc.OnExitFn = [state]() { state->OnExit(); };
    desc.OnViewportOverlayFn = [state](EditorLayer *ed, const TEVector2 &vpMin, const TEVector2 &vpSize)
    { state->OnViewportOverlayRender(ed, vpMin, vpSize); };
    desc.OnViewportSplitViewFn = [state](EditorLayer *ed, const TEVector2 &vpMin, const TEVector2 &vpSize)
    { state->OnViewportSplitViewRender(ed, vpMin, vpSize); };
    desc.EnumerateSubModesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> tools;
        tools.Add("Brush");
        tools.Add("Erase");
        tools.Add("RectFill");
        tools.Add("FloodFill");
        tools.Add("Autotile");
        tools.Add("Eyedropper");
        tools.Add("Prop");
        return tools;
    };
    desc.SetSubModeFn = [state](const TEString &subMode) -> bool
    {
        const char *kTools[7] = {"Brush", "Erase", "RectFill", "FloodFill", "Autotile", "Eyedropper", "Prop"};
        for (int i = 0; i < 7; ++i)
        {
            if (subMode.Equals(kTools[i], ESearchCase::IgnoreCase))
            {
                state->SetActiveTool(static_cast<TilemapBrushTool>(i));
                return true;
            }
        }
        return false;
    };
    return desc;
}

void TilemapPainterMode::OnViewportOverlayRender(EditorLayer *editor, const TEVector2 &vpMin, const TEVector2 &vpSize)
{
    if (!editor || vpSize.x <= 1.0f || vpSize.y <= 1.0f)
        return;

    auto scene = editor->GetActiveScene();
    if (!scene)
        return;

    auto &em = scene->GetEntityManager();
    EntityID targetEntity = 0;
    TilemapComponent *tilemap = ResolveTargetTilemap(editor, targetEntity);
    if (!tilemap || tilemap->GetLayerCount() == 0)
        return;

    if (m_ActiveLayer >= tilemap->GetLayerCount())
        m_ActiveLayer = 0;

    TEMatrix4 worldMat = GameplayUtils::ResolveWorldTransform(em, Entity(targetEntity, &em));
    TEVector camPos = editor->GetCameraPosition();
    float camZoom = editor->GetCameraZoom();
    TEVector2 camPos2D(camPos.x, camPos.y);
    TimeGUIDrawList dl = TimeGUI::GetDrawList();

    auto toScreen = [&](const TEVector2 &localPt) -> TEVector2
    {
        TEVector4 wp = worldMat * TEVector4(localPt.x, localPt.y, 0.0f, 1.0f);
        return vpMin + GameplayUtils::WorldToViewportPixel(TEVector2(wp.x, wp.y), vpSize, camPos2D, camZoom);
    };

    const float splitW = m_PanelOpen ? ComputeTilemapSplitWidth(vpSize.x) : 0.0f;
    const float visibleCanvasW = (vpSize.x > splitW) ? (vpSize.x - splitW) : 0.0f;
    const TEVector2 canvasMin(vpMin.x + splitW, vpMin.y);
    const TEVector2 canvasMax(vpMin.x + vpSize.x, vpMin.y + vpSize.y);

    float aspect = (vpSize.y > 0.0f) ? (vpSize.x / vpSize.y) : 1.0f;
    float worldPerPixelX = (aspect * camZoom * 2.0f) / vpSize.x;
    float worldPerPixelY = (camZoom * 2.0f) / vpSize.y;

    auto screenToWorld = [&](const TEVector2 &screenPt) -> TEVector2
    {
        TEVector2 offset = screenPt - (vpMin + vpSize * 0.5f);
        return TEVector2(camPos.x + offset.x * worldPerPixelX, camPos.y - offset.y * worldPerPixelY);
    };

    // 1. Infinite Camera-Culled Tile & Chunk Grid clipped to visible canvas
    if (m_ShowGrid && visibleCanvasW > 1.0f && tilemap->TileSize.x > 0.0001f && tilemap->TileSize.y > 0.0001f)
    {
        TEVector2 wTopLeft = screenToWorld(canvasMin);
        TEVector2 wBotRight = screenToWorld(canvasMax);
        TEVector2 worldMin(Min(wTopLeft.x, wBotRight.x), Min(wTopLeft.y, wBotRight.y));
        TEVector2 worldMax(Max(wTopLeft.x, wBotRight.x), Max(wTopLeft.y, wBotRight.y));
        TEVector4 origin4 = worldMat * TEVector4(0.0f, 0.0f, 0.0f, 1.0f);

        int visMinX = 0, visMinY = 0, visMaxX = 0, visMaxY = 0;
        if (tilemap->GetVisibleTileRange(worldMin, worldMax, TEVector2(origin4.x, origin4.y), visMinX, visMinY, visMaxX,
                                         visMaxY))
        {
            const float cellPxX = (worldPerPixelX > 1e-6f) ? (tilemap->TileSize.x / worldPerPixelX) : 0.0f;
            const float cellPxY = (worldPerPixelY > 1e-6f) ? (tilemap->TileSize.y / worldPerPixelY) : 0.0f;
            const float minCellPx = Min(cellPxX, cellPxY);

            dl.PushClipRect(canvasMin, canvasMax);

            const float lineMinX = static_cast<float>(visMinX) * tilemap->TileSize.x;
            const float lineMaxX = static_cast<float>(visMaxX + 1) * tilemap->TileSize.x;
            const float lineMinY = static_cast<float>(visMinY) * tilemap->TileSize.y;
            const float lineMaxY = static_cast<float>(visMaxY + 1) * tilemap->TileSize.y;

            const bool drawCellLines = (minCellPx >= 7.0f && (visMaxX - visMinX) <= 220 && (visMaxY - visMinY) <= 220);

            if (drawCellLines)
            {
                for (int gx = visMinX; gx <= visMaxX + 1; ++gx)
                {
                    bool isChunkEdge = (TilemapComponent::FloorModChunk(gx) == 0);
                    float lx = static_cast<float>(gx) * tilemap->TileSize.x;
                    TEColor col = isChunkEdge ? TEColor::FromRGBA8(0x99, 0xCC, 0x44, 0x66)
                                              : TEColor::FromRGBA8(0x88, 0xAA, 0x66, 0x2A);
                    dl.AddLine(toScreen(TEVector2(lx, lineMinY)), toScreen(TEVector2(lx, lineMaxY)), col,
                               isChunkEdge ? 1.25f : 1.0f);
                }
                for (int gy = visMinY; gy <= visMaxY + 1; ++gy)
                {
                    bool isChunkEdge = (TilemapComponent::FloorModChunk(gy) == 0);
                    float ly = static_cast<float>(gy) * tilemap->TileSize.y;
                    TEColor col = isChunkEdge ? TEColor::FromRGBA8(0x99, 0xCC, 0x44, 0x66)
                                              : TEColor::FromRGBA8(0x88, 0xAA, 0x66, 0x2A);
                    dl.AddLine(toScreen(TEVector2(lineMinX, ly)), toScreen(TEVector2(lineMaxX, ly)), col,
                               isChunkEdge ? 1.25f : 1.0f);
                }
            }
            else
            {
                // Zoomed-out view: draw 16x16 chunk grid lines only
                int minCX = TilemapComponent::FloorDivChunk(visMinX);
                int maxCX = TilemapComponent::FloorDivChunk(visMaxX + 1) + 1;
                int minCY = TilemapComponent::FloorDivChunk(visMinY);
                int maxCY = TilemapComponent::FloorDivChunk(visMaxY + 1) + 1;
                if ((maxCX - minCX) <= 160 && (maxCY - minCY) <= 160)
                {
                    TEColor chunkCol = TEColor::FromRGBA8(0x99, 0xCC, 0x44, 0x55);
                    for (int cx = minCX; cx <= maxCX; ++cx)
                    {
                        float lx = static_cast<float>(cx * kTilemapChunkSize) * tilemap->TileSize.x;
                        dl.AddLine(toScreen(TEVector2(lx, lineMinY)), toScreen(TEVector2(lx, lineMaxY)), chunkCol,
                                   1.0f);
                    }
                    for (int cy = minCY; cy <= maxCY; ++cy)
                    {
                        float ly = static_cast<float>(cy * kTilemapChunkSize) * tilemap->TileSize.y;
                        dl.AddLine(toScreen(TEVector2(lineMinX, ly)), toScreen(TEVector2(lineMaxX, ly)), chunkCol,
                                   1.0f);
                    }
                }
            }

            dl.PopClipRect();
        }
    }

    // 2. Screen-to-World-to-Grid Cursor Conversion (Infinite — works at negative & positive coords)
    TEVector2 mousePos = TimeGUI::GetMousePos();
    const bool insideVP = (mousePos.x >= canvasMin.x && mousePos.x <= canvasMax.x && mousePos.y >= canvasMin.y &&
                           mousePos.y <= canvasMax.y);
    TEVector2 mouseWorld = screenToWorld(mousePos);

    int gx = 0;
    int gy = 0;
    const bool inGrid = insideVP && tilemap->WorldToGrid(mouseWorld, worldMat, gx, gy);

    TileSetAsset *tileSet = ResolveTileSetAsset(tilemap->GetTileSetHandle());
    TERef<Texture> atlasTex = (tileSet && tileSet->GetTextureAtlasHandle() != 0)
                                  ? AssetManager::GetAsset<Texture>(tileSet->GetTextureAtlasHandle())
                                  : nullptr;

    // 3. Live Ghost Tile / Cell / Rect Preview & Bottom-Left Artist Status Pill
    if (inGrid && visibleCanvasW > 1.0f)
    {
        dl.PushClipRect(canvasMin, canvasMax);

        TEVector2 cMin = toScreen(
            TEVector2(static_cast<float>(gx) * tilemap->TileSize.x, static_cast<float>(gy + 1) * tilemap->TileSize.y));
        TEVector2 cMax = toScreen(
            TEVector2(static_cast<float>(gx + 1) * tilemap->TileSize.x, static_cast<float>(gy) * tilemap->TileSize.y));

        const bool isErasePreview = (m_ActiveTool == TilemapBrushTool::Erase ||
                                     (m_IsPaintingStroke && m_StrokeMouseButton == 1));
        if (!isErasePreview && m_ActiveTool == TilemapBrushTool::Brush && tileSet && atlasTex)
        {
            TEVector4 uv = ResolvePreviewUV(tileSet, m_SelectedTileID);
            float u0 = m_FlipH ? uv.z : uv.x;
            float u1 = m_FlipH ? uv.x : uv.z;
            float v0 = m_FlipV ? uv.w : uv.y;
            float v1 = m_FlipV ? uv.y : uv.w;
            uintptr_t texID = static_cast<uintptr_t>(atlasTex->GetRendererID());
            dl.AddImage(TECast<TimeGUITextureID>(texID), cMin, cMax, TEVector2(u0, v0), TEVector2(u1, v1),
                        TEColor::FromRGBA8(255, 255, 255, 0x99));
        }

        TEColor fillCol = isErasePreview ? TEColor::FromRGBA8(0x55, 0x44, 0xFF, 0x33)
                                         : TEColor::FromRGBA8(0x99, 0xEE, 0x44, 0x26);
        TEColor borderCol = isErasePreview ? TEColor::FromRGBA8(0x66, 0x55, 0xFF, 0xFF)
                                           : TEColor::FromRGBA8(0x99, 0xEE, 0x44, 0xFF);
        dl.AddRectFilled(cMin, cMax, fillCol);
        dl.AddRect(cMin, cMax, borderCol, 0.0f, 2.0f);

        if (m_IsPaintingStroke && m_ActiveTool == TilemapBrushTool::RectFill)
        {
            int rx0 = (m_RectStartX < gx) ? m_RectStartX : gx;
            int ry0 = (m_RectStartY < gy) ? m_RectStartY : gy;
            int rx1 = (m_RectStartX > gx) ? m_RectStartX : gx;
            int ry1 = (m_RectStartY > gy) ? m_RectStartY : gy;
            TEVector2 rMin = toScreen(TEVector2(static_cast<float>(rx0) * tilemap->TileSize.x,
                                                static_cast<float>(ry1 + 1) * tilemap->TileSize.y));
            TEVector2 rMax = toScreen(TEVector2(static_cast<float>(rx1 + 1) * tilemap->TileSize.x,
                                                static_cast<float>(ry0) * tilemap->TileSize.y));
            dl.AddRectFilled(rMin, rMax, TEColor::FromRGBA8(0xFF, 0xBB, 0x33, 0x44));
            dl.AddRect(rMin, rMax, TEColor::FromRGBA8(0xFF, 0xCC, 0x33, 0xFF), 0.0f, 2.0f);
        }

        dl.PopClipRect();
    }

    const TilemapLayer *activeLayerPtr = tilemap->GetLayer(m_ActiveLayer);
    TEString statusLine = "Tilemap Painter | Layer: " + (activeLayerPtr ? activeLayerPtr->Name : TEString("0"));
    if (inGrid)
        statusLine += " | Cell: (" + TEString::FromInt(gx) + ", " + TEString::FromInt(gy) + ")";
    statusLine += " | Tile #" + TEString::FromInt(m_SelectedTileID) + " | Rot " +
                  TEString::FromInt(m_RotationSteps * 90) + " deg | [LMB Paint] [RMB Erase] [Alt Pick]";
    if (visibleCanvasW > 60.0f)
    {
        const float maxPillW = visibleCanvasW - 28.0f;
        const float pillW = (maxPillW < 560.0f) ? maxPillW : 560.0f;
        TEVector2 pillPos(vpMin.x + splitW + 14.0f, vpMin.y + vpSize.y - 34.0f);
        TEVector2 pillMax(pillPos.x + pillW, pillPos.y + 24.0f);
        dl.AddRectFilled(pillPos, pillMax, TEColor::FromRGBA8(0x20, 0x18, 0x12, 0xCC), 5.0f);
        dl.PushClipRect(pillPos, pillMax);
        dl.AddText(TEVector2(pillPos.x + 8.0f, pillPos.y + 4.0f), statusLine, TEColor::FromRGBA8(0xE5, 0xF3, 0xD8, 0xFF));
        dl.PopClipRect();
    }

    // 4. Interactive Mouse Painting + Atomic Infinite-Chunk Stroke Undo/Redo
    const bool viewportInteractive = editor->IsViewportHovered();
    const bool altHeld = Input::IsKeyPressed(Key::LeftAlt) || Input::IsKeyPressed(Key::RightAlt);

    if (viewportInteractive && inGrid && TimeGUI::IsMouseClicked(0) &&
        (altHeld || m_ActiveTool == TilemapBrushTool::Eyedropper))
    {
        TileData picked = tilemap->GetTileOnLayer(m_ActiveLayer, gx, gy);
        if (picked.TileID >= 0)
        {
            m_SelectedTileID = picked.TileID;
            m_FlipH = picked.FlipH;
            m_FlipV = picked.FlipV;
            m_RotationSteps = picked.RotationSteps & 3;
            if (m_ActiveTool == TilemapBrushTool::Eyedropper)
                m_ActiveTool = TilemapBrushTool::Brush;
        }
        return;
    }

    if (!m_IsPaintingStroke && viewportInteractive && inGrid &&
        (TimeGUI::IsMouseClicked(0) || TimeGUI::IsMouseClicked(1)))
    {
        if (const TilemapLayer *layer = tilemap->GetLayer(m_ActiveLayer))
        {
            m_IsPaintingStroke = true;
            m_StrokeMouseButton = TimeGUI::IsMouseClicked(1) ? 1 : 0;
            m_StrokeLayerIndex = m_ActiveLayer;
            m_StrokeBeforeChunks = layer->Chunks;
            m_RectStartX = gx;
            m_RectStartY = gy;
            m_LastPaintedX = -99999;
            m_LastPaintedY = -99999;
        }
    }

    if (m_IsPaintingStroke)
    {
        const bool buttonDown = TimeGUI::IsMouseDown(m_StrokeMouseButton);
        if (buttonDown && inGrid && (gx != m_LastPaintedX || gy != m_LastPaintedY))
        {
            m_LastPaintedX = gx;
            m_LastPaintedY = gy;

            if (m_StrokeMouseButton == 1 || m_ActiveTool == TilemapBrushTool::Erase)
            {
                if (m_ActiveTool == TilemapBrushTool::Autotile && tileSet)
                    tilemap->EraseAutotile(m_StrokeLayerIndex, gx, gy, m_SelectedTerrainID, tileSet);
                else
                    tilemap->ClearTileOnLayer(m_StrokeLayerIndex, gx, gy);
            }
            else if (m_ActiveTool == TilemapBrushTool::Brush)
            {
                tilemap->SetTileOnLayer(m_StrokeLayerIndex, gx, gy, m_SelectedTileID, m_FlipH, m_FlipV,
                                        m_RotationSteps);
            }
            else if (m_ActiveTool == TilemapBrushTool::FloodFill)
            {
                tilemap->FloodFill(m_StrokeLayerIndex, gx, gy, m_SelectedTileID);
            }
            else if (m_ActiveTool == TilemapBrushTool::Autotile && tileSet)
            {
                tilemap->PaintAutotile(m_StrokeLayerIndex, gx, gy, m_SelectedTerrainID, tileSet);
            }
            else if (m_ActiveTool == TilemapBrushTool::Prop && tileSet)
            {
                tilemap->StampProp(m_StrokeLayerIndex, gx, gy, m_SelectedPropID, tileSet);
            }
        }

        if (!buttonDown)
        {
            if (m_StrokeMouseButton == 0 && m_ActiveTool == TilemapBrushTool::RectFill && inGrid)
            {
                tilemap->FillRect(m_StrokeLayerIndex, m_RectStartX, m_RectStartY, gx, gy, m_SelectedTileID);
            }

            // Diff before vs after sparse chunks and commit one atomic TilemapStrokeCommand
            if (const TilemapLayer *afterLayer = tilemap->GetLayer(m_StrokeLayerIndex))
            {
                TESet<int64_t> affectedChunkKeys;
                for (const auto &[key, chunk] : m_StrokeBeforeChunks)
                    affectedChunkKeys.Add(key);
                for (const auto &[key, chunk] : afterLayer->Chunks)
                    affectedChunkKeys.Add(key);

                TEArray<TileChangeEntry> changes;
                static const TileChunk s_EmptyChunk{};

                for (int64_t chunkKey : affectedChunkKeys)
                {
                    const TileChunk *beforePtr = m_StrokeBeforeChunks.Find(chunkKey);
                    const TileChunk *afterPtr = afterLayer->Chunks.Find(chunkKey);
                    const TileChunk &beforeChunk = beforePtr ? *beforePtr : s_EmptyChunk;
                    const TileChunk &afterChunk = afterPtr ? *afterPtr : s_EmptyChunk;

                    int32_t cx = 0, cy = 0;
                    TilemapComponent::UnpackChunkKey(chunkKey, cx, cy);
                    const int baseX = cx * kTilemapChunkSize;
                    const int baseY = cy * kTilemapChunkSize;

                    for (int ly = 0; ly < kTilemapChunkSize; ++ly)
                    {
                        for (int lx = 0; lx < kTilemapChunkSize; ++lx)
                        {
                            const size_t idx = static_cast<size_t>(ly * kTilemapChunkSize + lx);
                            const TileData &b = beforeChunk.Tiles[idx];
                            const TileData &a = afterChunk.Tiles[idx];
                            if (b.TileID != a.TileID || b.FlipH != a.FlipH || b.FlipV != a.FlipV ||
                                b.RotationSteps != a.RotationSteps)
                            {
                                TileChangeEntry entry;
                                entry.LayerIndex = m_StrokeLayerIndex;
                                entry.X = baseX + lx;
                                entry.Y = baseY + ly;
                                entry.Before = b;
                                entry.After = a;
                                changes.Add(entry);
                            }
                        }
                    }
                }

                if (!changes.IsEmpty())
                {
                    if (m_AutoRebuildColliders)
                        tilemap->RebuildColliders(&scene->GetEntityManager(), targetEntity);
                    EditorWorld::GetUndoHistory().PushAndExecute(
                        BuildTilemapStrokeUndoEntry(scene, targetEntity, "Paint Tilemap Stroke", changes));
                }
            }

            m_IsPaintingStroke = false;
            m_StrokeBeforeChunks.Clear();
        }
    }
}

TE_REGISTER_EDITOR_MODE_DESC(TilemapPainterMode, TilemapPainterMode::BuildDescriptor);

static const bool s_TilemapInspectorRegistered = []()
{
    auto &compReg = ComponentRegistry::Get();
    compReg.RegisterHiddenProperty("TilemapComponent", "TileSetHandle");
    compReg.RegisterHiddenProperty("TilemapComponent", "MaterialHandle");
    compReg.RegisterInspectorDrawer("TilemapComponent",
                                    [](EntityManager *, EntityID, void *ptr)
                                    {
                                        auto *tm = static_cast<TilemapComponent *>(ptr);
                                        TERef<Scene> activeScene = SceneManager::Get().GetActiveScene();
                                        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                                        TilemapPainterMode::DrawTileSetAssetPicker("TileSet Asset", tm, activeScene);
                                        TilemapPainterMode::DrawMaterialAssetPicker("Material Asset", tm, activeScene);
                                        TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                                        if (TimeGUI::Button("Open Tilemap Painter"))
                                            EditorWorld::SetActiveMode("Tilemap Painter");
                                    });
    compReg.RegisterEditorAction<TilemapComponent>(
        "TilemapComponent", "Rebuild Colliders",
        [](EntityManager *em, EntityID id, TilemapComponent *tm) { tm->RebuildColliders(em, id); }, "",
        "Rebuild box colliders from collidable tilemap layers");
    return true;
}();
