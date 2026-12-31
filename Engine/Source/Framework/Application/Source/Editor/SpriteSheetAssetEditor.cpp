#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/History/EditorUndoActions.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "FlipBookAnimation.hpp"
#include "SpriteSheet.hpp"
#include "SpriteSheetSerializer.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

struct SheetThumb
{
    TERef<Texture> Tex;
    TEVector4 UV = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
};

static TEMap<TEString, float> &GetSpriteSheetTabZoom()
{
    static TEMap<TEString, float> s_Zoom;
    return s_Zoom;
}

static TEMap<TEString, SheetThumb> &GetSpriteSheetThumbCache()
{
    static TEMap<TEString, SheetThumb> s_Cache;
    return s_Cache;
}

static void DrawSpriteSheetEditor(AssetEditorTabComponent &tab)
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

    TEMap<TEString, float> &zoomMap = GetSpriteSheetTabZoom();
    float *zoomPtr = zoomMap.Find(tab.AssetPath);
    if (!zoomPtr)
    {
        zoomMap[tab.AssetPath] = 1.0f;
        zoomPtr = zoomMap.Find(tab.AssetPath);
    }
    float &sheetZoom = *zoomPtr;

    TimeGUI::BeginRow(10.0f);

    // --- LEFT PANEL: Source Texture & Grid Slicer ---
    TimeGUI::BeginPanel("SheetLeftPanel", TEVector2(320.0f, 0.0f), false);

    if (sheet->GetName().empty() || sheet->GetName() == "New Sprite Sheet")
    {
        sheet->SetName(tab.AssetPath.GetStem());
    }

    TimeGUI::Text("SpriteSheet Settings & Slicer");
    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextMuted("Name: " + sheet->GetName());
    if (EditorUtils::SuccessIconButton("Save SpriteSheet", "UI/SaveIcon", TEVector2(140.0f, 24.0f)))
    {
        SpriteSheetSerializer serializer(sheet);
        serializer.Serialize(tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();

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
        EditorWorld::GetUndoHistory().PushAndExecute(
            EditorUndoActions::MakeChangeAssetTexture(sheet, oldHandle, currentTexHandle, tab.AssetPath));
    }

    TimeGUI::Separator();
    TimeGUI::Text("Grid Cutter Parameters");

    int cellW = (int)sheet->GetCellWidth();
    int cellH = (int)sheet->GetCellHeight();
    int padX = (int)sheet->GetPaddingX();
    int padY = (int)sheet->GetPaddingY();
    int offX = (int)sheet->GetOffsetX();
    int offY = (int)sheet->GetOffsetY();
    const uint32_t oldCW = sheet->GetCellWidth();
    const uint32_t oldCH = sheet->GetCellHeight();
    const uint32_t oldPX = sheet->GetPaddingX();
    const uint32_t oldPY = sheet->GetPaddingY();
    const uint32_t oldOX = sheet->GetOffsetX();
    const uint32_t oldOY = sheet->GetOffsetY();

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
        const uint32_t newCW = (uint32_t)Max(1, cellW);
        const uint32_t newCH = (uint32_t)Max(1, cellH);
        const uint32_t newPX = (uint32_t)Max(0, padX);
        const uint32_t newPY = (uint32_t)Max(0, padY);
        const uint32_t newOX = (uint32_t)Max(0, offX);
        const uint32_t newOY = (uint32_t)Max(0, offY);
        TEString path = tab.AssetPath;
        EditorUndoEntry entry;
        entry.Label = "Edit SpriteSheet Grid: " + sheet->GetName();
        entry.MergeKey = EditorUndoActions::MixKey(0x5353475249443031ull, reinterpret_cast<uintptr_t>(sheet.get()));
        entry.DoFn = [sheet, newCW, newCH, newPX, newPY, newOX, newOY, path]()
        {
            sheet->SetGridSettings(newCW, newCH, newPX, newPY, newOX, newOY);
            sheet->SliceGrid();
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        entry.UndoFn = [sheet, oldCW, oldCH, oldPX, oldPY, oldOX, oldOY, path]()
        {
            sheet->SetGridSettings(oldCW, oldCH, oldPX, oldPY, oldOX, oldOY);
            sheet->SliceGrid();
            AssetEditorRegistry::MarkAssetDirty(path, true);
        };
        EditorWorld::GetUndoHistory().PushAndExecute(TEMove(entry));
    }

    TimeGUI::BeginRow(6.0f);
    if (EditorUtils::PrimaryButton("Slice Grid", TEVector2(140.0f, 26.0f)))
    {
        sheet->SliceGrid();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (EditorUtils::PrimaryButton("Auto Contour Slice", TEVector2(150.0f, 26.0f)))
    {
        sheet->SliceAutoAlpha(0.05f);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();
    TimeGUI::Text("SubFrames (" + TEString::FromUInt64(TECast<uint64>(sheet->GetSubFrames().Num())) + " frames)");
    TimeGUI::TextMuted("Slicer only. Create a FlipBook (.teasset) asset to animate slices.");

    TimeGUI::EndPanel();

    // --- RIGHT PANEL: Zoomable Slice Overlay Viewport ---
    TimeGUI::BeginPanel("SheetRightPanel", TEVector2(0.0f, 0.0f), false);

    TimeGUI::Text("Slice Overlay Preview");
    float sheetZoomPercent = sheetZoom * 100.0f;
    if (TimeGUI::SliderFloat("Zoom (%)", &sheetZoomPercent, 20.0f, 400.0f))
        sheetZoom = sheetZoomPercent / 100.0f;

    TimeGUI::Separator();

    auto tex = sheet->GetTexture();
    if (tex)
    {
        float previewW = Max(32.0f, (float)tex->GetWidth() * sheetZoom);
        float previewH = Max(32.0f, (float)tex->GetHeight() * sheetZoom);
        TimeGUI::InvisibleButton("##SheetCanvas", TEVector2(previewW, previewH));
        TEVector4 rect = TimeGUI::GetItemRect();
        TEVector2 canvasPos(rect.x, rect.y);
        TimeGUIDrawList drawList = TimeGUI::GetDrawList();

        // Checkerboard Backdrop
        float tileSize = 16.0f;
        TEColor colDark(0.11f, 0.12f, 0.14f, 1.0f);
        TEColor colLight(0.17f, 0.19f, 0.22f, 1.0f);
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

        TimeGUITextureID rendererID = TECast<TimeGUITextureID>(tex->GetRendererID());
        if (rendererID != 0)
        {
            drawList.AddImage(rendererID, canvasPos, TEVector2(canvasPos.x + previewW, canvasPos.y + previewH),
                              TEVector2(0, 0), TEVector2(1, 1));
        }
        else
        {
            TEVector2 textPos(canvasPos.x + 12.0f, canvasPos.y + (previewH * 0.5f) - 8.0f);
            drawList.AddText(textPos, "Texture GPU Handle Unloaded (ID: 0)", TEColor(0.90f, 0.31f, 0.31f, 1.0f));
        }

        drawList.AddRect(canvasPos, TEVector2(canvasPos.x + previewW, canvasPos.y + previewH),
                         TEColor(0.29f, 0.47f, 0.78f, 0.86f), 0.0f, 1.5f);

        const auto &subFrames = sheet->GetSubFrames();
        for (const auto &sf : subFrames)
        {
            float minX = canvasPos.x + sf.U0 * previewW;
            float minY = canvasPos.y + sf.V0 * previewH;
            float maxX = canvasPos.x + sf.U1 * previewW;
            float maxY = canvasPos.y + sf.V1 * previewH;

            drawList.AddRect(TEVector2(minX, minY), TEVector2(maxX, maxY), TEColor(0.0f, 1.0f, 0.78f, 1.0f), 0.0f,
                             1.5f);
        }
    }
    else
    {
        TimeGUI::TextMuted("No source texture assigned. Assign a texture in the left panel to slice.");
    }

    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

static bool DrawSpriteSheetThumbnail(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min,
                                     const TEVector2 &max)
{
    TEMap<TEString, SheetThumb> &cache = GetSpriteSheetThumbCache();
    SheetThumb *thumb = cache.Find(assetPath);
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
        cache[assetPath] = entry;
        thumb = cache.Find(assetPath);
    }

    if (!thumb || !thumb->Tex || thumb->Tex->GetRendererID() == 0)
        return false;

    dl.AddRectFilled(min, max, TEColor(0.09f, 0.10f, 0.13f, 1.0f), 4.0f);
    dl.AddImage(TECast<TimeGUITextureID>(thumb->Tex->GetRendererID()), min, max, TEVector2(thumb->UV.x, thumb->UV.y),
                TEVector2(thumb->UV.z, thumb->UV.w));
    return true;
}

static void SpriteSheetContextMenu(const TEString &assetPath)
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

static AssetEditorDescriptorComponent BuildSpriteSheetEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "SpriteSheet";
    desc.Extension = ".teasset";
    desc.Category = "2D Art";
    desc.Description = "SpriteSheet texture slicer and subframe grid tool";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "SpriteSheet: " + name + "\nTexture: \nFrameCount: 0\n"; };
    desc.DrawEditorFn = &DrawSpriteSheetEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab)
    {
        TERef<SpriteSheet> sheet = AssetWorld::Get().GetPayloadRef<SpriteSheet>(tab.LoadedAssetHandle);
        if (!sheet || tab.AssetPath.IsEmpty())
            return false;
        SpriteSheetSerializer serializer(sheet);
        if (serializer.Serialize(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetSpriteSheetTabZoom().Remove(assetPath); };
    desc.OnShutdownFn = []()
    {
        GetSpriteSheetTabZoom().Clear();
        GetSpriteSheetThumbCache().Clear();
    };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/SpriteSheetIcon", min, max); };
    desc.DrawThumbnailFn = &DrawSpriteSheetThumbnail;
    desc.ContextMenuFn = &SpriteSheetContextMenu;
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(SpriteSheet, BuildSpriteSheetEditorDesc)
