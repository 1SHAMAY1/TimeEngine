#include "PreRequisites.h"
#include "SpriteAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "AssetManager.hpp"
#include "EditorUtils.hpp"
#include "Editor/History/EditorCommandHistory.hpp"
#include "Editor/History/Commands/ChangeAssetTextureCommand.hpp"
#include "Sprite.hpp"
#include "SpriteSerializer.hpp"
#include "Texture.hpp"
#include "TextureSerializer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

void SpriteAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    TERef<Sprite> sprite = world.GetPayloadRef<Sprite>(tab.LoadedAssetHandle);
    if (!sprite)
    {
        sprite = CreateRef<Sprite>();
        SpriteSerializer serializer(sprite);
        serializer.Deserialize(tab.AssetPath);
        world.SetPayloadRef<Sprite>(tab.LoadedAssetHandle, sprite);
    }
    if (!sprite)
        return;

    SpriteTabState &tabState = m_TabStates[tab.AssetPath];

    TimeGUI::Columns(2, "SpriteResizingColumns", true);

    // --- LEFT PANEL: Sprite Parameters & Collider Editor ---
    TimeGUI::BeginChild("SpriteLeftPanel", TEVector2(0.0f, 0.0f), false);

    if (sprite->GetName().empty() || sprite->GetName() == "New Sprite")
    {
        sprite->SetName(tab.AssetPath.GetStem());
    }

    TimeGUI::Text("Sprite Asset Inspector");
    TimeGUI::TextDisabled("Name: %s", sprite->GetName().c_str());
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save Sprite", "UI/SaveIcon", TEVector2(110.0f, 24.0f)))
    {
        SpriteSerializer serializer(sprite);
        serializer.Serialize(tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    TEString curTexPath = sprite->GetTexturePath();
    if (!sprite->GetTexture())
    {
        if (!curTexPath.empty())
        {
            TEString parentRel = (tab.AssetPath.GetParentPath() / curTexPath).LexicallyNormal();
            if (TEFileSystem::Exists(parentRel))
                sprite->SetTexturePath(parentRel);
            else
            {
                TEString fnRel = (tab.AssetPath.GetParentPath() / curTexPath.GetFilename()).LexicallyNormal();
                if (TEFileSystem::Exists(fnRel))
                    sprite->SetTexturePath(fnRel);
            }
        }

        // Auto-resolve matching Texture2D .teasset with the same base name in asset directory
        if (!sprite->GetTexture())
        {
            TEString stem = tab.AssetPath.GetStem();
            TEString parentDir = tab.AssetPath.GetParentPath();
            TEString candidateTex = (parentDir / (stem + ".teasset")).LexicallyNormal();

            if (TEFileSystem::Exists(candidateTex) && AssetRegistry::MatchesAssetType(candidateTex, "Texture2D"))
                sprite->SetTexturePath(candidateTex);
        }
    }

    AssetHandle oldHandle = sprite->GetTextureHandle();
    AssetHandle currentTexHandle = oldHandle;
    TERef<Texture> currentTexRef = sprite->GetTexture();
    bool texDirty = false;
    if (EditorUtils::DrawAssetPicker("Source Texture", currentTexHandle, "Texture2D", &texDirty))
    {
        currentTexRef = (currentTexHandle != 0) ? AssetManager::GetAsset<Texture>(currentTexHandle) : nullptr;
        auto cmd = CreateRef<ChangeAssetTextureCommand<Sprite>>(sprite, oldHandle, currentTexHandle, tab.AssetPath);
        EditorCommandHistory::Get().ExecuteCommand(cmd);
        sprite->SetTextureHandle(currentTexHandle);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Spacing();
    if (EditorUtils::PrimaryIconButton("Reimport Texture", "UI/ImportIcon", TEVector2(150.0f, 24.0f)))
    {
        TEString tPath = sprite->GetTexturePath();
        if (!tPath.empty())
        {
            AssetManager::ReimportAsset(tPath);
            sprite->SetTexturePath(tPath);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    TimeGUI::Separator();
    TimeGUI::Text("UV Bounds");

    float u0, v0, u1, v1;
    sprite->GetUVs(u0, v0, u1, v1);
    bool uvChanged = false;
    if (TimeGUI::SliderFloat("U0 (Left)", &u0, 0.0f, 1.0f, "%.3f"))
        uvChanged = true;
    if (TimeGUI::SliderFloat("V0 (Top)", &v0, 0.0f, 1.0f, "%.3f"))
        uvChanged = true;
    if (TimeGUI::SliderFloat("U1 (Right)", &u1, 0.0f, 1.0f, "%.3f"))
        uvChanged = true;
    if (TimeGUI::SliderFloat("V1 (Bottom)", &v1, 0.0f, 1.0f, "%.3f"))
        uvChanged = true;

    if (uvChanged)
    {
        sprite->SetUVs(u0, v0, u1, v1);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    if (EditorUtils::WarningIconButton("Reset Full Image UVs (0..1)", "Playback/RestartIcon"))
    {
        sprite->SetUVs(0.0f, 0.0f, 1.0f, 1.0f);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Pivot Anchor Point");

    float px, py;
    sprite->GetPivot(px, py);
    bool pivotChanged = false;
    if (TimeGUI::SliderFloat("Pivot X", &px, 0.0f, 1.0f, "%.2f"))
        pivotChanged = true;
    if (TimeGUI::SliderFloat("Pivot Y", &py, 0.0f, 1.0f, "%.2f"))
        pivotChanged = true;

    if (pivotChanged)
    {
        sprite->SetPivot(px, py);
        tabState.ViewMode = 1;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Text("Pivot Presets:");
    if (TimeGUI::Button("Center (0.5, 0.5)"))
    {
        sprite->SetPivot(0.5f, 0.5f);
        tabState.ViewMode = 1;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Bottom-Center (0.5, 0.0)"))
    {
        sprite->SetPivot(0.5f, 0.0f);
        tabState.ViewMode = 1;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (TimeGUI::Button("Top-Left (0.0, 1.0)"))
    {
        sprite->SetPivot(0.0f, 1.0f);
        tabState.ViewMode = 1;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Pixels Per Unit (PPU)");
    float ppu = sprite->GetPixelsPerUnit();
    if (TimeGUI::SliderFloat("PPU", &ppu, 1.0f, 256.0f, "%.0f PPU"))
    {
        sprite->SetPixelsPerUnit(ppu);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Separator();
    TimeGUI::Text("2D Physics Polygon Collider");
    if (EditorUtils::PrimaryButton("Auto Box Contour"))
    {
        sprite->GenerateAutoContourCollider(0.1f);
        tabState.ViewMode = 2;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::SameLine();
    if (EditorUtils::DangerIconButton("Clear Points", "UI/DeleteIcon"))
    {
        sprite->GetCustomColliderPoints().Clear();
        tabState.DraggedVertexIdx = -1;
        tabState.ViewMode = 2;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    if (EditorUtils::SuccessIconButton("Add Vertex Point", "UI/AddIcon"))
    {
        sprite->GetCustomColliderPoints().Add({0.0f, 0.0f});
        tabState.ViewMode = 2;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    auto &pts = sprite->GetCustomColliderPoints();
    for (size_t ptIdx = 0; ptIdx < pts.Num(); ++ptIdx)
    {
        TimeGUI::PushID((int)ptIdx);
        bool ptChanged = false;
        TEString labelX = "Pt #" + TEString::FromInt64(static_cast<int64_t>(ptIdx)) + " X";
        TEString labelY = "Pt #" + TEString::FromInt64(static_cast<int64_t>(ptIdx)) + " Y";
        if (TimeGUI::SliderFloat(labelX.c_str(), &pts[ptIdx].x, -1.0f, 1.0f, "%.2f"))
            ptChanged = true;
        if (TimeGUI::SliderFloat(labelY.c_str(), &pts[ptIdx].y, -1.0f, 1.0f, "%.2f"))
            ptChanged = true;
        if (ptChanged)
        {
            tabState.ViewMode = 2;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::PopID();
    }

    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    // --- RIGHT PANEL: Interactive Viewport Canvas ---
    TimeGUI::BeginChild("SpriteRightPanel", TEVector2(0.0f, 0.0f), false);

    if (TimeGUI::RadioButton("Preview", tabState.ViewMode == 0))
        tabState.ViewMode = 0;
    TimeGUI::SameLine();
    if (TimeGUI::RadioButton("Pivot Tool", tabState.ViewMode == 1))
        tabState.ViewMode = 1;
    TimeGUI::SameLine();
    if (TimeGUI::RadioButton("Collider Editor", tabState.ViewMode == 2))
        tabState.ViewMode = 2;

    float zoomPercent = tabState.Zoom * 100.0f;
    TimeGUI::SetNextItemWidth(Max(180.0f, TimeGUI::GetContentRegionAvail().x * 0.65f));
    if (TimeGUI::SliderFloat("Zoom", &zoomPercent, 20.0f, 500.0f, "%.0f%%"))
        tabState.Zoom = zoomPercent / 100.0f;

    TimeGUI::Separator();

    auto tex = sprite->GetTexture();
    if (tex)
    {
        float fullW = Max(32.0f, (float)tex->GetWidth() * tabState.Zoom);
        float fullH = Max(32.0f, (float)tex->GetHeight() * tabState.Zoom);

        float su0, sv0, su1, sv1;
        sprite->GetUVs(su0, sv0, su1, sv1);

        TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();
        auto drawList = TimeGUI::GetWindowDrawList();

        // Draw Studio-grade Checkerboard Backdrop
        float tileSize = 16.0f;
        uint32_t colDark = TIMEGUI_COL32(28, 30, 36, 255);
        uint32_t colLight = TIMEGUI_COL32(44, 48, 56, 255);
        drawList.AddRectFilled(canvasPos, TEVector2(canvasPos.x + fullW, canvasPos.y + fullH), colDark);

        for (float y = 0; y < fullH; y += tileSize)
        {
            for (float x = 0; x < fullW; x += tileSize)
            {
                int ix = (int)(x / tileSize);
                int iy = (int)(y / tileSize);
                if ((ix + iy) % 2 == 0)
                {
                    float bx1 = canvasPos.x + x;
                    float by1 = canvasPos.y + y;
                    float bx2 = (bx1 + tileSize > canvasPos.x + fullW) ? canvasPos.x + fullW : bx1 + tileSize;
                    float by2 = (by1 + tileSize > canvasPos.y + fullH) ? canvasPos.y + fullH : by1 + tileSize;
                    drawList.AddRectFilled(TEVector2(bx1, by1), TEVector2(bx2, by2), colLight);
                }
            }
        }

        // Draw cropped sprite image (only if GPU handle is valid)
        uintptr_t rendererID = (uintptr_t)tex->GetRendererID();
        if (rendererID != 0)
        {
            drawList.AddImage((void *)rendererID, canvasPos, TEVector2(canvasPos.x + fullW, canvasPos.y + fullH),
                              TEVector2(su0, sv0), TEVector2(su1, sv1));
        }
        else
        {
            TEVector2 textPos = TEVector2(canvasPos.x + 12.0f, canvasPos.y + (fullH * 0.5f) - 8.0f);
            drawList.AddText(textPos, TIMEGUI_COL32(230, 80, 80, 255), "Texture GPU Handle Unloaded (ID: 0)");
        }

        drawList.AddRect(canvasPos, TEVector2(canvasPos.x + fullW, canvasPos.y + fullH),
                         TIMEGUI_COL32(75, 120, 200, 220), 0.0f, 0, 1.5f);

        // Capture pointer interaction over canvas so dragging pivot/vertices never drags the parent window
        TimeGUI::InvisibleButton("##SpriteCanvasHit", TEVector2(fullW, fullH));
        bool isCanvasHovered = TimeGUI::IsItemHovered();
        bool isCanvasActive = TimeGUI::IsItemActive();
        bool isMouseDown = TimeGUI::IsMouseDown(0);
        TEVector2 mousePos = TimeGUI::GetMousePos();

        // Mode 1: Pivot Tool (Draw yellow crosshair + Direct Canvas Dragging)
        if (tabState.ViewMode == 1)
        {
            float spx, spy;
            sprite->GetPivot(spx, spy);

            // Direct Mouse Dragging for Pivot
            if ((isCanvasActive || (isCanvasHovered && isMouseDown)) && isMouseDown)
            {
                float newPx = (mousePos.x - canvasPos.x) / fullW;
                float newPy = 1.0f - ((mousePos.y - canvasPos.y) / fullH);
                newPx = (newPx < 0.0f) ? 0.0f : ((newPx > 1.0f) ? 1.0f : newPx);
                newPy = (newPy < 0.0f) ? 0.0f : ((newPy > 1.0f) ? 1.0f : newPy);

                sprite->SetPivot(newPx, newPy);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                spx = newPx;
                spy = newPy;
            }

            float pivotScreenX = canvasPos.x + spx * fullW;
            float pivotScreenY = canvasPos.y + (1.0f - spy) * fullH; // top-down Y

            drawList.AddLine(TEVector2(pivotScreenX - 15.0f, pivotScreenY),
                             TEVector2(pivotScreenX + 15.0f, pivotScreenY), TIMEGUI_COL32(255, 230, 0, 255), 2.5f);
            drawList.AddLine(TEVector2(pivotScreenX, pivotScreenY - 15.0f),
                             TEVector2(pivotScreenX, pivotScreenY + 15.0f), TIMEGUI_COL32(255, 230, 0, 255), 2.5f);
            drawList.AddCircleFilled(TEVector2(pivotScreenX, pivotScreenY), 6.0f, TIMEGUI_COL32(255, 230, 0, 255));
            drawList.AddCircle(TEVector2(pivotScreenX, pivotScreenY), 12.0f, TIMEGUI_COL32(255, 230, 0, 255), 0, 1.5f);
        }
        // Mode 2: Physics Polygon Collider Editor (Draw red wireframe + Direct Dragging Vertices)
        else if (tabState.ViewMode == 2)
        {
            auto &cPoints = sprite->GetCustomColliderPoints();

            if (!isMouseDown)
            {
                tabState.DraggedVertexIdx = -1;
            }

            // Check dragging or selecting vertex
            if ((isCanvasActive || isCanvasHovered) && isMouseDown && tabState.DraggedVertexIdx == -1)
            {
                for (size_t i = 0; i < cPoints.Num(); ++i)
                {
                    float vx = canvasPos.x + (cPoints[i].x + 0.5f) * fullW;
                    float vy = canvasPos.y + (0.5f - cPoints[i].y) * fullH;
                    float distSq = (mousePos.x - vx) * (mousePos.x - vx) + (mousePos.y - vy) * (mousePos.y - vy);
                    if (distSq <= 144.0f) // 12px radius handle
                    {
                        tabState.DraggedVertexIdx = (int)i;
                        break;
                    }
                }
            }

            // Perform Dragging
            if (tabState.DraggedVertexIdx >= 0 && tabState.DraggedVertexIdx < (int)cPoints.Num() && isMouseDown)
            {
                float newX = Clamp((mousePos.x - canvasPos.x) / fullW - 0.5f, -1.0f, 1.0f);
                float newY = Clamp(0.5f - ((mousePos.y - canvasPos.y) / fullH), -1.0f, 1.0f);
                cPoints[tabState.DraggedVertexIdx] = {newX, newY};
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }

            // Render wireframe (>= 2 points) and vertex handles (>= 1 point so 1st added vertex shows immediately)
            if (cPoints.Num() >= 1)
            {
                if (cPoints.Num() >= 2)
                {
                    for (size_t i = 0; i < cPoints.Num(); ++i)
                    {
                        size_t nextIdx = (i + 1) % cPoints.Num();
                        TEVector2 p1 = cPoints[i];
                        TEVector2 p2 = cPoints[nextIdx];

                        float x1 = canvasPos.x + (p1.x + 0.5f) * fullW;
                        float y1 = canvasPos.y + (0.5f - p1.y) * fullH;
                        float x2 = canvasPos.x + (p2.x + 0.5f) * fullW;
                        float y2 = canvasPos.y + (0.5f - p2.y) * fullH;

                        drawList.AddLine(TEVector2(x1, y1), TEVector2(x2, y2), TIMEGUI_COL32(255, 60, 60, 255), 2.5f);
                    }
                }
                for (size_t i = 0; i < cPoints.Num(); ++i)
                {
                    float x1 = canvasPos.x + (cPoints[i].x + 0.5f) * fullW;
                    float y1 = canvasPos.y + (0.5f - cPoints[i].y) * fullH;
                    uint32_t handleColor = (tabState.DraggedVertexIdx == (int)i) ? TIMEGUI_COL32(255, 255, 0, 255)
                                                                                 : TIMEGUI_COL32(255, 60, 60, 255);
                    drawList.AddCircleFilled(TEVector2(x1, y1), 6.0f, handleColor);
                    drawList.AddCircle(TEVector2(x1, y1), 10.0f, handleColor, 0, 1.5f);
                }
            }
        }
    }
    else
    {
        TimeGUI::TextDisabled("No source texture assigned. Assign a texture in the left panel.");
    }

    TimeGUI::EndChild();
    TimeGUI::Columns(1);
}

void SpriteAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/SpriteIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float h = max.y - min.y;
    float pad = w * 0.12f;

    // Background Card
    dl.AddRectFilled(min, max, TIMEGUI_COL32(235, 145, 30, 230), 4.0f);
    // Inner Sprite Frame
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(35, 35, 42, 255), 2.0f);
    // Stylized Playful Sprite Diamond
    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;
    float r = (iMax.x - iMin.x) * 0.35f;
    dl.AddQuadFilled(TEVector2(cx, cy - r), TEVector2(cx + r, cy), TEVector2(cx, cy + r), TEVector2(cx - r, cy),
                     TIMEGUI_COL32(255, 205, 80, 255));
    */
}

TE_REGISTER_ASSET_EDITOR(SpriteAssetEditor);
