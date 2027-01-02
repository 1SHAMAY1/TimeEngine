#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "FontAsset.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

struct FontTabState
{
    TEString SampleText = "This is how your font looks in the game, number like this : 0123456789";
    float TestScale = 1.0f;
    float RebakePixelSize = 32.0f;
    TEString NewStyleName;
    TEString RenameStyleBuf;
    bool Initialized = false;
};

static TEMap<TEString, FontTabState> &GetFontTabStates()
{
    static TEMap<TEString, FontTabState> s_TabStates;
    return s_TabStates;
}

static void DrawFontEditor(AssetEditorTabComponent &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    FontAsset *fontAsset = world.GetData<FontAsset>(tab.LoadedAssetHandle);
    if (!fontAsset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "Font");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "Font", tab.AssetPath.GetStem(),
                                           tab.AssetPath);
        fontAsset = world.GetData<FontAsset>(tab.LoadedAssetHandle);
    }
    if (!fontAsset)
        return;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), TEString::Format("FontAsset: %s", fontAsset->Name.c_str()));
    TimeGUI::TextMuted(TEString::Format("(Pixel Size: %.1f | Line Height: %.1f | Ascent: %.1f | Descent: %.1f)",
                                        fontAsset->PixelSize, fontAsset->LineHeight, fontAsset->Ascent,
                                        fontAsset->Descent));
    TimeGUI::EndRow();

    TimeGUI::Separator();

    FontTabState &state = GetFontTabStates()[tab.AssetPath];
    if (!state.Initialized)
    {
        state.Initialized = true;
        state.RebakePixelSize = fontAsset->PixelSize > 0.0f ? fontAsset->PixelSize : 32.0f;
        state.RenameStyleBuf = fontAsset->ActiveStyle;
    }

    if (EditorUtils::SuccessIconButton("Save Font", "UI/SaveIcon"))
    {
        if (AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    TEArray<TEString> styleNames = fontAsset->GetStyleNames();
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::BeginCombo("##FontStyle", fontAsset->ActiveStyle.c_str()))
    {
        for (size_t i = 0; i < styleNames.Num(); ++i)
        {
            bool isSelected = (styleNames[i] == fontAsset->ActiveStyle);
            if (TimeGUI::Selectable(styleNames[i].c_str(), isSelected))
            {
                fontAsset->SetActiveStyle(styleNames[i]);
                state.RebakePixelSize = fontAsset->PixelSize;
                state.RenameStyleBuf = fontAsset->ActiveStyle;
            }
        }
        TimeGUI::EndCombo();
    }
    if (state.RenameStyleBuf.IsEmpty())
        state.RenameStyleBuf = fontAsset->ActiveStyle;
    TimeGUI::InputText("##RenameStyleInput", state.RenameStyleBuf, "Rename...");
    if (EditorUtils::PrimaryButton("Rename"))
    {
        if (fontAsset->RenameStyle(fontAsset->ActiveStyle, state.RenameStyleBuf))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    if (styleNames.Num() > 1)
    {
        if (EditorUtils::DangerIconButton("Delete", "UI/DeleteIcon"))
        {
            if (fontAsset->RemoveStyle(fontAsset->ActiveStyle))
            {
                state.RebakePixelSize = fontAsset->PixelSize;
                state.RenameStyleBuf = fontAsset->ActiveStyle;
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
        }
    }
    TimeGUI::InputText("##NewStyleName", state.NewStyleName, "New style...");
    if (EditorUtils::SuccessIconButton("Add", "UI/AddIcon"))
    {
        if (fontAsset->AddStyle(state.NewStyleName, "", state.RebakePixelSize))
        {
            state.NewStyleName = "";
            state.RenameStyleBuf = fontAsset->ActiveStyle;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text(
        TEString::Format("Source TTF: %s", fontAsset->SourcePath.IsEmpty() ? "(None)" : fontAsset->SourcePath.c_str()));
    if (EditorUtils::PrimaryIconButton("Select TTF File...", "Assets/Core/FolderIcon"))
    {
        TEString ttfPath = PlatformUtils::OpenFile("Font Files (*.ttf;*.otf)\0*.ttf;*.otf\0");
        if (!ttfPath.IsEmpty())
        {
            fontAsset->BakeFromTTF(ttfPath, state.RebakePixelSize);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    TimeGUI::TextMuted("Size:");
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Target glyph pixel size. Click 'Rebake Atlas' to apply.");
    TimeGUI::DragFloat("##PixelSize", &state.RebakePixelSize, 1.0f, 12.0f, 128.0f);
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Applies on 'Rebake Atlas'.");
    if (EditorUtils::PrimaryIconButton("Rebake Atlas", "Playback/RestartIcon"))
    {
        if (!fontAsset->SourcePath.IsEmpty())
        {
            fontAsset->BakeFromTTF(fontAsset->SourcePath, state.RebakePixelSize);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    TimeGUI::EndRow();
    if (Abs(state.RebakePixelSize - fontAsset->PixelSize) > 0.25f)
    {
        TimeGUI::TextMuted(
            TEString::Format("Pending bake size: %.0f px (currently baked at %.0f px) — click 'Rebake Atlas' to apply.",
                             state.RebakePixelSize, fontAsset->PixelSize));
    }

    TimeGUI::Separator();

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 halfW = Max(200.0f, avail.x * 0.5f - 6.0f);
    TimeGUI::BeginRow(8.0f);
    TimeGUI::BeginPanel("FontLeftColumn", TEVector2(halfW, avail.y), false);

    TimeGUI::Text("Live Typography Preview:");
    TimeGUI::InputText("##SampleText", state.SampleText);
    TimeGUI::SliderFloat("Scale", &state.TestScale, 0.5f, 3.0f, "%.2fx");
    TEVector2 textSize = fontAsset->MeasureString(state.SampleText, state.TestScale);
    TimeGUI::TextMuted(TEString::Format("Measured Bounds: %.1f x %.1f px", textSize.x, textSize.y));

    TimeGUI::BeginPanel("FontTypographyPreview", TEVector2(0.0f, 0.0f), true);
    float32 availW = TimeGUI::GetAvailableRegion().x;
    TimeGUI::Spacer(TEVector2(Max(10.0f, availW - 4.0f), 180.0f));
    TEVector4 previewRect = TimeGUI::GetItemRect();
    TEVector2 canvasP0(previewRect.x, previewRect.y);
    float32 wrapLimit = canvasP0.x + Max(60.0f, availW - 10.0f);
    float32 lineStep = Max(12.0f, fontAsset->LineHeight) * state.TestScale;

    auto atlasTex = fontAsset->GetAtlasTexture();
    if (atlasTex && atlasTex->GetRendererID() != 0)
    {
        TimeGUITextureID texId = TECast<TimeGUITextureID>(atlasTex->GetRendererID());
        TimeGUIDrawList drawList = TimeGUI::GetDrawList();
        float32 cursorX = canvasP0.x + 10.0f;
        float32 cursorY = canvasP0.y + 12.0f + fontAsset->Ascent * state.TestScale;
        TEString prevChar = "";

        TEString sampleText(state.SampleText);
        for (size_t i = 0; i < sampleText.Len(); ++i)
        {
            char ch = sampleText.c_str()[i];
            if (ch == '\n')
            {
                cursorX = canvasP0.x + 10.0f;
                cursorY += lineStep;
                prevChar = "";
                continue;
            }

            TEString curChar(&ch, 1);
            if (!prevChar.IsEmpty())
                cursorX += fontAsset->GetKerning(prevChar, curChar) * state.TestScale;

            FontGlyph glyph;
            if (fontAsset->GetGlyph(curChar, glyph))
            {
                if (ch != ' ' && (i == 0 || sampleText.c_str()[i - 1] == ' ' || sampleText.c_str()[i - 1] == '\n'))
                {
                    float wordW = 0.0f;
                    for (size_t j = i; j < sampleText.Len(); ++j)
                    {
                        char wch = sampleText.c_str()[j];
                        if (wch == ' ' || wch == '\n')
                            break;
                        TEString wStr(&wch, 1);
                        FontGlyph wg;
                        if (fontAsset->GetGlyph(wStr, wg))
                            wordW += wg.AdvanceX * state.TestScale;
                    }
                    if (cursorX > canvasP0.x + 10.0f && cursorX + wordW > wrapLimit)
                    {
                        cursorX = canvasP0.x + 10.0f;
                        cursorY += lineStep;
                        prevChar = "";
                    }
                }
                else if (cursorX > canvasP0.x + 10.0f && cursorX + glyph.AdvanceX * state.TestScale > wrapLimit)
                {
                    cursorX = canvasP0.x + 10.0f;
                    cursorY += lineStep;
                    prevChar = "";
                }

                float x0 = cursorX + glyph.BearingX * state.TestScale;
                float y0 = cursorY + glyph.BearingY * state.TestScale;
                float x1 = x0 + glyph.Width * state.TestScale;
                float y1 = y0 + glyph.Height * state.TestScale;

                drawList.AddImage(texId, TEVector2(x0, y0), TEVector2(x1, y1), TEVector2(glyph.UV.x, glyph.UV.y),
                                  TEVector2(glyph.UV.z, glyph.UV.w), TEColor::White());

                cursorX += glyph.AdvanceX * state.TestScale;
            }
            prevChar = curChar;
        }
    }
    else
    {
        TimeGUI::TextMuted("(No Atlas Generated - select a TTF file to bake)");
    }
    TimeGUI::EndPanel();
    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("FontRightColumn", TEVector2(0.0f, avail.y), false);
    TimeGUI::Text(TEString::Format("Glyph Atlas Texture (%u x %u):", fontAsset->AtlasWidth, fontAsset->AtlasHeight));
    if (atlasTex && atlasTex->GetRendererID() != 0)
    {
        TimeGUITextureID texId = TECast<TimeGUITextureID>(atlasTex->GetRendererID());
        float32 atlasAvailW = TimeGUI::GetAvailableRegion().x;
        float32 previewH =
            atlasAvailW * (TECast<float32>(fontAsset->AtlasHeight) / TECast<float32>(fontAsset->AtlasWidth));
        TimeGUI::Image(texId, TEVector2(atlasAvailW, previewH), TEVector2(0, 0), TEVector2(1, 1));
    }
    else
    {
        TimeGUI::TextMuted("(No Atlas Generated - select a TTF file to bake)");
    }
    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

static AssetEditorDescriptorComponent BuildFontEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "Font";
    desc.Category = "UI";
    desc.Description = "Baked typography glyph atlas asset";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.SupportsReimport = true;
    desc.ImportExtensions = {".ttf", ".otf"};
    desc.CanImportExtensionFn = [](const TEString &sourceExt)
    { return sourceExt.Equals(".ttf", ESearchCase::IgnoreCase) || sourceExt.Equals(".otf", ESearchCase::IgnoreCase); };
    desc.InitImportConfigFn = [](AssetImportConfig &config)
    {
        config.FontSize = 32.0f;
        config.AtlasWidth = 1024;
        config.AtlasHeight = 1024;
    };
    desc.DrawImportSettingsFn = [](AssetImportConfig &config)
    {
        TimeGUI::DragFloat("Font Size (px)", &config.FontSize, 1.0f, 8.0f, 128.0f);

        int atlasIdx = 1;
        if (config.AtlasWidth == 512)
            atlasIdx = 0;
        else if (config.AtlasWidth == 2048)
            atlasIdx = 2;

        const TEArray<TEString> atlasOptions = {"512 x 512", "1024 x 1024", "2048 x 2048"};
        if (TimeGUI::Combo("Atlas Size", &atlasIdx, atlasOptions))
        {
            if (atlasIdx == 0)
            {
                config.AtlasWidth = 512;
                config.AtlasHeight = 512;
            }
            else if (atlasIdx == 1)
            {
                config.AtlasWidth = 1024;
                config.AtlasHeight = 1024;
            }
            else
            {
                config.AtlasWidth = 2048;
                config.AtlasHeight = 2048;
            }
        }
    };
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString { return "Font: " + name + "\n"; };
    desc.DrawEditorFn = &DrawFontEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab) -> bool
    {
        if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
            return false;
        if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetFontTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/FontIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(Font, BuildFontEditorDesc)
