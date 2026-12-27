#include "PreRequisites.h"
#include "SpriteSheetAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Editor/History/EditorCommandHistory.hpp"
#include "Editor/History/Commands/ChangeAssetTextureCommand.hpp"
#include "SpriteSheet.hpp"
#include "SpriteSheetSerializer.hpp"
#include "FlipBookAnimation.hpp"
#include "Texture.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

void SpriteSheetAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    TERef<SpriteSheet> sheet = world.GetPayloadRef<SpriteSheet>(tab.LoadedAssetHandle);
    if (!sheet)
    {
        sheet = CreateRef<SpriteSheet>();
        SpriteSheetSerializer serializer(sheet);
        serializer.Deserialize(tab.AssetPath);
        world.SetPayloadRef<SpriteSheet>(tab.LoadedAssetHandle, sheet);
    }
    if (!sheet)
        return;

    float *zoomPtr = m_TabZoom.Find(tab.AssetPath);
    if (!zoomPtr)
    {
        m_TabZoom[tab.AssetPath] = 1.0f;
        zoomPtr = m_TabZoom.Find(tab.AssetPath);
    }
    float &sheetZoom = *zoomPtr;

    TimeGUI::Columns(2, "SheetResizingColumns", true);

    // --- LEFT PANEL: Source Texture & Grid Slicer ---
    TimeGUI::BeginChild("SheetLeftPanel", TEVector2(0.0f, 0.0f), false);

    if (sheet->GetName().empty() || sheet->GetName() == "New Sprite Sheet")
    {
        sheet->SetName(tab.AssetPath.GetStem());
    }

    TimeGUI::Text("SpriteSheet Settings & Slicer");
    TimeGUI::TextDisabled("Name: %s", sheet->GetName().c_str());
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save SpriteSheet", "UI/SaveIcon", TEVector2(140.0f, 24.0f)))
    {
        SpriteSheetSerializer serializer(sheet);
        serializer.Serialize(tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    TEString curTexPath = sheet->GetTexturePath();
    if (!sheet->GetTexture())
    {
        if (!curTexPath.empty())
        {
            TEString parentRel = (tab.AssetPath.GetParentPath() / curTexPath).LexicallyNormal();
            if (TEFileSystem::Exists(parentRel))
                sheet->SetTexturePath(parentRel);
            else
            {
                TEString fnRel = (tab.AssetPath.GetParentPath() / curTexPath.GetFilename()).LexicallyNormal();
                if (TEFileSystem::Exists(fnRel))
                    sheet->SetTexturePath(fnRel);
            }
        }

        // Auto-resolve matching Texture2D .teasset with the same base name in asset directory
        if (!sheet->GetTexture())
        {
            TEString stem = tab.AssetPath.GetStem();
            TEString parentDir = tab.AssetPath.GetParentPath();
            TEString candidateTex = (parentDir / (stem + ".teasset")).LexicallyNormal();

            if (TEFileSystem::Exists(candidateTex) && AssetRegistry::MatchesAssetType(candidateTex, "Texture2D"))
                sheet->SetTexturePath(candidateTex);
        }
    }

    AssetHandle oldHandle = sheet->GetTextureHandle();
    AssetHandle currentTexHandle = oldHandle;
    TERef<Texture> currentTexRef = sheet->GetTexture();
    bool texDirty = false;
    if (EditorUtils::DrawAssetPicker("Source Texture", currentTexHandle, "Texture2D", &texDirty))
    {
        currentTexRef = (currentTexHandle != 0) ? AssetManager::GetAsset<Texture>(currentTexHandle) : nullptr;
        auto cmd = CreateRef<ChangeAssetTextureCommand<SpriteSheet>>(sheet, oldHandle, currentTexHandle, tab.AssetPath);
        EditorCommandHistory::Get().ExecuteCommand(cmd);
        sheet->SetTextureHandle(currentTexHandle);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Grid Cutter Parameters");

    int cellW = (int)sheet->GetCellWidth();
    int cellH = (int)sheet->GetCellHeight();
    int padX = (int)sheet->GetPaddingX();
    int padY = (int)sheet->GetPaddingY();
    int offX = (int)sheet->GetOffsetX();
    int offY = (int)sheet->GetOffsetY();

    bool gridChanged = false;
    if (TimeGUI::InputInt("Cell Width", &cellW, 1, 8))
        gridChanged = true;
    if (TimeGUI::InputInt("Cell Height", &cellH, 1, 8))
        gridChanged = true;
    if (TimeGUI::InputInt("Padding X", &padX, 1, 4))
        gridChanged = true;
    if (TimeGUI::InputInt("Padding Y", &padY, 1, 4))
        gridChanged = true;
    if (TimeGUI::InputInt("Offset X", &offX, 1, 4))
        gridChanged = true;
    if (TimeGUI::InputInt("Offset Y", &offY, 1, 4))
        gridChanged = true;

    if (gridChanged)
    {
        cellW = Max(1, cellW);
        cellH = Max(1, cellH);
        padX = Max(0, padX);
        padY = Max(0, padY);
        offX = Max(0, offX);
        offY = Max(0, offY);
        sheet->SetGridSettings((uint32_t)cellW, (uint32_t)cellH, (uint32_t)padX, (uint32_t)padY, (uint32_t)offX,
                               (uint32_t)offY);
        sheet->SliceGrid();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    if (EditorUtils::PrimaryButton("Slice Grid", TEVector2(140.0f, 26.0f)))
    {
        sheet->SliceGrid();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryButton("Auto Contour Slice", TEVector2(150.0f, 26.0f)))
    {
        sheet->SliceAutoAlpha(0.05f);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Separator();
    TimeGUI::Text("SubFrames (%u frames)", (uint32_t)sheet->GetSubFrames().Num());
    TimeGUI::TextDisabled("Slicer only. Create a FlipBook (.teasset) asset to animate slices.");

    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    // --- RIGHT PANEL: Zoomable Slice Overlay Viewport ---
    TimeGUI::BeginChild("SheetRightPanel", TEVector2(0.0f, 0.0f), false);

    TimeGUI::Text("Slice Overlay Preview");
    float sheetZoomPercent = sheetZoom * 100.0f;
    TimeGUI::SetNextItemWidth(Max(180.0f, TimeGUI::GetContentRegionAvail().x * 0.65f));
    if (TimeGUI::SliderFloat("Zoom", &sheetZoomPercent, 20.0f, 400.0f, "%.0f%%"))
        sheetZoom = sheetZoomPercent / 100.0f;

    TimeGUI::Separator();

    auto tex = sheet->GetTexture();
    if (tex)
    {
        float previewW = Max(32.0f, (float)tex->GetWidth() * sheetZoom);
        float previewH = Max(32.0f, (float)tex->GetHeight() * sheetZoom);
        TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();
        auto drawList = TimeGUI::GetWindowDrawList();

        // Checkerboard Backdrop
        float tileSize = 16.0f;
        uint32_t colDark = TIMEGUI_COL32(28, 30, 36, 255);
        uint32_t colLight = TIMEGUI_COL32(44, 48, 56, 255);
        drawList.AddRectFilled(canvasPos, TEVector2(canvasPos.x + previewW, canvasPos.y + previewH), colDark);

        for (float y = 0; y < previewH; y += tileSize)
        {
            for (float x = 0; x < previewW; x += tileSize)
            {
                int ix = (int)(x / tileSize);
                int iy = (int)(y / tileSize);
                if ((ix + iy) % 2 == 0)
                {
                    float bx1 = canvasPos.x + x;
                    float by1 = canvasPos.y + y;
                    float bx2 = (bx1 + tileSize > canvasPos.x + previewW) ? canvasPos.x + previewW : bx1 + tileSize;
                    float by2 = (by1 + tileSize > canvasPos.y + previewH) ? canvasPos.y + previewH : by1 + tileSize;
                    drawList.AddRectFilled(TEVector2(bx1, by1), TEVector2(bx2, by2), colLight);
                }
            }
        }

        uintptr_t rendererID = (uintptr_t)tex->GetRendererID();
        if (rendererID != 0)
        {
            TimeGUI::Image((void *)rendererID, TEVector2(previewW, previewH), TEVector2(0, 0), TEVector2(1, 1));
        }
        else
        {
            TimeGUI::Dummy(TEVector2(previewW, previewH));
            TEVector2 textPos(canvasPos.x + 12.0f, canvasPos.y + (previewH * 0.5f) - 8.0f);
            drawList.AddText(textPos, TIMEGUI_COL32(230, 80, 80, 255), "Texture GPU Handle Unloaded (ID: 0)");
        }

        drawList.AddRect(canvasPos, TEVector2(canvasPos.x + previewW, canvasPos.y + previewH),
                         TIMEGUI_COL32(75, 120, 200, 220), 0.0f, 0, 1.5f);

        const auto &subFrames = sheet->GetSubFrames();
        for (const auto &sf : subFrames)
        {
            float minX = canvasPos.x + sf.U0 * previewW;
            float minY = canvasPos.y + sf.V0 * previewH;
            float maxX = canvasPos.x + sf.U1 * previewW;
            float maxY = canvasPos.y + sf.V1 * previewH;

            drawList.AddRect(TEVector2(minX, minY), TEVector2(maxX, maxY), TIMEGUI_COL32(0, 255, 200, 255), 0.0f, 0,
                             1.5f);
        }
    }
    else
    {
        TimeGUI::TextDisabled("No source texture assigned. Assign a texture in the left panel to slice.");
    }

    TimeGUI::EndChild();
    TimeGUI::Columns(1);
}

void SpriteSheetAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/SpriteSheetIcon", min, max);
}

bool SpriteSheetAssetEditor::DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const
{
    SheetThumb *thumb = m_ThumbnailCache.Find(assetPath);
    if (!thumb)
    {
        SheetThumb entry;
        auto sheet = CreateRef<SpriteSheet>();
        if (sheet->LoadFromFile(assetPath))
        {
            entry.Tex = sheet->GetTexture();
            if (!sheet->GetSubFrames().IsEmpty())
            {
                const auto &sf = sheet->GetSubFrames()[0];
                entry.UV = TEVector4(sf.U0, sf.V0, sf.U1, sf.V1);
            }
        }
        m_ThumbnailCache[assetPath] = entry;
        thumb = m_ThumbnailCache.Find(assetPath);
    }

    if (!thumb || !thumb->Tex || thumb->Tex->GetRendererID() == 0)
        return false;

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(min, max, TIMEGUI_COL32(24, 26, 32, 255), 4.0f);
    dl.AddImage((void *)(uintptr_t)thumb->Tex->GetRendererID(), min, max, TEVector2(thumb->UV.x, thumb->UV.y),
                TEVector2(thumb->UV.z, thumb->UV.w));
    return true;
}

void SpriteSheetAssetEditor::OnContentBrowserContextMenu(const TEString &assetPath)
{
    if (TimeGUI::MenuItem("Create FlipBook"))
    {
        TEString dir = assetPath.GetParentPath();
        TEString stem = assetPath.GetStem();
        TEString outPath = dir / (stem + "_FlipBook.teasset");
        int counter = 1;
        while (TEFileSystem::Exists(outPath))
        {
            outPath = dir / (stem + "_FlipBook (" + TEString::FromInt(counter++) + ").teasset");
        }

        auto sheet = CreateRef<SpriteSheet>();
        if (sheet->LoadFromFile(assetPath) && sheet->GetSubFrames().IsEmpty())
        {
            sheet->SliceGrid();
        }

        FlipBookAnimation flipbook(outPath.GetStem());
        const TEString &texPath = sheet->GetTexturePath();
        TEString savedTexPath = texPath;
        if (!texPath.IsEmpty() && texPath.GetParentPath() == dir)
            savedTexPath = texPath.GetFilename();
        AssetHandle texHandle = !texPath.IsEmpty() ? AssetRegistry::RegisterPath(texPath) : NullAssetHandle;
        const float32 defaultFrameDur = 1.0f / flipbook.GetFramesPerSecond();

        for (const auto &sf : sheet->GetSubFrames())
        {
            FlipBookFrame frame;
            frame.TextureHandle = texHandle;
            frame.TexturePath = savedTexPath;
            frame.UVRect = TEVector4(sf.U0, sf.V0, sf.U1, sf.V1);
            frame.Duration = defaultFrameDur;
            flipbook.AddFrame(frame);
        }

        if (FlipBookAnimation::SaveToFile(flipbook, outPath))
        {
            AssetRegistry::RegisterPath(outPath);
            AssetEditorRegistry::OpenAsset(outPath);
        }
    }
}

TE_REGISTER_ASSET_EDITOR(SpriteSheetAssetEditor);
