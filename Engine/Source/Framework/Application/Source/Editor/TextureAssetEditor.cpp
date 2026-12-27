#include "PreRequisites.h"
#include "TextureAssetEditor.hpp"

#include "Log.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Texture.hpp"
#include "TextureSerializer.hpp"
#include "SpriteSheet.hpp"
#include "SpriteSheetSerializer.hpp"
#include "TileSetAsset.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

void TextureAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    TERef<Texture> tex = world.GetPayloadRef<Texture>(tab.LoadedAssetHandle);
    if (!tex)
    {
        if (!world.HasAssetEntity(tab.LoadedAssetHandle))
        {
            const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByName("Texture2D");
            world.CreateAssetEntity(tab.LoadedAssetHandle, desc ? desc->TypeID : 0,
                                    desc ? desc->TypeName : TEString("Texture2D"), tab.AssetPath.GetStem(),
                                    tab.AssetPath);
        }
        tex = CreateRef<Texture>(tab.AssetPath);
        world.SetPayloadRef<Texture>(tab.LoadedAssetHandle, tex);
    }
    if (!tex)
    {
        TimeGUI::TextDisabled("Failed to load texture: %s", tab.AssetPath.c_str());
        return;
    }

    TextureTabState &state = m_TabStates[tab.AssetPath];

    TimeGUI::Columns(2, "TextureEditorMainSplitter", true);

    // --- LEFT PANEL: Settings & Metadata ---
    TimeGUI::BeginChild("TextureLeftPanel", TEVector2(0.0f, 0.0f), false);

    TimeGUI::Text("Texture Settings & Metadata");
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save", "UI/SaveIcon", TEVector2(86.0f, 24.0f)))
    {
        SaveTab(tab);
    }
    TimeGUI::TextDisabled("Name: %s", tex->GetName().c_str());
    TimeGUI::TextDisabled("Resolution: %u x %u", tex->GetWidth(), tex->GetHeight());
    TimeGUI::TextDisabled("Channels: %u", tex->GetChannels());

    TimeGUI::Separator();
    TimeGUI::Text("Sampling Settings");

    int filterIdx = (tex->GetFilterMode() == TextureFilterMode::Nearest) ? 1 : 0;
    const char *filterItems[] = {"Linear (Bilinear)", "Nearest (Point / Pixel Art)"};
    if (TimeGUI::Combo("Filter Mode", &filterIdx, filterItems, 2))
    {
        tex->SetFilterMode((filterIdx == 1) ? TextureFilterMode::Nearest : TextureFilterMode::Linear);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    int wrapIdx = 0;
    if (tex->GetWrapMode() == TextureWrapMode::ClampToEdge)
        wrapIdx = 1;
    else if (tex->GetWrapMode() == TextureWrapMode::MirroredRepeat)
        wrapIdx = 2;

    const char *wrapItems[] = {"Repeat", "Clamp To Edge", "Mirrored Repeat"};
    if (TimeGUI::Combo("Wrap Mode", &wrapIdx, wrapItems, 3))
    {
        TextureWrapMode newWrap = TextureWrapMode::Repeat;
        if (wrapIdx == 1)
            newWrap = TextureWrapMode::ClampToEdge;
        else if (wrapIdx == 2)
            newWrap = TextureWrapMode::MirroredRepeat;
        tex->SetWrapMode(newWrap);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    bool mipmaps = tex->GetGenerateMipmaps();
    if (TimeGUI::Checkbox("Generate Mipmaps", &mipmaps))
    {
        tex->SetGenerateMipmaps(mipmaps);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    bool premultAlpha = tex->GetPremultipliedAlpha();
    if (TimeGUI::Checkbox("Premultiplied Alpha", &premultAlpha))
    {
        tex->SetPremultipliedAlpha(premultAlpha);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Reimport Options");

    if (EditorUtils::PrimaryIconButton("Reimport", "UI/ImportIcon", TEVector2(115.0f, 24.0f)))
    {
        AssetManager::ReimportAsset(tab.AssetPath);
        auto reloadedTex = CreateRef<Texture>();
        TextureSerializer serializer(reloadedTex);
        if (serializer.Deserialize(tab.AssetPath))
        {
            world.SetPayloadRef<Texture>(tab.LoadedAssetHandle, reloadedTex);
        }
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Reimport With New Source...", "Assets/Core/FolderIcon",
                                       TEVector2(220.0f, 24.0f)))
    {
        TEString filepath = PlatformUtils::OpenFile(
            "Image Files (*.png;*.jpg;*.jpeg;*.tga;*.bmp)\0*.png;*.jpg;*.jpeg;*.tga;*.bmp\0All Files (*.*)\0*.*\0");
        if (!filepath.IsEmpty())
        {
            if (AssetManager::ReimportAssetWithNewSource(tab.AssetPath, filepath))
            {
                auto reloadedTex = CreateRef<Texture>();
                TextureSerializer serializer(reloadedTex);
                if (serializer.Deserialize(tab.AssetPath))
                {
                    world.SetPayloadRef<Texture>(tab.LoadedAssetHandle, reloadedTex);
                }
            }
        }
    }

    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    // --- RIGHT PANEL: Canvas Preview, Sliders & Channel Controls ---
    TimeGUI::BeginChild("TextureRightPanel", TEVector2(0.0f, 0.0f), false);

    TimeGUI::Text("Texture Preview Canvas");
    TimeGUI::Text("Channels:");
    TimeGUI::SameLine();
    TimeGUI::Checkbox("R", &state.ChannelR);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("G", &state.ChannelG);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("B", &state.ChannelB);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("A", &state.ChannelA);

    float rightAvail = Max(180.0f, TimeGUI::GetContentRegionAvail().x);
    float resetBtnW = 122.0f;
    float zoomLabelW = TimeGUI::CalcTextSize("Zoom").x + 16.0f;
    float tilingLabelW = TimeGUI::CalcTextSize("UV Tiling").x + 16.0f;
    float zoomPercent = state.CanvasZoom * 100.0f;
    TimeGUI::SetNextItemWidth(Max(60.0f, rightAvail - resetBtnW - zoomLabelW - 14.0f));
    if (TimeGUI::SliderFloat("Zoom", &zoomPercent, 10.0f, 500.0f, "%.0f%%"))
        state.CanvasZoom = zoomPercent / 100.0f;
    TimeGUI::SameLine();
    if (EditorUtils::WarningIconButton("Reset Zoom", "Playback/RestartIcon", TEVector2(resetBtnW, 24.0f)))
    {
        state.CanvasZoom = 1.0f;
    }

    TimeGUI::SetNextItemWidth(Max(60.0f, rightAvail - resetBtnW - tilingLabelW - 14.0f));
    TimeGUI::SliderFloat("UV Tiling", &state.UVTiling, 0.5f, 4.0f, "%.1fx");
    TimeGUI::SameLine();
    if (EditorUtils::WarningIconButton("Reset Tiling", "Playback/RestartIcon", TEVector2(resetBtnW, 24.0f)))
    {
        state.UVTiling = 1.0f;
    }

    TimeGUI::Separator();

    float previewW = (tex->GetWidth() > 0) ? (float)tex->GetWidth() : 256.0f;
    float previewH = (tex->GetHeight() > 0) ? (float)tex->GetHeight() : 256.0f;
    TEVector2 displaySize = TEVector2(previewW * state.CanvasZoom, previewH * state.CanvasZoom);

    TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();
    auto drawList = TimeGUI::GetWindowDrawList();

    // Checkerboard Backdrop
    float tileSize = 16.0f;
    uint32_t colDark = TIMEGUI_COL32(28, 30, 36, 255);
    uint32_t colLight = TIMEGUI_COL32(44, 48, 56, 255);
    drawList.AddRectFilled(canvasPos, TEVector2(canvasPos.x + displaySize.x, canvasPos.y + displaySize.y), colDark);

    for (float y = 0; y < displaySize.y; y += tileSize)
    {
        for (float x = 0; x < displaySize.x; x += tileSize)
        {
            int ix = (int)(x / tileSize);
            int iy = (int)(y / tileSize);
            if ((ix + iy) % 2 == 0)
            {
                float bx1 = canvasPos.x + x;
                float by1 = canvasPos.y + y;
                float bx2 =
                    (bx1 + tileSize > canvasPos.x + displaySize.x) ? canvasPos.x + displaySize.x : bx1 + tileSize;
                float by2 =
                    (by1 + tileSize > canvasPos.y + displaySize.y) ? canvasPos.y + displaySize.y : by1 + tileSize;
                drawList.AddRectFilled(TEVector2(bx1, by1), TEVector2(bx2, by2), colLight);
            }
        }
    }

    // Render preview image with explicit tiled quads so Wrap Mode & UV Tiling match across all graphics APIs
    // (DX11/Vulkan/Metal ImGui backends bind their own clamp sampler, which would otherwise suppress tiling).
    uintptr_t rendererID = (uintptr_t)tex->GetRendererID();
    TimeGUI::Dummy(displaySize);
    if (rendererID != 0)
    {
        uint32_t tintColU32 = TIMEGUI_COL32(state.ChannelR ? 255 : 0, state.ChannelG ? 255 : 0,
                                            state.ChannelB ? 255 : 0, state.ChannelA ? 255 : 0);
        void *texId = (void *)rendererID;
        float tiling = Max(0.5f, state.UVTiling);
        float tileW = displaySize.x / tiling;
        float tileH = displaySize.y / tiling;
        TextureWrapMode wrapMode = tex->GetWrapMode();
        bool useNearest = (tex->GetFilterMode() == TextureFilterMode::Nearest);
        if (useNearest)
            drawList.SetSamplerNearest(true);

        if (wrapMode == TextureWrapMode::ClampToEdge)
        {
            float mainW = Min(tileW, displaySize.x);
            float mainH = Min(tileH, displaySize.y);
            float mainU = Min(tiling, 1.0f);
            float mainV = Min(tiling, 1.0f);
            drawList.AddImage(texId, canvasPos, TEVector2(canvasPos.x + mainW, canvasPos.y + mainH),
                              TEVector2(0.0f, 0.0f), TEVector2(mainU, mainV), tintColU32);
            if (mainW < displaySize.x)
            {
                drawList.AddImage(texId, TEVector2(canvasPos.x + mainW, canvasPos.y),
                                  TEVector2(canvasPos.x + displaySize.x, canvasPos.y + mainH), TEVector2(1.0f, 0.0f),
                                  TEVector2(1.0f, mainV), tintColU32);
            }
            if (mainH < displaySize.y)
            {
                drawList.AddImage(texId, TEVector2(canvasPos.x, canvasPos.y + mainH),
                                  TEVector2(canvasPos.x + mainW, canvasPos.y + displaySize.y), TEVector2(0.0f, 1.0f),
                                  TEVector2(mainU, 1.0f), tintColU32);
            }
            if (mainW < displaySize.x && mainH < displaySize.y)
            {
                drawList.AddImage(texId, TEVector2(canvasPos.x + mainW, canvasPos.y + mainH),
                                  TEVector2(canvasPos.x + displaySize.x, canvasPos.y + displaySize.y),
                                  TEVector2(1.0f, 1.0f), TEVector2(1.0f, 1.0f), tintColU32);
            }
        }
        else
        {
            bool mirrored = (wrapMode == TextureWrapMode::MirroredRepeat);
            for (int ty = 0;; ++ty)
            {
                float y0 = ty * tileH;
                if (y0 >= displaySize.y - 0.001f)
                    break;
                float y1 = Min(displaySize.y, y0 + tileH);
                float fracY = (y1 - y0) / tileH;
                float v0 = (mirrored && (ty % 2 == 1)) ? 1.0f : 0.0f;
                float v1 = (mirrored && (ty % 2 == 1)) ? (1.0f - fracY) : fracY;

                for (int tx = 0;; ++tx)
                {
                    float x0 = tx * tileW;
                    if (x0 >= displaySize.x - 0.001f)
                        break;
                    float x1 = Min(displaySize.x, x0 + tileW);
                    float fracX = (x1 - x0) / tileW;
                    float u0 = (mirrored && (tx % 2 == 1)) ? 1.0f : 0.0f;
                    float u1 = (mirrored && (tx % 2 == 1)) ? (1.0f - fracX) : fracX;

                    drawList.AddImage(texId, TEVector2(canvasPos.x + x0, canvasPos.y + y0),
                                      TEVector2(canvasPos.x + x1, canvasPos.y + y1), TEVector2(u0, v0),
                                      TEVector2(u1, v1), tintColU32);
                }
            }
        }
        if (useNearest)
            drawList.SetSamplerNearest(false);
    }
    else
    {
        const char *line1 = "Texture GPU Handle Unloaded";
        const char *line2 = "(ID: 0)";
        TEVector2 s1 = TimeGUI::CalcTextSize(line1);
        TEVector2 s2 = TimeGUI::CalcTextSize(line2);
        float cy = canvasPos.y + displaySize.y * 0.5f;
        float cx = canvasPos.x + displaySize.x * 0.5f;
        float boxW = Min(displaySize.x - 16.0f, Max(s1.x, s2.x) + 20.0f);
        float boxH = s1.y + s2.y + 16.0f;
        drawList.AddRectFilled(TEVector2(cx - boxW * 0.5f, cy - boxH * 0.5f),
                               TEVector2(cx + boxW * 0.5f, cy + boxH * 0.5f), TIMEGUI_COL32(18, 20, 28, 225), 4.0f);
        drawList.AddText(TEVector2(cx - s1.x * 0.5f, cy - s1.y - 1.0f), TIMEGUI_COL32(230, 95, 90, 255), line1);
        drawList.AddText(TEVector2(cx - s2.x * 0.5f, cy + 2.0f), TIMEGUI_COL32(215, 130, 120, 235), line2);
    }

    drawList.AddRect(canvasPos, TEVector2(canvasPos.x + displaySize.x, canvasPos.y + displaySize.y),
                     TIMEGUI_COL32(75, 120, 200, 220), 0.0f, 0, 1.5f);

    TimeGUI::EndChild();
    TimeGUI::Columns(1);
}

bool TextureAssetEditor::SaveTab(EditorTab &tab)
{
    TERef<Texture> tex = AssetWorld::Get().GetPayloadRef<Texture>(tab.LoadedAssetHandle);
    if (!tex)
        return false;
    TextureSerializer serializer(tex);
    if (serializer.Serialize(tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

void TextureAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/TextureIcon", min, max);
}

bool TextureAssetEditor::DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const
{
    TERef<Texture> tex = nullptr;
    if (TERef<Texture> *found = m_ThumbnailCache.Find(assetPath))
    {
        tex = *found;
    }
    else
    {
        tex = CreateRef<Texture>(assetPath);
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

bool TextureAssetEditor::CanImportExtension(const TEString &sourceExt) const
{
    return sourceExt.Equals(".png", ESearchCase::IgnoreCase) || sourceExt.Equals(".jpg", ESearchCase::IgnoreCase) ||
           sourceExt.Equals(".jpeg", ESearchCase::IgnoreCase) || sourceExt.Equals(".tga", ESearchCase::IgnoreCase) ||
           sourceExt.Equals(".bmp", ESearchCase::IgnoreCase);
}

TEArray<TEString> TextureAssetEditor::GetSupportedImportExtensions() const
{
    return {".png", ".jpg", ".jpeg", ".tga", ".bmp"};
}

void TextureAssetEditor::OnInitImportConfig(AssetImportConfig &config) const
{
    config.TextureFilterMode = 0; // Linear by default
    config.TextureWrapMode = 0;   // Repeat
    config.GenerateMipmaps = false;
    config.PremultipliedAlpha = false;
}

void TextureAssetEditor::DrawImportSettings(AssetImportConfig &config)
{
    const char *filterItems[] = {"Linear (Smooth / Bilinear)", "Nearest (Pixel Art / Point)"};
    TimeGUI::Combo("Filter Mode", &config.TextureFilterMode, filterItems, 2);

    const char *wrapItems[] = {"Repeat", "Clamp To Edge", "Mirrored Repeat"};
    TimeGUI::Combo("Wrap Mode", &config.TextureWrapMode, wrapItems, 3);

    TimeGUI::Checkbox("Generate Mipmaps", &config.GenerateMipmaps);
    TimeGUI::Checkbox("Premultiplied Alpha", &config.PremultipliedAlpha);
}

void TextureAssetEditor::OnContentBrowserContextMenu(const TEString &assetPath)
{
    if (TimeGUI::MenuItem("Create SpriteSheet"))
    {
        TEString dir = assetPath.GetParentPath();
        TEString stem = assetPath.GetStem();
        TEString outPath = dir / (stem + "_SpriteSheet.teasset");
        int counter = 1;
        while (TEFileSystem::Exists(outPath))
        {
            outPath = dir / (stem + "_SpriteSheet (" + TEString::FromInt(counter++) + ").teasset");
        }

        auto sheet = CreateRef<SpriteSheet>();
        sheet->SetName(outPath.GetStem());
        sheet->SetTexturePath(assetPath.GetFilename());
        sheet->SliceGrid();
        SpriteSheetSerializer serializer(sheet);
        if (serializer.Serialize(outPath))
        {
            AssetRegistry::RegisterPath(outPath);
            AssetEditorRegistry::OpenAsset(outPath);
        }
    }

    if (TimeGUI::MenuItem("Create TileMap"))
    {
        TEString dir = assetPath.GetParentPath();
        TEString stem = assetPath.GetStem();
        TEString outPath = dir / (stem + "_TileSet.teasset");
        int counter = 1;
        while (TEFileSystem::Exists(outPath))
        {
            outPath = dir / (stem + "_TileSet (" + TEString::FromInt(counter++) + ").teasset");
        }

        TileSetAsset tileset(outPath.GetStem());
        tileset.SetTextureAtlasHandle(AssetRegistry::RegisterPath(assetPath));
        auto tex = CreateRef<Texture>();
        TextureSerializer texSer(tex);
        if (texSer.Deserialize(assetPath) && tex->GetWidth() > 0 && tex->GetHeight() > 0)
        {
            tileset.AtlasWidth = static_cast<int32>(tex->GetWidth());
            tileset.AtlasHeight = static_cast<int32>(tex->GetHeight());
        }
        if (TileSetAsset::SaveToFile(tileset, outPath))
        {
            AssetRegistry::RegisterPath(outPath);
            AssetEditorRegistry::OpenAsset(outPath);
        }
    }
}

TE_REGISTER_ASSET_EDITOR(TextureAssetEditor);
