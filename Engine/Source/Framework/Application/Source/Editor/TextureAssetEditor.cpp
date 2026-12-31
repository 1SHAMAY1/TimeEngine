#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Log.h"
#include "SpriteSheet.hpp"
#include "SpriteSheetSerializer.hpp"
#include "Texture.hpp"
#include "TextureSerializer.hpp"
#include "TileSetAsset.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

struct TextureTabState
{
    bool ChannelR = true;
    bool ChannelG = true;
    bool ChannelB = true;
    bool ChannelA = true;
    float CanvasZoom = 1.0f;
    float UVTiling = 1.0f;
};

static TEMap<TEString, TextureTabState> &GetTextureTabStates()
{
    static TEMap<TEString, TextureTabState> s_States;
    return s_States;
}

static TEMap<TEString, TERef<Texture>> &GetTextureThumbCache()
{
    static TEMap<TEString, TERef<Texture>> s_Cache;
    return s_Cache;
}

static bool SaveTextureTab(AssetEditorTabComponent &tab)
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

static void DrawTextureEditor(AssetEditorTabComponent &tab)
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
        TimeGUI::TextMuted("Failed to load texture: " + tab.AssetPath);
        return;
    }

    TextureTabState &state = GetTextureTabStates()[tab.AssetPath];

    TimeGUI::BeginRow(10.0f);

    // --- LEFT PANEL: Settings & Metadata ---
    TimeGUI::BeginPanel("TextureLeftPanel", TEVector2(340.0f, 0.0f), false);

    EditorUtils::SectionHeader("Texture Settings & Metadata",
                               "Inspect image resolution, channel count, and save import settings.");
    TimeGUI::BeginRow(8.0f);
    TimeGUI::TextMuted("Name: " + tex->GetName());
    if (EditorUtils::SuccessIconButton("Save", "UI/SaveIcon", TEVector2(86.0f, 24.0f)))
    {
        SaveTextureTab(tab);
    }
    TimeGUI::EndRow();
    TimeGUI::TextMuted("Resolution: " + TEString::FromUInt64(tex->GetWidth()) + " x " +
                       TEString::FromUInt64(tex->GetHeight()));
    TimeGUI::TextMuted("Channels: " + TEString::FromUInt64(tex->GetChannels()));

    EditorUtils::SectionHeader("Sampling Settings",
                               "Control GPU filtering, UV wrapping, mipmap generation, and premultiplied alpha.");

    int filterIdx = (tex->GetFilterMode() == TextureFilterMode::Nearest) ? 1 : 0;
    const char *filterItems[] = {"Linear (Bilinear)", "Nearest (Point / Pixel Art)"};
    if (TimeGUI::BeginCombo("Filter Mode", filterItems[filterIdx]))
    {
        for (int i = 0; i < 2; ++i)
        {
            if (TimeGUI::Button(TEString(filterIdx == i ? "> " : "  ") + filterItems[i]))
            {
                tex->SetFilterMode((i == 1) ? TextureFilterMode::Nearest : TextureFilterMode::Linear);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndCombo();
    }

    int wrapIdx = 0;
    if (tex->GetWrapMode() == TextureWrapMode::ClampToEdge)
        wrapIdx = 1;
    else if (tex->GetWrapMode() == TextureWrapMode::MirroredRepeat)
        wrapIdx = 2;

    const char *wrapItems[] = {"Repeat", "Clamp To Edge", "Mirrored Repeat"};
    if (TimeGUI::BeginCombo("Wrap Mode", wrapItems[wrapIdx]))
    {
        for (int i = 0; i < 3; ++i)
        {
            if (TimeGUI::Button(TEString(wrapIdx == i ? "> " : "  ") + wrapItems[i]))
            {
                TextureWrapMode newWrap = TextureWrapMode::Repeat;
                if (i == 1)
                    newWrap = TextureWrapMode::ClampToEdge;
                else if (i == 2)
                    newWrap = TextureWrapMode::MirroredRepeat;
                tex->SetWrapMode(newWrap);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
        TimeGUI::EndCombo();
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

    EditorUtils::SectionHeader("Reimport Options",
                               "Reload texture data from the existing source or pick a new image file.");

    TimeGUI::BeginRow(6.0f);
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
    TimeGUI::EndRow();

    TimeGUI::EndPanel();

    // --- RIGHT PANEL: Canvas Preview, Sliders & Channel Controls ---
    TimeGUI::BeginPanel("TextureRightPanel", TEVector2(0.0f, 0.0f), false);

    EditorUtils::SectionHeader("Texture Preview Canvas",
                               "Toggle RGBA channels, zoom level, and UV tiling to inspect texture output.");
    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Channels:");
    TimeGUI::Checkbox("R", &state.ChannelR);
    TimeGUI::Checkbox("G", &state.ChannelG);
    TimeGUI::Checkbox("B", &state.ChannelB);
    TimeGUI::Checkbox("A", &state.ChannelA);
    TimeGUI::EndRow();

    float resetBtnW = 122.0f;
    float zoomPercent = state.CanvasZoom * 100.0f;
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::SliderFloat("Zoom (%)", &zoomPercent, 10.0f, 500.0f))
        state.CanvasZoom = zoomPercent / 100.0f;
    if (EditorUtils::WarningIconButton("Reset Zoom", "Playback/RestartIcon", TEVector2(resetBtnW, 24.0f)))
    {
        state.CanvasZoom = 1.0f;
    }
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::SliderFloat("UV Tiling", &state.UVTiling, 0.5f, 4.0f);
    if (EditorUtils::WarningIconButton("Reset Tiling", "Playback/RestartIcon", TEVector2(resetBtnW, 24.0f)))
    {
        state.UVTiling = 1.0f;
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    float previewW = (tex->GetWidth() > 0) ? (float)tex->GetWidth() : 256.0f;
    float previewH = (tex->GetHeight() > 0) ? (float)tex->GetHeight() : 256.0f;
    TEVector2 displaySize = TEVector2(previewW * state.CanvasZoom, previewH * state.CanvasZoom);

    TimeGUI::InvisibleButton("##TextureCanvas", displaySize);
    TEVector4 canvasRect = TimeGUI::GetItemRect();
    TEVector2 canvasPos(canvasRect.x, canvasRect.y);
    TimeGUIDrawList drawList = TimeGUI::GetDrawList();

    // Checkerboard Backdrop
    float tileSize = 16.0f;
    TEColor colDark(0.11f, 0.12f, 0.14f, 1.0f);
    TEColor colLight(0.17f, 0.19f, 0.22f, 1.0f);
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

    uintptr_t rendererID = (uintptr_t)tex->GetRendererID();
    if (rendererID != 0)
    {
        TEColor tintCol(state.ChannelR ? 1.0f : 0.0f, state.ChannelG ? 1.0f : 0.0f, state.ChannelB ? 1.0f : 0.0f,
                        state.ChannelA ? 1.0f : 0.0f);
        TimeGUITextureID texId = TECast<TimeGUITextureID>(rendererID);
        float tiling = Max(0.5f, state.UVTiling);
        float tileW = displaySize.x / tiling;
        float tileH = displaySize.y / tiling;
        TextureWrapMode wrapMode = tex->GetWrapMode();

        if (wrapMode == TextureWrapMode::ClampToEdge)
        {
            float mainW = Min(tileW, displaySize.x);
            float mainH = Min(tileH, displaySize.y);
            float mainU = Min(tiling, 1.0f);
            float mainV = Min(tiling, 1.0f);
            drawList.AddImage(texId, canvasPos, TEVector2(canvasPos.x + mainW, canvasPos.y + mainH),
                              TEVector2(0.0f, 0.0f), TEVector2(mainU, mainV), tintCol);
            if (mainW < displaySize.x)
            {
                drawList.AddImage(texId, TEVector2(canvasPos.x + mainW, canvasPos.y),
                                  TEVector2(canvasPos.x + displaySize.x, canvasPos.y + mainH), TEVector2(1.0f, 0.0f),
                                  TEVector2(1.0f, mainV), tintCol);
            }
            if (mainH < displaySize.y)
            {
                drawList.AddImage(texId, TEVector2(canvasPos.x, canvasPos.y + mainH),
                                  TEVector2(canvasPos.x + mainW, canvasPos.y + displaySize.y), TEVector2(0.0f, 1.0f),
                                  TEVector2(mainU, 1.0f), tintCol);
            }
            if (mainW < displaySize.x && mainH < displaySize.y)
            {
                drawList.AddImage(texId, TEVector2(canvasPos.x + mainW, canvasPos.y + mainH),
                                  TEVector2(canvasPos.x + displaySize.x, canvasPos.y + displaySize.y),
                                  TEVector2(1.0f, 1.0f), TEVector2(1.0f, 1.0f), tintCol);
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
                                      TEVector2(u1, v1), tintCol);
                }
            }
        }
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
                               TEVector2(cx + boxW * 0.5f, cy + boxH * 0.5f), TEColor(0.07f, 0.08f, 0.11f, 0.88f),
                               4.0f);
        drawList.AddText(TEVector2(cx - s1.x * 0.5f, cy - s1.y - 1.0f), line1, TEColor(0.90f, 0.37f, 0.35f, 1.0f));
        drawList.AddText(TEVector2(cx - s2.x * 0.5f, cy + 2.0f), line2, TEColor(0.84f, 0.51f, 0.47f, 0.92f));
    }

    drawList.AddRect(canvasPos, TEVector2(canvasPos.x + displaySize.x, canvasPos.y + displaySize.y),
                     TEColor(0.29f, 0.47f, 0.78f, 0.86f), 0.0f, 1.5f);

    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

static bool DrawTextureThumbnail(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min,
                                 const TEVector2 &max)
{
    TEMap<TEString, TERef<Texture>> &cache = GetTextureThumbCache();
    TERef<Texture> tex = nullptr;
    if (TERef<Texture> *found = cache.Find(assetPath))
    {
        tex = *found;
    }
    else
    {
        tex = CreateRef<Texture>(assetPath);
        cache[assetPath] = tex;
    }

    if (!tex || tex->GetRendererID() == 0)
        return false;

    dl.AddRectFilled(min, max, TEColor(0.09f, 0.10f, 0.13f, 1.0f), 4.0f);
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
    dl.AddImage(TECast<TimeGUITextureID>(tex->GetRendererID()), pMin, pMax, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f));
    return true;
}

static bool TextureCanImportExtension(const TEString &sourceExt)
{
    return sourceExt.Equals(".png", ESearchCase::IgnoreCase) || sourceExt.Equals(".jpg", ESearchCase::IgnoreCase) ||
           sourceExt.Equals(".jpeg", ESearchCase::IgnoreCase) || sourceExt.Equals(".tga", ESearchCase::IgnoreCase) ||
           sourceExt.Equals(".bmp", ESearchCase::IgnoreCase);
}

static void TextureInitImportConfig(AssetImportConfig &config)
{
    config.TextureFilterMode = 0; // Linear by default
    config.TextureWrapMode = 0;   // Repeat
    config.GenerateMipmaps = false;
    config.PremultipliedAlpha = false;
}

static void TextureDrawImportSettings(AssetImportConfig &config)
{
    static const TEArray<TEString> filterItems = {"Linear (Smooth / Bilinear)", "Nearest (Pixel Art / Point)"};
    TimeGUI::Combo("Filter Mode", &config.TextureFilterMode, filterItems);

    static const TEArray<TEString> wrapItems = {"Repeat", "Clamp To Edge", "Mirrored Repeat"};
    TimeGUI::Combo("Wrap Mode", &config.TextureWrapMode, wrapItems);

    TimeGUI::Checkbox("Generate Mipmaps", &config.GenerateMipmaps);
    TimeGUI::Checkbox("Premultiplied Alpha", &config.PremultipliedAlpha);
}

static void TextureContextMenu(const TEString &assetPath)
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

static AssetEditorDescriptorComponent BuildTexture2DEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "Texture2D";
    desc.Extension = ".teasset";
    desc.Category = "Textures";
    desc.Description = "2D texture asset with sampling & reimport settings";
    desc.SupportsReimport = true;
    desc.ImportExtensions = {".png", ".jpg", ".jpeg", ".tga", ".bmp"};
    desc.CanImportExtensionFn = &TextureCanImportExtension;
    desc.InitImportConfigFn = &TextureInitImportConfig;
    desc.DrawImportSettingsFn = &TextureDrawImportSettings;
    desc.ContextMenuFn = &TextureContextMenu;
    desc.DrawEditorFn = &DrawTextureEditor;
    desc.SaveFn = &SaveTextureTab;
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetTextureTabStates().Remove(assetPath); };
    desc.OnShutdownFn = []()
    {
        GetTextureTabStates().Clear();
        GetTextureThumbCache().Clear();
    };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/TextureIcon", min, max); };
    desc.DrawThumbnailFn = &DrawTextureThumbnail;
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(Texture2D, BuildTexture2DEditorDesc)
