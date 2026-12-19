#include "PreRequisites.h"
#include "Editor/Modes/TilemapPainterMode.hpp"
#include "Editor/History/EditorCommandHistory.hpp"
#include "Layers/EditorLayer.hpp"
#include "AssetManager.hpp"
#include "TileSetAsset.hpp"
#include "Scene.hpp"
#include "SceneManager.hpp"
#include "EntityManager.hpp"
#include "TagComponent.hpp"
#include "TimeGUI.hpp"

TilemapStrokeCommand::TilemapStrokeCommand(const TERef<Scene> &scene, EntityID entityID,
                                           const TEString &description, const TEArray<TileChangeEntry> &changes)
    : m_Scene(scene), m_EntityID(entityID), m_Description(description), m_Changes(changes)
{
}

void TilemapStrokeCommand::Execute()
{
    if (!m_Scene)
        return;

    auto *tilemap = m_Scene->GetEntityManager().GetComponent<TilemapComponent>(m_EntityID);
    if (!tilemap)
        return;

    for (const auto &c : m_Changes)
    {
        tilemap->SetTileOnLayer(c.LayerIndex, c.X, c.Y, c.After.TileID, c.After.FlipH, c.After.FlipV,
                                c.After.RotationSteps);
    }
    if (tilemap->AutoColliders && tilemap->AreCollidersDirty())
    {
        tilemap->RebuildColliders();
    }
    m_Scene->MarkDirty(true);
}

void TilemapStrokeCommand::Undo()
{
    if (!m_Scene)
        return;

    auto *tilemap = m_Scene->GetEntityManager().GetComponent<TilemapComponent>(m_EntityID);
    if (!tilemap)
        return;

    for (size_t i = m_Changes.Num(); i > 0; --i)
    {
        const auto &c = m_Changes[i - 1];
        tilemap->SetTileOnLayer(c.LayerIndex, c.X, c.Y, c.Before.TileID, c.Before.FlipH, c.Before.FlipV,
                                c.Before.RotationSteps);
    }
    if (tilemap->AutoColliders && tilemap->AreCollidersDirty())
    {
        tilemap->RebuildColliders();
    }
    m_Scene->MarkDirty(true);
}

void TilemapPainterMode::OnEnter()
{
    m_AnimPreviewTimer = 0.0f;
}

void TilemapPainterMode::OnUpdate(float dt)
{
    if (dt > 0.0f && dt < 0.25f)
    {
        m_AnimPreviewTimer += dt;
    }
}

void TilemapPainterMode::OnExit() {}

TEVector4 TilemapPainterMode::ResolvePreviewUV(const TERef<TileSetAsset> &tileSet, int tileID) const
{
    if (!tileSet)
        return TEVector4(0.0f, 0.0f, 1.0f, 1.0f);

    if (const auto *anim = tileSet->FindAnimatedTile(tileID))
    {
        if (anim->FrameTileIDs.Num() > 0 && anim->FrameRate > 0.0f)
        {
            int frameIdx = static_cast<int>(m_AnimPreviewTimer * anim->FrameRate) %
                           static_cast<int>(anim->FrameTileIDs.Num());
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
        const char *Label;
        const char *Tip;
    };

    static const ToolDef s_Tools[] = {
        {TilemapBrushTool::Brush, "B", "Brush (Paint tile)"},
        {TilemapBrushTool::Erase, "E", "Erase (Clear tile)"},
        {TilemapBrushTool::RectFill, "R", "Rect Fill"},
        {TilemapBrushTool::FloodFill, "G", "Flood Fill"},
        {TilemapBrushTool::Autotile, "A", "Wang 47-Tile Autotile"},
        {TilemapBrushTool::Eyedropper, "I", "Eyedropper (Alt+Click)"},
        {TilemapBrushTool::Prop, "P", "Multi-Tile Prop Stamp"},
    };

    for (size_t i = 0; i < 7; ++i)
    {
        bool active = (m_ActiveTool == s_Tools[i].Tool);
        if (active)
        {
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.20f, 0.65f, 0.45f, 0.95f));
        }
        if (TimeGUI::Button(s_Tools[i].Label, TEVector2(30.0f, 26.0f)))
        {
            m_ActiveTool = s_Tools[i].Tool;
        }
        if (active)
        {
            TimeGUI::PopStyleColor();
        }
        if (TimeGUI::IsItemHovered())
        {
            TimeGUI::SetTooltip(s_Tools[i].Tip);
        }
        if (i < 6)
            TimeGUI::SameLine();
    }
}

void TilemapPainterMode::DrawBrushTransformBar()
{
    if (TimeGUI::Checkbox("Flip H", &m_FlipH))
    {
    }
    TimeGUI::SameLine();
    if (TimeGUI::Checkbox("Flip V", &m_FlipV))
    {
    }
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("Q -90"))
    {
        m_RotationSteps = (m_RotationSteps + 3) % 4;
    }
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("W +90"))
    {
        m_RotationSteps = (m_RotationSteps + 1) % 4;
    }
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("%d deg", m_RotationSteps * 90);
}

void TilemapPainterMode::DrawLayersList(TilemapComponent *tilemap)
{
    if (!tilemap)
        return;

    if (m_ActiveLayer >= tilemap->GetLayerCount() && tilemap->GetLayerCount() > 0)
        m_ActiveLayer = tilemap->GetLayerCount() - 1;

    TimeGUI::TextColored(TEColor(0.75f, 0.85f, 0.95f, 1.0f), "Layers");
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("+ Layer"))
    {
        int newIdx = tilemap->AddLayer("Layer " + TEString::FromInt(static_cast<int>(tilemap->GetLayerCount())),
                                       static_cast<int>(tilemap->GetLayerCount()), false);
        m_ActiveLayer = static_cast<size_t>(newIdx);
    }

    for (size_t i = 0; i < tilemap->GetLayerCount(); ++i)
    {
        TilemapLayer *layer = tilemap->GetLayer(i);
        if (!layer)
            continue;

        TimeGUI::PushID(static_cast<int>(i));

        bool vis = layer->bIsVisible;
        if (TimeGUI::Checkbox("##Vis", &vis))
        {
            tilemap->SetLayerVisibility(i, vis);
        }
        TimeGUI::SameLine();

        bool col = layer->bIsCollidable;
        if (TimeGUI::Checkbox("##Col", &col))
        {
            tilemap->SetLayerCollidable(i, col);
        }
        if (TimeGUI::IsItemHovered())
        {
            TimeGUI::SetTooltip("Layer Collidable");
        }
        TimeGUI::SameLine();

        bool isSelected = (m_ActiveLayer == i);
        TEString rowLabel = layer->Name + " [Z:" + TEString::FromInt(layer->ZIndex) + "]##LayerSel";
        if (TimeGUI::Selectable(rowLabel, isSelected))
        {
            m_ActiveLayer = i;
        }

        if (isSelected && tilemap->GetLayerCount() > 1)
        {
            if (TimeGUI::SmallButton("Up") && i > 0)
            {
                tilemap->MoveLayer(i, i - 1);
                m_ActiveLayer = i - 1;
            }
            TimeGUI::SameLine();
            if (TimeGUI::SmallButton("Down") && i + 1 < tilemap->GetLayerCount())
            {
                tilemap->MoveLayer(i, i + 1);
                m_ActiveLayer = i + 1;
            }
            TimeGUI::SameLine();
            if (TimeGUI::SmallButton("Delete"))
            {
                tilemap->RemoveLayer(i);
                if (m_ActiveLayer >= tilemap->GetLayerCount() && tilemap->GetLayerCount() > 0)
                    m_ActiveLayer = tilemap->GetLayerCount() - 1;
                TimeGUI::PopID();
                break;
            }
        }

        TimeGUI::PopID();
    }

    if (TilemapLayer *active = tilemap->GetLayer(m_ActiveLayer))
    {
        TimeGUI::SliderFloat("Opacity", &active->Opacity, 0.0f, 1.0f);
    }
}

void TilemapPainterMode::DrawTilesPalette(const TERef<TileSetAsset> &tileSet, const TERef<Texture> &atlasTex)
{
    if (!tileSet)
    {
        TimeGUI::TextDisabled("Assign a .tetileset asset in the Inspector.");
        return;
    }

    TimeGUI::SliderFloat("Zoom", &m_ThumbnailSize, 24.0f, 72.0f);

    const auto &tiles = tileSet->GetTiles();
    if (tiles.IsEmpty())
    {
        TimeGUI::TextDisabled("No tiles defined in TileSet.");
        return;
    }

    int cols = static_cast<int>(260.0f / (m_ThumbnailSize + 6.0f));
    if (cols < 1)
        cols = 1;

    int drawn = 0;
    for (const auto &entry : tiles)
    {
        TimeGUI::PushID(entry.TileID);
        bool selected = (m_SelectedTileID == entry.TileID && m_ActiveTool == TilemapBrushTool::Brush);
        if (selected)
        {
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.20f, 0.70f, 0.45f, 1.0f));
        }

        if (atlasTex)
        {
            TEVector4 uv = ResolvePreviewUV(tileSet, entry.TileID);
            uintptr_t texID = static_cast<uintptr_t>(atlasTex->GetRendererID());
            if (TimeGUI::ImageButton(("##Tile_" + TEString::FromInt(entry.TileID)).c_str(),
                                     reinterpret_cast<void *>(texID), TEVector2(m_ThumbnailSize, m_ThumbnailSize),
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
            TimeGUI::PopStyleColor();
        }
        if (TimeGUI::IsItemHovered())
        {
            TEString tip = "Tile #" + TEString::FromInt(entry.TileID) + " (" + entry.Tag + ")";
            if (entry.IsCollidable)
                tip += " [Solid]";
            TimeGUI::SetTooltip(tip);
        }

        ++drawn;
        if (drawn % cols != 0)
            TimeGUI::SameLine();

        TimeGUI::PopID();
    }
    TimeGUI::NewLine();
}

void TilemapPainterMode::DrawTerrainPalette(const TERef<TileSetAsset> &tileSet, const TERef<Texture> &atlasTex)
{
    if (!tileSet)
    {
        TimeGUI::TextDisabled("Assign a .tetileset asset in the Inspector.");
        return;
    }

    const auto &rules = tileSet->GetTerrainRules();
    if (rules.IsEmpty())
    {
        TimeGUI::TextDisabled("No terrain rules defined in TileSet.");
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

void TilemapPainterMode::DrawPropsPalette(const TERef<TileSetAsset> &tileSet, const TERef<Texture> &atlasTex)
{
    if (!tileSet)
    {
        TimeGUI::TextDisabled("Assign a .tetileset asset in the Inspector.");
        return;
    }

    const auto &props = tileSet->GetProps();
    if (props.IsEmpty())
    {
        TimeGUI::TextDisabled("No multi-tile props defined in TileSet.");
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

void TilemapPainterMode::OnTimeGUIRender()
{
    TERef<Scene> scene = SceneManager::Get().GetActiveScene();
    TimeGUI::Begin("Tilemap Painter");

    if (!scene)
    {
        TimeGUI::TextDisabled("No active scene.");
        TimeGUI::End();
        return;
    }

    // Locate the first TilemapComponent entity if selection isn't exposed directly
    EntityID targetEntity = 0;
    TilemapComponent *tilemap = nullptr;
    auto &em = scene->GetEntityManager();
    for (EntityID id : em.GetAliveEntities())
    {
        if (auto *tm = em.GetComponent<TilemapComponent>(id))
        {
            targetEntity = id;
            tilemap = tm;
            break;
        }
    }

    if (!tilemap)
    {
        TimeGUI::TextDisabled("No TilemapComponent found in the scene.");
        if (TimeGUI::Button("+ Create Tilemap Layer", TEVector2(-1.0f, 28.0f)))
        {
            Entity e = scene->CreateEntity("Tilemap Layer");
            e.AddComponent<TilemapComponent>();
            scene->MarkDirty(true);
        }
        TimeGUI::End();
        return;
    }

    auto *tag = em.GetComponent<TagComponent>(targetEntity);
    TimeGUI::TextColored(TEColor(0.35f, 0.90f, 0.55f, 1.0f), "Target: %s",
                         tag ? tag->Tag.c_str() : "Tilemap");

    TERef<TileSetAsset> tileSet =
        tilemap->GetTileSetHandle() != 0 ? AssetManager::GetAsset<TileSetAsset>(tilemap->GetTileSetHandle()) : nullptr;
    TERef<Texture> atlasTex =
        (tileSet && tileSet->GetTextureAtlasHandle() != 0)
            ? AssetManager::GetAsset<Texture>(tileSet->GetTextureAtlasHandle())
            : nullptr;

    if (tileSet)
    {
        TimeGUI::TextDisabled("TileSet: %s", tileSet->GetName().c_str());
    }
    else
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.75f, 0.3f, 1.0f), "No TileSet assigned.");
    }

    TimeGUI::Separator();
    DrawToolStrip();
    DrawBrushTransformBar();
    TimeGUI::Separator();
    DrawLayersList(tilemap);
    TimeGUI::Separator();

    // Palette tabs
    if (TimeGUI::SmallButton("Tiles"))
        m_PaletteTab = 0;
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("Terrain"))
        m_PaletteTab = 1;
    TimeGUI::SameLine();
    if (TimeGUI::SmallButton("Props"))
        m_PaletteTab = 2;

    TimeGUI::Spacing();
    if (m_PaletteTab == 0)
        DrawTilesPalette(tileSet, atlasTex);
    else if (m_PaletteTab == 1)
        DrawTerrainPalette(tileSet, atlasTex);
    else
        DrawPropsPalette(tileSet, atlasTex);

    TimeGUI::Separator();
    TimeGUI::Checkbox("Show Grid", &m_ShowGrid);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Auto-Rebuild", &m_AutoRebuildColliders);

    if (TimeGUI::Button("Rebuild Colliders", TEVector2(-1.0f, 24.0f)))
    {
        tilemap->RebuildColliders();
        scene->MarkDirty(true);
    }

    TimeGUI::End();
}
