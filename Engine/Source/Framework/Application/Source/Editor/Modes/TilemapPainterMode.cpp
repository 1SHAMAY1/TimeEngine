#include "PreRequisites.h"
#include "Editor/Modes/TilemapPainterMode.hpp"
#include "Editor/History/EditorCommandHistory.hpp"
#include "Layers/EditorLayer.hpp"
#include "AssetManager.hpp"
#include "TileSetAsset.hpp"
#include "Scene.hpp"
#include "SceneManager.hpp"
#include "EntityManager.hpp"
#include "GameplayUtils.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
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
    if (!m_PanelOpen)
        return;

    TimeGUI::SetNextWindowSize(TEVector2(300.0f, 520.0f), TimeGUICond_FirstUseEver);
    TimeGUI::Begin("Tilemap Painter", &m_PanelOpen);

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

void TilemapPainterMode::OnViewportOverlayRender(EditorLayer *editor, const TEVector2 &vpMin, const TEVector2 &vpSize)
{
    if (!editor || vpSize.x <= 1.0f || vpSize.y <= 1.0f)
        return;

    auto scene = editor->GetActiveScene();
    if (!scene)
        return;

    auto &em = scene->GetEntityManager();
    EntityID targetEntity = 0;
    TilemapComponent *tilemap = nullptr;

    const auto &selected = editor->GetSelectedEntities();
    if (!selected.empty())
    {
        Entity primary = *selected.begin();
        tilemap = em.GetComponent<TilemapComponent>(primary.GetID());
        if (tilemap)
            targetEntity = primary.GetID();
    }
    if (!tilemap)
    {
        for (EntityID id : em.GetAliveEntities())
        {
            if (auto *cand = em.GetComponent<TilemapComponent>(id))
            {
                tilemap = cand;
                targetEntity = id;
                break;
            }
        }
    }
    if (!tilemap || tilemap->GetLayerCount() == 0)
        return;

    if (m_ActiveLayer >= tilemap->GetLayerCount())
        m_ActiveLayer = 0;

    TEMatrix4 worldMat = GameplayUtils::ResolveWorldTransform(em, Entity(targetEntity, &em), nullptr);
    TEVector camPos = editor->GetCameraPosition();
    float camZoom = editor->GetCameraZoom();
    TEVector2 camPos2D(camPos.x, camPos.y);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    auto toScreen = [&](const TEVector2 &localPt) -> TEVector2
    {
        TEVector4 wp = worldMat * TEVector4(localPt.x, localPt.y, 0.0f, 1.0f);
        return vpMin + GameplayUtils::WorldToViewportPixel(TEVector2(wp.x, wp.y), vpSize, camPos2D, camZoom);
    };

    const float mapW = static_cast<float>(tilemap->GridWidth) * tilemap->TileSize.x;
    const float mapH = static_cast<float>(tilemap->GridHeight) * tilemap->TileSize.y;

    // 1. Subtle Tilemap Grid Bounds & Cell Lines
    if (m_ShowGrid)
    {
        for (int gx = 0; gx <= tilemap->GridWidth; ++gx)
        {
            float lx = static_cast<float>(gx) * tilemap->TileSize.x;
            dl.AddLine(toScreen(TEVector2(lx, 0.0f)), toScreen(TEVector2(lx, mapH)), 0x3366AA88, 1.0f);
        }
        for (int gy = 0; gy <= tilemap->GridHeight; ++gy)
        {
            float ly = static_cast<float>(gy) * tilemap->TileSize.y;
            dl.AddLine(toScreen(TEVector2(0.0f, ly)), toScreen(TEVector2(mapW, ly)), 0x3366AA88, 1.0f);
        }
        dl.AddRect(toScreen(TEVector2(0.0f, mapH)), toScreen(TEVector2(mapW, 0.0f)), 0xAA44CC88, 0.0f, 0, 1.5f);
    }

    // 2. Screen-to-World-to-Grid Cursor Conversion
    TEVector2 mousePos = TimeGUI::GetMousePos();
    const bool insideVP = (mousePos.x >= vpMin.x && mousePos.x <= vpMin.x + vpSize.x &&
                           mousePos.y >= vpMin.y && mousePos.y <= vpMin.y + vpSize.y);
    float aspect = (vpSize.y > 0.0f) ? (vpSize.x / vpSize.y) : 1.0f;
    float worldPerPixelX = (aspect * camZoom * 2.0f) / vpSize.x;
    float worldPerPixelY = (camZoom * 2.0f) / vpSize.y;
    TEVector2 centerOffset = mousePos - (vpMin + vpSize * 0.5f);
    TEVector2 mouseWorld(camPos.x + centerOffset.x * worldPerPixelX, camPos.y - centerOffset.y * worldPerPixelY);

    int gx = -1;
    int gy = -1;
    const bool inGrid = insideVP && tilemap->WorldToGrid(mouseWorld, worldMat, gx, gy);

    TERef<TileSetAsset> tileSet =
        tilemap->GetTileSetHandle() != 0 ? AssetManager::GetAsset<TileSetAsset>(tilemap->GetTileSetHandle()) : nullptr;

    // 3. Live Ghost Cell / Rect Preview & Bottom-Left Artist Status Pill
    if (inGrid)
    {
        TEVector2 cMin = toScreen(TEVector2(static_cast<float>(gx) * tilemap->TileSize.x,
                                            static_cast<float>(gy + 1) * tilemap->TileSize.y));
        TEVector2 cMax = toScreen(TEVector2(static_cast<float>(gx + 1) * tilemap->TileSize.x,
                                            static_cast<float>(gy) * tilemap->TileSize.y));
        dl.AddRectFilled(cMin, cMax, 0x3344EE99);
        dl.AddRect(cMin, cMax, 0xFF44EE99, 0.0f, 0, 2.0f);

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
            dl.AddRectFilled(rMin, rMax, 0x4433BBFF);
            dl.AddRect(rMin, rMax, 0xFF33CCFF, 0.0f, 0, 2.0f);
        }
    }

    const TilemapLayer *activeLayerPtr = tilemap->GetLayer(m_ActiveLayer);
    TEString statusLine = "Tilemap Painter | Layer: " + (activeLayerPtr ? activeLayerPtr->Name : TEString("0"));
    if (inGrid)
        statusLine += " | Cell: (" + TEString::FromInt(gx) + ", " + TEString::FromInt(gy) + ")";
    statusLine += " | Tile #" + TEString::FromInt(m_SelectedTileID) +
                  " | Rot " + TEString::FromInt(m_RotationSteps * 90) + " deg | [LMB Paint] [RMB Erase] [Alt Pick]";
    TEVector2 pillPos(vpMin.x + 14.0f, vpMin.y + vpSize.y - 34.0f);
    dl.AddRectFilled(pillPos, TEVector2(pillPos.x + 560.0f, pillPos.y + 24.0f), 0xCC121820, 5.0f);
    dl.AddText(TEVector2(pillPos.x + 8.0f, pillPos.y + 4.0f), 0xFFD8F3E5, statusLine.c_str());

    // 4. Interactive Mouse Painting + Atomic Stroke Undo/Redo
    const bool viewportInteractive = editor->IsViewportHovered();
    const bool altHeld = TimeGUI::GetIO().KeyAlt;

    // Alt+LMB or Eyedropper picks tile & transform directly from hovered cell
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

    if (!m_IsPaintingStroke && viewportInteractive && inGrid && (TimeGUI::IsMouseClicked(0) || TimeGUI::IsMouseClicked(1)))
    {
        if (const TilemapLayer *layer = tilemap->GetLayer(m_ActiveLayer))
        {
            m_IsPaintingStroke = true;
            m_StrokeMouseButton = TimeGUI::IsMouseClicked(1) ? 1 : 0;
            m_StrokeLayerIndex = m_ActiveLayer;
            m_StrokeBeforeSnapshot = layer->Tiles;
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
                    tilemap->EraseAutotile(m_StrokeLayerIndex, gx, gy, m_SelectedTerrainID, tileSet.get());
                else
                    tilemap->ClearTileOnLayer(m_StrokeLayerIndex, gx, gy);
            }
            else if (m_ActiveTool == TilemapBrushTool::Brush)
            {
                tilemap->SetTileOnLayer(m_StrokeLayerIndex, gx, gy, m_SelectedTileID, m_FlipH, m_FlipV, m_RotationSteps);
            }
            else if (m_ActiveTool == TilemapBrushTool::FloodFill)
            {
                tilemap->FloodFill(m_StrokeLayerIndex, gx, gy, m_SelectedTileID);
            }
            else if (m_ActiveTool == TilemapBrushTool::Autotile && tileSet)
            {
                tilemap->PaintAutotile(m_StrokeLayerIndex, gx, gy, m_SelectedTerrainID, tileSet.get());
            }
            else if (m_ActiveTool == TilemapBrushTool::Prop && tileSet)
            {
                tilemap->StampProp(m_StrokeLayerIndex, gx, gy, m_SelectedPropID, tileSet.get());
            }
        }

        if (!buttonDown)
        {
            if (m_StrokeMouseButton == 0 && m_ActiveTool == TilemapBrushTool::RectFill && inGrid)
            {
                tilemap->FillRect(m_StrokeLayerIndex, m_RectStartX, m_RectStartY, gx, gy, m_SelectedTileID);
            }

            // Diff before vs after snapshot and commit one atomic TilemapStrokeCommand
            if (const TilemapLayer *afterLayer = tilemap->GetLayer(m_StrokeLayerIndex))
            {
                TEArray<TileChangeEntry> changes;
                const size_t count = (m_StrokeBeforeSnapshot.Num() < afterLayer->Tiles.Num())
                                         ? m_StrokeBeforeSnapshot.Num()
                                         : afterLayer->Tiles.Num();
                for (size_t idx = 0; idx < count; ++idx)
                {
                    const TileData &b = m_StrokeBeforeSnapshot[idx];
                    const TileData &a = afterLayer->Tiles[idx];
                    if (b.TileID != a.TileID || b.FlipH != a.FlipH || b.FlipV != a.FlipV ||
                        b.RotationSteps != a.RotationSteps)
                    {
                        TileChangeEntry entry;
                        entry.LayerIndex = m_StrokeLayerIndex;
                        entry.X = static_cast<int>(idx) % tilemap->GridWidth;
                        entry.Y = static_cast<int>(idx) / tilemap->GridWidth;
                        entry.Before = b;
                        entry.After = a;
                        changes.Add(entry);
                    }
                }

                if (!changes.IsEmpty())
                {
                    if (m_AutoRebuildColliders)
                        tilemap->RebuildColliders();
                    auto cmd = CreateRef<TilemapStrokeCommand>(scene, targetEntity, "Paint Tilemap Stroke", changes);
                    EditorCommandHistory::Get().ExecuteCommand(cmd);
                }
            }

            m_IsPaintingStroke = false;
            m_StrokeBeforeSnapshot.Clear();
        }
    }
}
