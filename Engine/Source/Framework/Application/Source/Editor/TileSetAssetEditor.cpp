#include "PreRequisites.h"
#include "TileSetAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "AssetManager.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "Log.h"

TE_REGISTER_ASSET_EDITOR(TileSetAssetEditor)

void TileSetAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/TileSetIcon", min, max);
}

TERef<Texture> TileSetAssetEditor::ResolveAtlasTexture(AssetHandle handle) const
{
    if (handle == NullAssetHandle)
        return nullptr;

    TERef<Texture> tex = AssetManager::GetAsset<Texture>(handle);
    if (tex && tex->GetRendererID() != 0)
        return tex;

    TEString texPath = AssetRegistry::GetPath(handle);
    if (texPath.IsEmpty() || !TEFileSystem::Exists(texPath))
        return nullptr;

    if (texPath.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase))
    {
        TEString imagePath;
        TEString baseDir = texPath.GetParentPath();
        TEFileSystem::ForEachLine(
            texPath,
            [&imagePath](const TEString &line)
            {
                TEString t = line.Trim();
                if (t.StartsWith("ImagePath: "))
                {
                    imagePath = t.Mid(11).Trim();
                    return false;
                }
                if (t.StartsWith("TexturePath: "))
                {
                    imagePath = t.Mid(13).Trim();
                    return false;
                }
                return true;
            });

        if (imagePath.IsEmpty())
            return nullptr;

        if (!TEFileSystem::Exists(imagePath) && !baseDir.IsEmpty())
        {
            TEString combined = baseDir / imagePath;
            if (TEFileSystem::Exists(combined))
                imagePath = combined;
        }
        texPath = imagePath;
    }

    if (!TEFileSystem::Exists(texPath))
        return nullptr;

    return CreateRef<Texture>(texPath);
}

bool TileSetAssetEditor::DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const
{
    uint64 regGen = AssetRegistry::GetGeneration();
    if (regGen != m_ThumbnailRegistryGen)
    {
        m_ThumbnailRegistryGen = regGen;
        TEArray<TEString> staleKeys;
        for (const auto &kv : m_ThumbnailCache)
        {
            if (!kv.second || kv.second->GetRendererID() == 0)
                staleKeys.Add(kv.first);
        }
        for (size_t i = 0; i < staleKeys.Num(); ++i)
            m_ThumbnailCache.Remove(staleKeys[i]);
    }

    TERef<Texture> tex = nullptr;
    if (TERef<Texture> *found = m_ThumbnailCache.Find(assetPath))
    {
        tex = *found;
    }
    else
    {
        TileSetAsset probe;
        if (TileSetAsset::LoadFromFile(probe, assetPath) && probe.GetTextureAtlasHandle() != 0)
            tex = ResolveAtlasTexture(probe.GetTextureAtlasHandle());
        m_ThumbnailCache[assetPath] = tex;
    }

    if (!tex || tex->GetRendererID() == 0)
        return false;

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(min, max, TIMEGUI_COL32(24, 26, 32, 255), 4.0f);
    float tw = static_cast<float>(tex->GetWidth());
    float th = static_cast<float>(tex->GetHeight());
    float bw = max.x - min.x;
    float bh = max.y - min.y;
    TEVector2 pMin = min;
    TEVector2 pMax = max;
    if (tw > 0.0f && th > 0.0f && bw > 0.0f && bh > 0.0f)
    {
        float scale = Min(bw / tw, bh / th);
        float dw = tw * scale;
        float dh = th * scale;
        pMin = TEVector2(min.x + (bw - dw) * 0.5f, min.y + (bh - dh) * 0.5f);
        pMax = TEVector2(pMin.x + dw, pMin.y + dh);
    }
    dl.AddImage((void *)(uintptr_t)tex->GetRendererID(), pMin, pMax, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f));
    return true;
}

TEVector4 TileSetAssetEditor::GetLiveTileUV(const TileSetAsset *tileset, const TileSetEntry &entry) const
{
    if (const auto *anim = tileset->FindAnimatedTile(entry.TileID))
    {
        if (anim->FrameTileIDs.Num() > 0 && anim->FrameRate > 0.0f)
        {
            int frameIdx =
                static_cast<int>(m_AnimPreviewTimer * anim->FrameRate) % static_cast<int>(anim->FrameTileIDs.Num());
            if (frameIdx < 0)
                frameIdx = 0;
            int targetTileID = anim->FrameTileIDs[static_cast<size_t>(frameIdx)];
            if (const auto *targetTile = tileset->FindTile(targetTileID))
                return targetTile->UVRect;
        }
    }
    return entry.UVRect;
}

void TileSetAssetEditor::DrawTileThumbnail(const TileSetAsset *tileset, int32 tileID, const TEVector2 &size) const
{
    const auto *tile = tileset->FindTile(tileID);
    uintptr_t texID = m_CachedAtlasTexture ? static_cast<uintptr_t>(m_CachedAtlasTexture->GetRendererID()) : 0;
    if (texID != 0 && tile)
    {
        TEVector4 uv = GetLiveTileUV(tileset, *tile);
        TimeGUI::Image(reinterpret_cast<void *>(texID), size, TEVector2(uv.x, uv.y), TEVector2(uv.z, uv.w));
    }
    else
    {
        TimeGUI::BeginDisabled(true);
        TimeGUI::Button((tile ? TEString::FromInt(tileID) : TEString("?")) + "##thumb_" + TEString::FromInt(tileID),
                        size);
        TimeGUI::EndDisabled();
    }
}

void TileSetAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    TileSetAsset *tileset = world.GetData<TileSetAsset>(tab.LoadedAssetHandle);
    if (!tileset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "TileSetAsset");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "TileSetAsset", tab.Title, tab.AssetPath);
        tileset = world.GetData<TileSetAsset>(tab.LoadedAssetHandle);
    }

    if (!tileset)
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.3f, 0.3f, 1.0f), "Failed to load TileSet asset.");
        return;
    }

    // Advance live animation preview timer
    float dt = TimeGUI::GetIO().DeltaTime;
    m_AnimPreviewTimer += (dt > 0.0f && dt < 0.25f) ? dt : 0.016f;

    // Resolve cached atlas texture if handle is set or changed
    AssetHandle curAtlasHandle = tileset->GetTextureAtlasHandle();
    if (curAtlasHandle != m_CachedAtlasHandle || (curAtlasHandle != 0 && !m_CachedAtlasTexture))
    {
        m_CachedAtlasHandle = curAtlasHandle;
        m_CachedAtlasTexture = ResolveAtlasTexture(curAtlasHandle);
    }

    // Top Header & Save Button
    TimeGUI::TextColored(TEColor(0.35f, 0.90f, 0.55f, 1.0f), "TileSet Asset: %s", tileset->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.c_str());

    float availSaveW = TimeGUI::GetContentRegionAvail().x;
    if (availSaveW > 120.0f)
        TimeGUI::SameLine(TimeGUI::GetCursorPosX() + availSaveW - 114.0f);
    if (EditorUtils::SuccessIconButton("Save Asset", "UI/SaveIcon", TEVector2(110.0f, 24.0f)))
    {
        AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        TE_CORE_INFO("TileSetAssetEditor: Saved '{0}'", tab.AssetPath.c_str());
    }

    TimeGUI::Separator();

    float totalWidth = TimeGUI::GetContentRegionAvail().x;
    float leftWidth = totalWidth * 0.52f;

    if (TimeGUI::BeginChild("TileSetAtlasPane", TEVector2(leftWidth, 0.0f), true))
    {
        DrawAtlasPane(tileset, tab.AssetPath);
    }
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    if (TimeGUI::BeginChild("TileSetInspectorPane", TEVector2(0.0f, 0.0f), true))
    {
        if (TimeGUI::BeginTabBar("TileSetModes"))
        {
            if (TimeGUI::BeginTabItem("Select"))
            {
                DrawSelectMode(tileset, tab.AssetPath);
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Props"))
            {
                DrawPropsMode(tileset, tab.AssetPath);
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Terrains"))
            {
                DrawTerrainsMode(tileset, tab.AssetPath);
                TimeGUI::EndTabItem();
            }
            TimeGUI::EndTabBar();
        }
    }
    TimeGUI::EndChild();

    DrawTileEditModal(tileset, tab.AssetPath);
}

void TileSetAssetEditor::DrawAtlasPane(TileSetAsset *tileset, const TEString &assetPath)
{
    AssetHandle atlasHandle = tileset->GetTextureAtlasHandle();
    bool texDirty = false;
    if (EditorUtils::DrawAssetPicker("Texture", atlasHandle, "Texture2D", &texDirty))
    {
        m_CachedAtlasHandle = atlasHandle;
        m_CachedAtlasTexture = ResolveAtlasTexture(atlasHandle);
        tileset->SetTextureAtlasHandle(atlasHandle);
        if (m_CachedAtlasTexture)
        {
            if (m_CachedAtlasTexture->GetWidth() > 0)
                tileset->SetAtlasWidth(static_cast<int>(m_CachedAtlasTexture->GetWidth()));
            if (m_CachedAtlasTexture->GetHeight() > 0)
                tileset->SetAtlasHeight(static_cast<int>(m_CachedAtlasTexture->GetHeight()));
        }
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    int atlasW = tileset->GetAtlasWidth();
    int atlasH = tileset->GetAtlasHeight();
    int tileW = tileset->GetTileWidth();
    int tileH = tileset->GetTileHeight();
    int margin = tileset->GetMargin();
    int spacing = tileset->GetSpacing();

    TimeGUI::PushItemWidth(90.0f);
    if (TimeGUI::InputInt("Atlas W", &atlasW))
    {
        tileset->SetAtlasWidth(atlasW);
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }
    TimeGUI::SameLine();
    if (TimeGUI::InputInt("Atlas H", &atlasH))
    {
        tileset->SetAtlasHeight(atlasH);
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    if (TimeGUI::InputInt("Tile W", &tileW))
    {
        tileset->SetTileWidth(tileW);
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }
    TimeGUI::SameLine();
    if (TimeGUI::InputInt("Tile H", &tileH))
    {
        tileset->SetTileHeight(tileH);
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    if (TimeGUI::InputInt("Margin", &margin))
    {
        tileset->SetMargin(margin);
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }
    TimeGUI::SameLine();
    if (TimeGUI::InputInt("Spacing", &spacing))
    {
        tileset->SetSpacing(spacing);
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }
    TimeGUI::PopItemWidth();

    TimeGUI::SameLine();
    if (EditorUtils::PrimaryButton("Slice Grid", TEVector2(105.0f, 24.0f)))
    {
        tileset->ClearTiles();
        int aw = tileset->GetAtlasWidth();
        int ah = tileset->GetAtlasHeight();
        int tw = tileset->GetTileWidth();
        int th = tileset->GetTileHeight();
        int m = tileset->GetMargin();
        int sp = tileset->GetSpacing();
        int nextID = 0;

        for (int y = m; y + th <= ah - m; y += (th + sp))
        {
            for (int x = m; x + tw <= aw - m; x += (tw + sp))
            {
                TileSetEntry entry;
                entry.TileID = nextID++;
                entry.UVRect = TEVector4(static_cast<float>(x) / aw, static_cast<float>(y) / ah,
                                         static_cast<float>(x + tw) / aw, static_cast<float>(y + th) / ah);
                entry.Tag = "Tile_" + TEString::FromInt(entry.TileID);
                tileset->AddTile(entry);
            }
        }
        m_SelectedTileIndex = tileset->GetTiles().Num() > 0 ? 0 : -1;
        m_MultiSelectedTileIndices.Clear();
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    TimeGUI::Separator();

    // Live Interactive Atlas Canvas
    const auto &tiles = tileset->GetTiles();
    TimeGUI::TextDisabled("Click tile to select | Shift+Click to multi-select (%zu tiles)", tiles.Num());

    if (TimeGUI::BeginChild("AtlasCanvasScroll", TEVector2(0.0f, 0.0f), true, TimeGUIWindowFlags_HorizontalScrollbar))
    {
        float aw = static_cast<float>(tileset->GetAtlasWidth());
        float ah = static_cast<float>(tileset->GetAtlasHeight());
        float availW = TimeGUI::GetContentRegionAvail().x;
        float scale = (aw > 0.0f && availW > 40.0f) ? (availW / aw) : 1.0f;
        if (scale > 2.5f)
            scale = 2.5f;
        if (scale < 0.5f)
            scale = 0.5f;

        TEVector2 canvasSize(aw * scale, ah * scale);
        TEVector2 origin = TimeGUI::GetCursorScreenPos();
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

        uintptr_t atlasTexID = m_CachedAtlasTexture ? static_cast<uintptr_t>(m_CachedAtlasTexture->GetRendererID()) : 0;
        if (atlasTexID != 0)
        {
            dl.AddImage(reinterpret_cast<void *>(atlasTexID), origin,
                        TEVector2(origin.x + canvasSize.x, origin.y + canvasSize.y));
        }
        else
        {
            dl.AddRectFilled(origin, TEVector2(origin.x + canvasSize.x, origin.y + canvasSize.y),
                             TIMEGUI_COL32(25, 28, 34, 255));
        }

        // Reserve layout space & capture clicks
        TimeGUI::InvisibleButton("##AtlasCanvasBtn", canvasSize);
        bool clicked = TimeGUI::IsItemClicked(0);
        TEVector2 mousePos = TimeGUI::GetMousePos();

        for (size_t i = 0; i < tiles.Num(); ++i)
        {
            const auto &t = tiles[i];
            TEVector2 pMin(origin.x + t.UVRect.x * canvasSize.x, origin.y + t.UVRect.y * canvasSize.y);
            TEVector2 pMax(origin.x + t.UVRect.z * canvasSize.x, origin.y + t.UVRect.w * canvasSize.y);

            // Live animated tile overlay
            if (atlasTexID != 0 && tileset->FindAnimatedTile(t.TileID))
            {
                TEVector4 liveUV = GetLiveTileUV(tileset, t);
                dl.AddImage(reinterpret_cast<void *>(atlasTexID), pMin, pMax, TEVector2(liveUV.x, liveUV.y),
                            TEVector2(liveUV.z, liveUV.w));
                dl.AddRect(pMin, pMax, TIMEGUI_COL32(90, 200, 255, 200), 0.0f, 0, 1.5f);
            }
            else
            {
                dl.AddRect(pMin, pMax, TIMEGUI_COL32(255, 255, 255, 45), 0.0f, 0, 1.0f);
            }

            bool isSelected = (m_SelectedTileIndex == static_cast<int>(i));
            bool isMulti = false;
            for (size_t m = 0; m < m_MultiSelectedTileIndices.Num(); ++m)
            {
                if (m_MultiSelectedTileIndices[m] == static_cast<int>(i))
                {
                    isMulti = true;
                    break;
                }
            }

            if (isSelected || isMulti)
            {
                dl.AddRect(pMin, pMax, isSelected ? TIMEGUI_COL32(80, 255, 140, 255) : TIMEGUI_COL32(255, 200, 70, 255),
                           0.0f, 0, 2.5f);
            }

            if (clicked && mousePos.x >= pMin.x && mousePos.x <= pMax.x && mousePos.y >= pMin.y && mousePos.y <= pMax.y)
            {
                int idx = static_cast<int>(i);
                if (TimeGUI::GetIO().KeyShift)
                {
                    m_MultiSelectedTileIndices.Add(idx);
                }
                else
                {
                    m_MultiSelectedTileIndices.Clear();
                    m_MultiSelectedTileIndices.Add(idx);
                }
                m_SelectedTileIndex = idx;
            }
        }

        // Draw unloaded/missing texture status banner ABOVE grid lines so lines never cut through text
        if (atlasTexID == 0)
        {
            const char *msg = (tileset->GetTextureAtlasHandle() != 0) ? "Assigned texture unloaded (GPU ID: 0)"
                                                                      : "No atlas texture assigned";
            TEVector2 textSz = TimeGUI::CalcTextSize(msg);
            float padX = 10.0f;
            float padY = 6.0f;
            float bannerX = origin.x + Max(6.0f, (canvasSize.x - (textSz.x + padX * 2.0f)) * 0.5f);
            float bannerY = origin.y + Max(6.0f, (canvasSize.y - (textSz.y + padY * 2.0f)) * 0.5f);
            dl.AddRectFilled(TEVector2(bannerX, bannerY),
                             TEVector2(bannerX + textSz.x + padX * 2.0f, bannerY + textSz.y + padY * 2.0f),
                             TIMEGUI_COL32(18, 20, 28, 235), 4.0f);
            dl.AddRect(TEVector2(bannerX, bannerY),
                       TEVector2(bannerX + textSz.x + padX * 2.0f, bannerY + textSz.y + padY * 2.0f),
                       TIMEGUI_COL32(200, 95, 80, 180), 4.0f, 0, 1.0f);
            dl.AddText(TEVector2(bannerX + padX, bannerY + padY), TIMEGUI_COL32(235, 130, 110, 255), msg);
        }
    }
    TimeGUI::EndChild();
}

void TileSetAssetEditor::DrawSelectMode(TileSetAsset *tileset, const TEString &assetPath)
{
    auto &tiles = tileset->GetTilesMutable();
    if (m_SelectedTileIndex < 0 || m_SelectedTileIndex >= static_cast<int>(tiles.Num()))
    {
        TimeGUI::TextDisabled("Click a tile on the atlas to inspect it.");
        return;
    }

    auto &tile = tiles[static_cast<size_t>(m_SelectedTileIndex)];

    // Live Zoomed Preview
    DrawTileThumbnail(tileset, tile.TileID, TEVector2(96.0f, 96.0f));
    TimeGUI::SameLine();
    TimeGUI::BeginGroup();
    TimeGUI::TextColored(TEColor(0.35f, 0.90f, 0.55f, 1.0f), "Tile #%d", tile.TileID);
    TimeGUI::Text("Tag: %s", tile.Tag.c_str());
    TimeGUI::Text("Collidable: %s", tile.IsCollidable ? "Yes" : "No");
    const char *colName =
        tile.CollisionType == TileCollisionType::None
            ? "None"
            : (tile.CollisionType == TileCollisionType::CustomPolygon ? "Custom Polygon" : "Full Box");
    TimeGUI::Text("Shape: %s", colName);
    if (tileset->FindAnimatedTile(tile.TileID))
        TimeGUI::TextColored(TEColor(0.4f, 0.8f, 1.0f, 1.0f), "Animated (Live)");
    TimeGUI::EndGroup();

    TimeGUI::Spacing();
    if (EditorUtils::PrimaryButton("Edit Tile...", TEVector2(130.0f, 28.0f)))
    {
        m_OpenTileEditModal = true;
    }
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Register as Prop", "UI/AddIcon", TEVector2(165.0f, 28.0f)))
    {
        auto &props = tileset->GetPropsMutable();
        TilePropEntry newProp;
        newProp.PropID = static_cast<int>(props.Num());
        newProp.Name = "Prop_" + TEString::FromInt(newProp.PropID);

        if (m_MultiSelectedTileIndices.Num() > 1)
        {
            int minX = 999999;
            int minY = 999999;
            int tw = tileset->GetTileWidth();
            int th = tileset->GetTileHeight();
            int aw = tileset->GetAtlasWidth();
            int ah = tileset->GetAtlasHeight();

            for (size_t m = 0; m < m_MultiSelectedTileIndices.Num(); ++m)
            {
                int idx = m_MultiSelectedTileIndices[m];
                if (idx >= 0 && idx < static_cast<int>(tiles.Num()))
                {
                    int gx = static_cast<int>((tiles[static_cast<size_t>(idx)].UVRect.x * aw) / (tw > 0 ? tw : 1));
                    int gy = static_cast<int>((tiles[static_cast<size_t>(idx)].UVRect.y * ah) / (th > 0 ? th : 1));
                    if (gx < minX)
                        minX = gx;
                    if (gy < minY)
                        minY = gy;
                }
            }
            for (size_t m = 0; m < m_MultiSelectedTileIndices.Num(); ++m)
            {
                int idx = m_MultiSelectedTileIndices[m];
                if (idx >= 0 && idx < static_cast<int>(tiles.Num()))
                {
                    int gx = static_cast<int>((tiles[static_cast<size_t>(idx)].UVRect.x * aw) / (tw > 0 ? tw : 1));
                    int gy = static_cast<int>((tiles[static_cast<size_t>(idx)].UVRect.y * ah) / (th > 0 ? th : 1));
                    TilePropCell cell;
                    cell.OffsetX = gx - minX;
                    cell.OffsetY = gy - minY;
                    cell.TileID = tiles[static_cast<size_t>(idx)].TileID;
                    newProp.Cells.Add(cell);
                }
            }
        }
        else
        {
            TilePropCell cell;
            cell.OffsetX = 0;
            cell.OffsetY = 0;
            cell.TileID = tile.TileID;
            newProp.Cells.Add(cell);
        }

        props.Add(newProp);
        m_SelectedPropIndex = static_cast<int>(props.Num()) - 1;
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    if (m_MultiSelectedTileIndices.Num() > 1)
    {
        TimeGUI::TextDisabled("%zu tiles selected (will register as a multi-tile prop).",
                              m_MultiSelectedTileIndices.Num());
    }
}

void TileSetAssetEditor::DrawTileEditModal(TileSetAsset *tileset, const TEString &assetPath)
{
    if (m_OpenTileEditModal)
    {
        TimeGUI::OpenPopup("Edit Tile Properties");
        m_OpenTileEditModal = false;
    }

    if (!TimeGUI::BeginPopupModal("Edit Tile Properties", nullptr, TimeGUIWindowFlags_AlwaysAutoResize))
        return;

    auto &tiles = tileset->GetTilesMutable();
    if (m_SelectedTileIndex < 0 || m_SelectedTileIndex >= static_cast<int>(tiles.Num()))
    {
        TimeGUI::CloseCurrentPopup();
        TimeGUI::EndPopup();
        return;
    }

    auto &tile = tiles[static_cast<size_t>(m_SelectedTileIndex)];

    if (TimeGUI::InputText("Tag", tile.Tag))
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);

    if (TimeGUI::Checkbox("Is Collidable", &tile.IsCollidable))
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);

    // Collision Shape Mode & Presets
    int colMode = static_cast<int>(tile.CollisionType);
    const char *modes[] = {"None", "Full Box", "Custom Polygon"};
    if (TimeGUI::Combo("Collision Shape", &colMode, modes, 3))
    {
        tile.CollisionType = static_cast<TileCollisionType>(colMode);
        if (tile.CollisionType == TileCollisionType::CustomPolygon && tile.CollisionPolygon.Num() < 3)
        {
            tile.CollisionPolygon = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
        }
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    if (!tile.IsCollidable && tile.CollisionType != TileCollisionType::None)
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.72f, 0.25f, 1.0f),
                             "Warning: 'Is Collidable' is OFF — shape is inactive at runtime.");
    }

    // Zoomed Live Preview + Interactive Collision Polygon Canvas
    TEVector2 previewSize(160.0f, 160.0f);
    TEVector2 pMin = TimeGUI::GetCursorScreenPos();
    TEVector2 pMax(pMin.x + previewSize.x, pMin.y + previewSize.y);
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    uintptr_t modalTexID = m_CachedAtlasTexture ? static_cast<uintptr_t>(m_CachedAtlasTexture->GetRendererID()) : 0;
    if (modalTexID != 0)
    {
        TEVector4 uv = GetLiveTileUV(tileset, tile);
        dl.AddImage(reinterpret_cast<void *>(modalTexID), pMin, pMax, TEVector2(uv.x, uv.y), TEVector2(uv.z, uv.w));
    }
    else
    {
        dl.AddRectFilled(pMin, pMax, TIMEGUI_COL32(30, 34, 40, 255));
        dl.AddText(TEVector2(pMin.x + 10.0f, pMin.y + 72.0f), TIMEGUI_COL32(210, 130, 110, 255), "No Atlas Texture");
    }

    TimeGUI::InvisibleButton("##TilePolyCanvas", previewSize);
    bool hovered = TimeGUI::IsItemHovered();
    TEVector2 mPos = TimeGUI::GetMousePos();

    if (tile.IsCollidable && tile.CollisionType == TileCollisionType::FullRect)
    {
        dl.AddRect(pMin, pMax, TIMEGUI_COL32(80, 255, 120, 220), 0.0f, 0, 2.0f);
    }
    else if (tile.IsCollidable && tile.CollisionType == TileCollisionType::CustomPolygon)
    {
        auto &poly = tile.CollisionPolygon;
        for (size_t i = 0; i < poly.Num(); ++i)
        {
            TEVector2 a(pMin.x + poly[i].x * previewSize.x, pMin.y + poly[i].y * previewSize.y);
            TEVector2 b(pMin.x + poly[(i + 1) % poly.Num()].x * previewSize.x,
                        pMin.y + poly[(i + 1) % poly.Num()].y * previewSize.y);
            dl.AddLine(a, b, TIMEGUI_COL32(255, 90, 90, 240), 2.0f);
        }
        for (size_t i = 0; i < poly.Num(); ++i)
        {
            TEVector2 pt(pMin.x + poly[i].x * previewSize.x, pMin.y + poly[i].y * previewSize.y);
            dl.AddCircleFilled(pt, 5.0f, TIMEGUI_COL32(255, 220, 80, 255));

            if (hovered && TimeGUI::IsMouseClicked(0))
            {
                float dx = mPos.x - pt.x;
                float dy = mPos.y - pt.y;
                if (dx * dx + dy * dy <= 64.0f)
                    m_DraggingVertexIndex = static_cast<int>(i);
            }
            if (hovered && TimeGUI::IsMouseClicked(1) && poly.Num() > 3)
            {
                float dx = mPos.x - pt.x;
                float dy = mPos.y - pt.y;
                if (dx * dx + dy * dy <= 64.0f)
                {
                    poly.RemoveAt(i);
                    AssetEditorRegistry::MarkAssetDirty(assetPath, true);
                    break;
                }
            }
        }

        if (hovered && TimeGUI::IsMouseClicked(0) && m_DraggingVertexIndex == -1)
        {
            float nx = (mPos.x - pMin.x) / previewSize.x;
            float ny = (mPos.y - pMin.y) / previewSize.y;
            if (nx >= 0.0f && nx <= 1.0f && ny >= 0.0f && ny <= 1.0f)
            {
                poly.Add(TEVector2(nx, ny));
                m_DraggingVertexIndex = static_cast<int>(poly.Num()) - 1;
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        }
        if (m_DraggingVertexIndex >= 0 && m_DraggingVertexIndex < static_cast<int>(poly.Num()))
        {
            if (TimeGUI::IsMouseDown(0))
            {
                float nx = (mPos.x - pMin.x) / previewSize.x;
                float ny = (mPos.y - pMin.y) / previewSize.y;
                poly[static_cast<size_t>(m_DraggingVertexIndex)].x = nx < 0.0f ? 0.0f : (nx > 1.0f ? 1.0f : nx);
                poly[static_cast<size_t>(m_DraggingVertexIndex)].y = ny < 0.0f ? 0.0f : (ny > 1.0f ? 1.0f : ny);
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
            else
            {
                m_DraggingVertexIndex = -1;
            }
        }
    }

    if (tile.IsCollidable && tile.CollisionType == TileCollisionType::CustomPolygon)
    {
        TimeGUI::SameLine();
        TimeGUI::BeginGroup();
        TimeGUI::TextDisabled("Presets:");
        if (TimeGUI::Button("Full Box", TEVector2(90.0f, 22.0f)))
        {
            tile.CollisionPolygon = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        if (TimeGUI::Button("Half Top", TEVector2(90.0f, 22.0f)))
        {
            tile.CollisionPolygon = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.5f}, {0.0f, 0.5f}};
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        if (TimeGUI::Button("Slope L", TEVector2(90.0f, 22.0f)))
        {
            tile.CollisionPolygon = {{0.0f, 1.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}};
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        if (TimeGUI::Button("Slope R", TEVector2(90.0f, 22.0f)))
        {
            tile.CollisionPolygon = {{0.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        TimeGUI::TextDisabled("L-Click: Add/Drag\nR-Click: Remove");
        TimeGUI::EndGroup();
    }

    TimeGUI::Separator();

    // Optional Per-Tile Animation Toggle (hidden unless enabled)
    auto &anims = tileset->GetAnimatedTilesMutable();
    bool isAnimated = (anims.Find(tile.TileID) != nullptr);
    if (TimeGUI::Checkbox("Animated Tile (water, lava, torch)", &isAnimated))
    {
        if (isAnimated)
        {
            AnimatedTileEntry entry;
            entry.MasterTileID = tile.TileID;
            entry.FrameRate = 8.0f;
            entry.FrameTileIDs.Add(tile.TileID);
            anims[tile.TileID] = entry;
        }
        else
        {
            anims.Remove(tile.TileID);
        }
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    if (auto *anim = anims.Find(tile.TileID))
    {
        int minTileID = 0;
        int maxTileID = 0;
        if (!tiles.IsEmpty())
        {
            minTileID = tiles[0].TileID;
            maxTileID = tiles[0].TileID;
            for (size_t ti = 1; ti < tiles.Num(); ++ti)
            {
                if (tiles[ti].TileID < minTileID)
                    minTileID = tiles[ti].TileID;
                if (tiles[ti].TileID > maxTileID)
                    maxTileID = tiles[ti].TileID;
            }
        }

        if (TimeGUI::DragFloat("FPS", &anim->FrameRate, 0.25f, 1.0f, 60.0f))
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);

        for (size_t f = 0; f < anim->FrameTileIDs.Num(); ++f)
        {
            TimeGUI::PushID(static_cast<int>(f));
            DrawTileThumbnail(tileset, anim->FrameTileIDs[f], TEVector2(28.0f, 28.0f));
            TimeGUI::SameLine();
            TimeGUI::PushItemWidth(80.0f);
            if (TimeGUI::InputInt("Tile ID", &anim->FrameTileIDs[f]))
            {
                anim->FrameTileIDs[f] = Clamp(anim->FrameTileIDs[f], minTileID, maxTileID);
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
            TimeGUI::PopItemWidth();
            TimeGUI::PopID();
        }
        if (EditorUtils::SuccessIconButton("Add Frame", "UI/AddIcon", TEVector2(115.0f, 22.0f)))
        {
            anim->FrameTileIDs.Add(tile.TileID);
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
    }

    TimeGUI::Separator();
    if (EditorUtils::SuccessButton("Done", TEVector2(120.0f, 26.0f)))
    {
        TimeGUI::CloseCurrentPopup();
    }
    TimeGUI::EndPopup();
}

void TileSetAssetEditor::DrawPropsMode(TileSetAsset *tileset, const TEString &assetPath)
{
    auto &props = tileset->GetPropsMutable();
    TimeGUI::Text("Registered Props: %zu", props.Num());
    TimeGUI::TextDisabled("Select 1 or Shift+Click multiple tiles on the atlas, then click '+ Register as Prop'.");
    TimeGUI::Separator();

    for (size_t i = 0; i < props.Num(); ++i)
    {
        auto &prop = props[i];
        TimeGUI::PushID(static_cast<int>(i));

        // Composite Multi-Tile Live Preview
        int maxX = 0;
        int maxY = 0;
        for (size_t c = 0; c < prop.Cells.Num(); ++c)
        {
            if (prop.Cells[c].OffsetX > maxX)
                maxX = prop.Cells[c].OffsetX;
            if (prop.Cells[c].OffsetY > maxY)
                maxY = prop.Cells[c].OffsetY;
        }

        float cellPx = 28.0f;
        TEVector2 boxSize((maxX + 1) * cellPx, (maxY + 1) * cellPx);
        TEVector2 boxOrigin = TimeGUI::GetCursorScreenPos();
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

        uintptr_t propTexID = m_CachedAtlasTexture ? static_cast<uintptr_t>(m_CachedAtlasTexture->GetRendererID()) : 0;
        for (size_t c = 0; c < prop.Cells.Num(); ++c)
        {
            const auto *t = tileset->FindTile(prop.Cells[c].TileID);
            TEVector2 cMin(boxOrigin.x + prop.Cells[c].OffsetX * cellPx, boxOrigin.y + prop.Cells[c].OffsetY * cellPx);
            TEVector2 cMax(cMin.x + cellPx, cMin.y + cellPx);
            if (propTexID != 0 && t)
            {
                TEVector4 uv = GetLiveTileUV(tileset, *t);
                dl.AddImage(reinterpret_cast<void *>(propTexID), cMin, cMax, TEVector2(uv.x, uv.y),
                            TEVector2(uv.z, uv.w));
            }
            else
            {
                dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(60, 70, 80, 255));
            }
        }
        TimeGUI::Dummy(boxSize);

        TimeGUI::SameLine();
        TimeGUI::BeginGroup();
        if (TimeGUI::InputText("Name", prop.Name))
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        if (TimeGUI::InputText("Category", prop.Category))
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        if (TimeGUI::Checkbox("Blocks Movement", &prop.BlocksMovement))
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        TEVector2 pivot = prop.Pivot;
        if (TimeGUI::DragFloat2("Pivot", &pivot.x, 0.02f, 0.0f, 1.0f))
        {
            prop.Pivot.x = Clamp(pivot.x, 0.0f, 1.0f);
            prop.Pivot.y = Clamp(pivot.y, 0.0f, 1.0f);
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }

        const auto &tiles = tileset->GetTiles();
        if (m_SelectedTileIndex >= 0 && m_SelectedTileIndex < static_cast<int>(tiles.Num()))
        {
            TimeGUI::PushItemWidth(60.0f);
            TimeGUI::InputInt("OffX", &m_NewPropCellOffsetX);
            TimeGUI::SameLine();
            TimeGUI::InputInt("OffY", &m_NewPropCellOffsetY);
            TimeGUI::PopItemWidth();
            TimeGUI::SameLine();
            if (EditorUtils::SuccessIconButton("Add Selected Tile", "UI/AddIcon", TEVector2(155.0f, 22.0f)))
            {
                TilePropCell cell;
                cell.OffsetX = m_NewPropCellOffsetX;
                cell.OffsetY = m_NewPropCellOffsetY;
                cell.TileID = tiles[static_cast<size_t>(m_SelectedTileIndex)].TileID;
                prop.Cells.Add(cell);
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        }

        if (EditorUtils::DangerIconButton("Delete Prop", "UI/DeleteIcon", TEVector2(115.0f, 22.0f)))
        {
            props.RemoveAt(i);
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            TimeGUI::EndGroup();
            TimeGUI::PopID();
            break;
        }
        TimeGUI::EndGroup();
        TimeGUI::Separator();
        TimeGUI::PopID();
    }
}

void TileSetAssetEditor::DrawTerrainsMode(TileSetAsset *tileset, const TEString &assetPath)
{
    TimeGUI::TextDisabled("Used by Tilemap PaintAutotile to auto-connect edges & corners.");
    auto &terrains = tileset->GetTerrainRulesMutable();

    if (EditorUtils::SuccessIconButton("Add Terrain", "UI/AddIcon", TEVector2(135.0f, 24.0f)))
    {
        int newID = 0;
        for (const auto &kv : terrains)
        {
            if (kv.first >= newID)
                newID = kv.first + 1;
        }
        TerrainAutotileRule rule;
        rule.TerrainID = newID;
        rule.TerrainName = "Terrain_" + TEString::FromInt(newID);
        terrains[newID] = rule;
        m_SelectedTerrainID = newID;
        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
    }

    auto *activeRule = terrains.Find(m_SelectedTerrainID);
    if (!activeRule && terrains.Num() > 0)
    {
        m_SelectedTerrainID = terrains.begin()->first;
        activeRule = &terrains.begin()->second;
    }

    if (terrains.Num() > 0)
    {
        TimeGUI::SameLine();
        TEString selName = activeRule ? activeRule->TerrainName : "[Select Terrain]";
        TimeGUI::SetNextItemWidth(160.0f);
        if (TimeGUI::BeginCombo("##TerrainSelector", selName.c_str()))
        {
            for (const auto &kv : terrains)
            {
                bool isSel = (kv.first == m_SelectedTerrainID);
                TEString lbl = kv.second.TerrainName + "##Terrain_" + TEString::FromInt(kv.first);
                if (TimeGUI::Selectable(lbl.c_str(), isSel))
                {
                    m_SelectedTerrainID = kv.first;
                    activeRule = terrains.Find(m_SelectedTerrainID);
                }
            }
            TimeGUI::EndCombo();
        }

        TimeGUI::SameLine();
        if (EditorUtils::DangerIconButton("Delete##DelTerrain", "UI/DeleteIcon", TEVector2(86.0f, 24.0f)) && activeRule)
        {
            int removeID = m_SelectedTerrainID;
            terrains.Remove(removeID);
            m_SelectedTerrainID = terrains.Num() > 0 ? terrains.begin()->first : 0;
            activeRule = terrains.Num() > 0 ? &terrains.begin()->second : nullptr;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
    }

    TimeGUI::Separator();

    if (activeRule)
    {
        if (TimeGUI::InputText("Terrain Name", activeRule->TerrainName))
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);

        TimeGUI::Text("3x3 Neighbor Connection Mask:");
        const char *labels[8] = {"NW", "N ", "NE", "W ", "E ", "SW", "S ", "SE"};
        int idx = 0;
        for (int r = 0; r < 3; ++r)
        {
            for (int c = 0; c < 3; ++c)
            {
                if (c > 0)
                    TimeGUI::SameLine();
                if (r == 1 && c == 1)
                {
                    TimeGUI::BeginDisabled(true);
                    TimeGUI::Button("[*]", TEVector2(36.0f, 24.0f));
                    TimeGUI::EndDisabled();
                }
                else
                {
                    TimeGUI::Checkbox(labels[idx], &m_Neighbors[idx]);
                    ++idx;
                }
            }
        }

        const auto &tiles = tileset->GetTiles();
        if (m_SelectedTileIndex >= 0 && m_SelectedTileIndex < static_cast<int>(tiles.Num()))
        {
            int selTileID = tiles[static_cast<size_t>(m_SelectedTileIndex)].TileID;
            if (EditorUtils::PrimaryButton("Bind to Selected Tile", TEVector2(170.0f, 26.0f)))
            {
                uint8_t mask =
                    TileSetAsset::CalculateWangBitmask(m_Neighbors[1], m_Neighbors[2], m_Neighbors[4], m_Neighbors[7],
                                                       m_Neighbors[6], m_Neighbors[5], m_Neighbors[3], m_Neighbors[0]);
                activeRule->BitmaskToTileMap[mask] = selTileID;
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        }
        else
        {
            TimeGUI::TextDisabled("Select a tile on the atlas to bind.");
        }

        TimeGUI::Separator();
        TimeGUI::Text("Bound Masks (%zu):", activeRule->BitmaskToTileMap.Num());
        if (activeRule->BitmaskToTileMap.Num() == 0)
        {
            TimeGUI::TextDisabled("No masks bound yet.");
        }
        else
        {
            int32 removeMask = -1;
            const char *dirNames[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
            for (const auto &kv : activeRule->BitmaskToTileMap)
            {
                uint8 mask = kv.first;
                int32 tileID = kv.second;
                TimeGUI::PushID(static_cast<int>(mask));
                DrawTileThumbnail(tileset, tileID, TEVector2(24.0f, 24.0f));
                TimeGUI::SameLine();

                TEString dirs;
                for (int b = 0; b < 8; ++b)
                {
                    if ((mask & (1 << b)) != 0)
                    {
                        if (!dirs.IsEmpty())
                            dirs += " ";
                        dirs += dirNames[b];
                    }
                }
                if (dirs.IsEmpty())
                    dirs = "None (isolated)";

                TimeGUI::Text("Mask %u [%s] -> Tile #%d", static_cast<unsigned>(mask), dirs.c_str(), tileID);
                TimeGUI::SameLine();
                if (TimeGUI::Button("X##RemoveMask", TEVector2(24.0f, 22.0f)))
                    removeMask = static_cast<int32>(mask);
                TimeGUI::PopID();
            }
            if (removeMask >= 0)
            {
                activeRule->BitmaskToTileMap.Remove(static_cast<uint8>(removeMask));
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        }
    }
}
