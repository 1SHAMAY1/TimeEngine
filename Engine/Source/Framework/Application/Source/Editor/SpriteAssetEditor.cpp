#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Sprite.hpp"
#include "SpriteSerializer.hpp"
#include "Texture.hpp"
#include "TextureSerializer.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

struct SpriteTabState
{
    float Zoom = 1.0f;
    int ViewMode = 0; // 0 = Preview, 1 = Pivot Tool, 2 = Collider Editor
    int DraggedVertexIdx = -1;
};

static TEMap<TEString, SpriteTabState> &GetSpriteTabStates()
{
    static TEMap<TEString, SpriteTabState> s_States;
    return s_States;
}

static void DrawSpriteEditor(AssetEditorTabComponent &tab)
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

    SpriteTabState &tabState = GetSpriteTabStates()[tab.AssetPath];

    TimeGUI::BeginRow(10.0f);

    // --- LEFT PANEL: Sprite Parameters & Collider Editor ---
    TimeGUI::BeginPanel("SpriteLeftPanel", TEVector2(340.0f, 0.0f), false);

    if (sprite->GetName().empty() || sprite->GetName() == "New Sprite")
    {
        sprite->SetName(tab.AssetPath.GetStem());
    }

    EditorUtils::SectionHeader("Sprite Asset Inspector",
                               "Manage sprite identity, source texture binding, and asset persistence.");
    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextMuted("Name: " + sprite->GetName());
    if (EditorUtils::SuccessIconButton("Save Sprite", "UI/SaveIcon", TEVector2(110.0f, 24.0f)))
    {
        SpriteSerializer serializer(sprite);
        serializer.Serialize(tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();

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
        EditorWorld::GetUndoHistory().PushAndExecute(
            EditorUndoActions::MakeChangeAssetTexture(sprite, oldHandle, currentTexHandle, tab.AssetPath));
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

    EditorUtils::SectionHeader("UV Bounds",
                               "Normalized source texture coordinates defining the cropped sprite region.");

    float u0, v0, u1, v1;
    sprite->GetUVs(u0, v0, u1, v1);
    const float oldU0 = u0, oldV0 = v0, oldU1 = u1, oldV1 = v1;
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
        EditorUndoEntry entry;
        entry.Label = "Edit Sprite UVs: " + sprite->GetName();
        entry.MergeKey = EditorUndoActions::MixKey(0x5350525556303031ull, reinterpret_cast<uintptr_t>(sprite.get()));
        TEString path = tab.AssetPath;
        entry.DoFn = [sprite, u0, v0, u1, v1, path]()
        {
            sprite->SetUVs(u0, v0, u1, v1);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        entry.UndoFn = [sprite, oldU0, oldV0, oldU1, oldV1, path]()
        {
            sprite->SetUVs(oldU0, oldV0, oldU1, oldV1);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
    }

    if (EditorUtils::WarningIconButton("Reset Full Image UVs (0..1)", "Playback/RestartIcon"))
    {
        EditorUndoEntry entry;
        entry.Label = "Reset Sprite UVs: " + sprite->GetName();
        TEString path = tab.AssetPath;
        entry.DoFn = [sprite, path]()
        {
            sprite->SetUVs(0.0f, 0.0f, 1.0f, 1.0f);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        entry.UndoFn = [sprite, oldU0, oldV0, oldU1, oldV1, path]()
        {
            sprite->SetUVs(oldU0, oldV0, oldU1, oldV1);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
    }

    EditorUtils::SectionHeader("Pivot Anchor Point",
                               "Origin point used for transform rotation, scaling, and placement.");

    float px, py;
    sprite->GetPivot(px, py);
    const float oldPx = px, oldPy = py;
    bool pivotChanged = false;
    if (TimeGUI::SliderFloat("Pivot X", &px, 0.0f, 1.0f, "%.2f"))
        pivotChanged = true;
    if (TimeGUI::SliderFloat("Pivot Y", &py, 0.0f, 1.0f, "%.2f"))
        pivotChanged = true;

    auto applyPivotUndo = [sprite, oldPx, oldPy, &tabState, path = tab.AssetPath](float nx, float ny, bool merge)
    {
        EditorUndoEntry entry;
        entry.Label = "Edit Sprite Pivot: " + sprite->GetName();
        if (merge)
            entry.MergeKey =
                EditorUndoActions::MixKey(0x5350525049563032ull, reinterpret_cast<uintptr_t>(sprite.get()));
        entry.DoFn = [sprite, nx, ny, path]()
        {
            sprite->SetPivot(nx, ny);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        entry.UndoFn = [sprite, oldPx, oldPy, path]()
        {
            sprite->SetPivot(oldPx, oldPy);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        tabState.ViewMode = 1;
        EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
    };

    if (pivotChanged)
        applyPivotUndo(px, py, true);

    TimeGUI::Text("Pivot Presets:");
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Center (0.5, 0.5)"))
        applyPivotUndo(0.5f, 0.5f, false);
    if (TimeGUI::Button("Bottom-Center (0.5, 0.0)"))
        applyPivotUndo(0.5f, 0.0f, false);
    TimeGUI::EndRow();
    if (TimeGUI::Button("Top-Left (0.0, 1.0)"))
        applyPivotUndo(0.0f, 1.0f, false);

    EditorUtils::SectionHeader("Pixels Per Unit (PPU)",
                               "Number of texture pixels mapped to one world unit in the scene.");
    float ppu = sprite->GetPixelsPerUnit();
    const float oldPpu = ppu;
    if (TimeGUI::SliderFloat("PPU", &ppu, 1.0f, 256.0f))
    {
        EditorUndoEntry entry;
        entry.Label = "Edit Sprite PPU: " + sprite->GetName();
        entry.MergeKey = EditorUndoActions::MixKey(0x5350525050553033ull, reinterpret_cast<uintptr_t>(sprite.get()));
        TEString path = tab.AssetPath;
        entry.DoFn = [sprite, ppu, path]()
        {
            sprite->SetPixelsPerUnit(ppu);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        entry.UndoFn = [sprite, oldPpu, path]()
        {
            sprite->SetPixelsPerUnit(oldPpu);
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
    }

    EditorUtils::SectionHeader("2D Physics Polygon Collider",
                               "Generate or fine-tune custom collision vertices around the sprite silhouette.");
    TimeGUI::BeginRow(6.0f);
    if (EditorUtils::PrimaryButton("Auto Box Contour"))
    {
        sprite->GenerateAutoContourCollider(0.1f);
        tabState.ViewMode = 2;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (EditorUtils::DangerIconButton("Clear Points", "UI/DeleteIcon"))
    {
        sprite->GetCustomColliderPoints().Clear();
        tabState.DraggedVertexIdx = -1;
        tabState.ViewMode = 2;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::EndRow();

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
        if (TimeGUI::SliderFloat(labelX, &pts[ptIdx].x, -1.0f, 1.0f))
            ptChanged = true;
        if (TimeGUI::SliderFloat(labelY, &pts[ptIdx].y, -1.0f, 1.0f))
            ptChanged = true;
        if (ptChanged)
        {
            tabState.ViewMode = 2;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TimeGUI::PopID();
    }

    TimeGUI::EndPanel();

    // --- RIGHT PANEL: Interactive Viewport Canvas ---
    TimeGUI::BeginPanel("SpriteRightPanel", TEVector2(0.0f, 0.0f), false);

    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::RadioButton("Preview", tabState.ViewMode == 0))
        tabState.ViewMode = 0;
    if (TimeGUI::RadioButton("Pivot Tool", tabState.ViewMode == 1))
        tabState.ViewMode = 1;
    if (TimeGUI::RadioButton("Collider Editor", tabState.ViewMode == 2))
        tabState.ViewMode = 2;
    TimeGUI::EndRow();

    float zoomPercent = tabState.Zoom * 100.0f;
    if (TimeGUI::SliderFloat("Zoom (%)", &zoomPercent, 20.0f, 500.0f))
        tabState.Zoom = zoomPercent / 100.0f;

    TimeGUI::Separator();

    auto tex = sprite->GetTexture();
    if (tex)
    {
        float fullW = Max(32.0f, (float)tex->GetWidth() * tabState.Zoom);
        float fullH = Max(32.0f, (float)tex->GetHeight() * tabState.Zoom);

        float su0, sv0, su1, sv1;
        sprite->GetUVs(su0, sv0, su1, sv1);

        // Capture pointer interaction over canvas so dragging pivot/vertices never drags the parent window
        TimeGUI::InvisibleButton("##SpriteCanvasHit", TEVector2(fullW, fullH));
        TEVector4 canvasRect = TimeGUI::GetItemRect();
        TEVector2 canvasPos(canvasRect.x, canvasRect.y);
        bool isCanvasHovered = TimeGUI::IsItemHovered() && TimeGUI::IsCurrentWindowInputAllowed();
        bool isCanvasActive = TimeGUI::IsItemActive() && TimeGUI::IsCurrentWindowInputAllowed();
        bool isMouseDown = TimeGUI::IsMouseDown(0);
        TEVector2 mousePos = TimeGUI::GetMousePos();
        TimeGUIDrawList drawList = TimeGUI::GetDrawList();

        // Draw Studio-grade Checkerboard Backdrop
        float tileSize = 16.0f;
        TEColor colDark(0.11f, 0.12f, 0.14f, 1.0f);
        TEColor colLight(0.17f, 0.19f, 0.22f, 1.0f);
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
        TimeGUITextureID rendererID = TECast<TimeGUITextureID>(tex->GetRendererID());
        if (rendererID != 0)
        {
            drawList.AddImage(rendererID, canvasPos, TEVector2(canvasPos.x + fullW, canvasPos.y + fullH),
                              TEVector2(su0, sv0), TEVector2(su1, sv1));
        }
        else
        {
            TEVector2 textPos = TEVector2(canvasPos.x + 12.0f, canvasPos.y + (fullH * 0.5f) - 8.0f);
            drawList.AddText(textPos, "Texture GPU Handle Unloaded (ID: 0)", TEColor(0.90f, 0.31f, 0.31f, 1.0f));
        }

        drawList.AddRect(canvasPos, TEVector2(canvasPos.x + fullW, canvasPos.y + fullH),
                         TEColor(0.29f, 0.47f, 0.78f, 0.86f), 0.0f, 1.5f);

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

            TEColor yellowCol(1.0f, 0.90f, 0.0f, 1.0f);
            drawList.AddLine(TEVector2(pivotScreenX - 15.0f, pivotScreenY),
                             TEVector2(pivotScreenX + 15.0f, pivotScreenY), yellowCol, 2.5f);
            drawList.AddLine(TEVector2(pivotScreenX, pivotScreenY - 15.0f),
                             TEVector2(pivotScreenX, pivotScreenY + 15.0f), yellowCol, 2.5f);
            drawList.AddCircleFilled(TEVector2(pivotScreenX, pivotScreenY), 6.0f, yellowCol);
            drawList.AddCircle(TEVector2(pivotScreenX, pivotScreenY), 12.0f, yellowCol, 24, 1.5f);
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

            // Render wireframe (>= 2 points) and vertex handles
            if (cPoints.Num() >= 1)
            {
                TEColor redCol(1.0f, 0.24f, 0.24f, 1.0f);
                TEColor activeCol(1.0f, 1.0f, 0.0f, 1.0f);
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

                        drawList.AddLine(TEVector2(x1, y1), TEVector2(x2, y2), redCol, 2.5f);
                    }
                }
                for (size_t i = 0; i < cPoints.Num(); ++i)
                {
                    float x1 = canvasPos.x + (cPoints[i].x + 0.5f) * fullW;
                    float y1 = canvasPos.y + (0.5f - cPoints[i].y) * fullH;
                    TEColor handleColor = (tabState.DraggedVertexIdx == (int)i) ? activeCol : redCol;
                    drawList.AddCircleFilled(TEVector2(x1, y1), 6.0f, handleColor);
                    drawList.AddCircle(TEVector2(x1, y1), 10.0f, handleColor, 20, 1.5f);
                }
            }
        }
    }
    else
    {
        TimeGUI::TextMuted("No source texture assigned. Assign a texture in the left panel.");
    }

    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

static AssetEditorDescriptorComponent BuildSpriteEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "Sprite";
    desc.Extension = ".teasset";
    desc.Category = "2D Art";
    desc.Description = "Sprite asset with custom UV boundaries and colliders";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "Sprite: " + name + "\nTexture: \nU0: 0.0\nV0: 0.0\nU1: 1.0\nV1: 1.0\n"; };
    desc.DrawEditorFn = &DrawSpriteEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab)
    {
        TERef<Sprite> sprite = AssetWorld::Get().GetPayloadRef<Sprite>(tab.LoadedAssetHandle);
        if (!sprite || tab.AssetPath.IsEmpty())
            return false;
        SpriteSerializer serializer(sprite);
        if (serializer.Serialize(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetSpriteTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/SpriteIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(Sprite, BuildSpriteEditorDesc)
