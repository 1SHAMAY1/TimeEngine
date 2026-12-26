#include "PreRequisites.h"
#include "FontAssetEditor.hpp"
#include "FontAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

void FontAssetEditor::DrawEditor(EditorTab &tab)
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

    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "FontAsset: %s", fontAsset->Name.c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(Pixel Size: %.1f | Line Height: %.1f | Ascent: %.1f | Descent: %.1f)",
                          fontAsset->PixelSize, fontAsset->LineHeight, fontAsset->Ascent, fontAsset->Descent);

    TimeGUI::Separator();

    FontTabState &state = m_TabStates[tab.AssetPath];
    if (!state.Initialized)
    {
        state.Initialized = true;
        state.RebakePixelSize = fontAsset->PixelSize > 0.0f ? fontAsset->PixelSize : 32.0f;
        state.RenameStyleBuf = fontAsset->ActiveStyle;
    }

    // Row 1: Save Font
    if (EditorUtils::SuccessIconButton("Save Font", "UI/SaveIcon"))
    {
        if (AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        }
    }

    // Row 2: Styles (Dropdown + Rename + Delete + Empty Add)
    TEArray<TEString> styleNames = fontAsset->GetStyleNames();
    TimeGUI::SetNextItemWidth(130.0f);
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
    TimeGUI::SameLine();
    if (state.RenameStyleBuf.IsEmpty())
        state.RenameStyleBuf = fontAsset->ActiveStyle;
    TimeGUI::SetNextItemWidth(110.0f);
    TimeGUI::InputTextWithHint("##RenameStyleInput", "Rename...", state.RenameStyleBuf);
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryButton("Rename"))
    {
        if (fontAsset->RenameStyle(fontAsset->ActiveStyle, state.RenameStyleBuf))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    if (styleNames.Num() > 1)
    {
        TimeGUI::SameLine();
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
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(110.0f);
    TimeGUI::InputTextWithHint("##NewStyleName", "New style...", state.NewStyleName);
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Add", "UI/AddIcon"))
    {
        if (fontAsset->AddStyle(state.NewStyleName, "", state.RebakePixelSize))
        {
            state.NewStyleName = "";
            state.RenameStyleBuf = fontAsset->ActiveStyle;
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    // Row 3: Source TTF & Bake
    TimeGUI::Text("Source TTF: %s", fontAsset->SourcePath.IsEmpty() ? "(None)" : fontAsset->SourcePath.c_str());
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Select TTF File...", "Assets/Core/FolderIcon"))
    {
        TEString ttfPath = PlatformUtils::OpenFile("Font Files (*.ttf;*.otf)\0*.ttf;*.otf\0");
        if (!ttfPath.IsEmpty())
        {
            fontAsset->BakeFromTTF(ttfPath, state.RebakePixelSize);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("Size:");
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Target glyph pixel size. Click 'Rebake Atlas' to apply.");
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(78.0f);
    TimeGUI::DragFloat("##PixelSize", &state.RebakePixelSize, 1.0f, 12.0f, 128.0f, "%.0f px");
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Applies on 'Rebake Atlas'.");
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Rebake Atlas", "Playback/RestartIcon"))
    {
        if (!fontAsset->SourcePath.IsEmpty())
        {
            fontAsset->BakeFromTTF(fontAsset->SourcePath, state.RebakePixelSize);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }
    if (Abs(state.RebakePixelSize - fontAsset->PixelSize) > 0.25f)
    {
        TimeGUI::TextDisabled(
            "Pending bake size: %.0f px (currently baked at %.0f px) — click 'Rebake Atlas' to apply.",
            state.RebakePixelSize, fontAsset->PixelSize);
    }

    TimeGUI::Separator();

    // Main Area: 2 Columns (Left = Live Preview, Right = Glyph Atlas)
    TimeGUI::Columns(2, "FontEditorColumns", true);

    TimeGUI::Text("Live Typography Preview:");
    TimeGUI::SetNextItemWidth(-1.0f);
    TimeGUI::InputText("##SampleText", state.SampleText);
    TimeGUI::SliderFloat("Scale", &state.TestScale, 0.5f, 3.0f, "%.2fx");
    TEVector2 textSize = fontAsset->MeasureString(state.SampleText, state.TestScale);
    TimeGUI::TextDisabled("Measured Bounds: %.1f x %.1f px", textSize.x, textSize.y);

    TimeGUI::BeginChild("FontTypographyPreview", TEVector2(0.0f, 0.0f), true);
    TEVector2 canvasP0 = TimeGUI::GetCursorScreenPos();
    float32 availW = TimeGUI::GetContentRegionAvail().x;
    float32 wrapLimit = canvasP0.x + Max(60.0f, availW - 10.0f);
    float32 lineStep = Max(12.0f, fontAsset->LineHeight) * state.TestScale;
    float32 maxY = canvasP0.y + 180.0f;

    auto atlasTex = fontAsset->GetAtlasTexture();
    if (atlasTex && atlasTex->GetRendererID() != 0)
    {
        TimeGUITextureID texId = (TimeGUITextureID)(intptr_t)atlasTex->GetRendererID();
        TimeGUIDrawList drawList = TimeGUI::GetWindowDrawList();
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
            {
                cursorX += fontAsset->GetKerning(prevChar, curChar) * state.TestScale;
            }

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
                                  TEVector2(glyph.UV.z, glyph.UV.w), TIMEGUI_COL32(255, 255, 255, 255));

                cursorX += glyph.AdvanceX * state.TestScale;
                if (y1 + 12.0f > maxY)
                    maxY = y1 + 12.0f;
            }
            prevChar = curChar;
        }
    }
    else
    {
        TimeGUI::TextDisabled("(No Atlas Generated - select a TTF file to bake)");
    }
    TimeGUI::Dummy(TEVector2(Max(10.0f, availW - 4.0f), maxY - canvasP0.y));
    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    TimeGUI::Text("Glyph Atlas Texture (%u x %u):", fontAsset->AtlasWidth, fontAsset->AtlasHeight);
    if (atlasTex && atlasTex->GetRendererID() != 0)
    {
        TimeGUITextureID texId = (TimeGUITextureID)(intptr_t)atlasTex->GetRendererID();
        float32 atlasAvailW = TimeGUI::GetContentRegionAvail().x;
        float32 previewH = atlasAvailW * (TECast<float32>(fontAsset->AtlasHeight) / TECast<float32>(fontAsset->AtlasWidth));
        TimeGUI::Image(texId, TEVector2(atlasAvailW, previewH), TEVector2(0, 0), TEVector2(1, 1));
    }
    else
    {
        TimeGUI::TextDisabled("(No Atlas Generated - select a TTF file to bake)");
    }

    TimeGUI::Columns(1);
}

void FontAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/FontIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float h = max.y - min.y;
    float pad = w * 0.12f;

    // Card background in Crimson / Rose
    dl.AddRectFilled(min, max, TIMEGUI_COL32(210, 50, 80, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(35, 20, 28, 255), 2.0f);

    // Bold Typography 'A'
    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;
    dl.AddTriangleFilled(TEVector2(cx, iMin.y + 4.0f), TEVector2(iMin.x + 4.0f, iMax.y - 4.0f),
                         TEVector2(iMax.x - 4.0f, iMax.y - 4.0f), TIMEGUI_COL32(255, 120, 150, 255));
    dl.AddTriangleFilled(TEVector2(cx, iMin.y + 10.0f), TEVector2(cx - 3.0f, cy + 3.0f),
                         TEVector2(cx + 3.0f, cy + 3.0f), TIMEGUI_COL32(35, 20, 28, 255));
    */
}

void FontAssetEditor::DrawImportSettings(AssetImportConfig &config)
{
    TimeGUI::DragFloat("Font Size (px)", &config.FontSize, 1.0f, 8.0f, 128.0f);

    int atlasIdx = 1;
    if (config.AtlasWidth == 512)
        atlasIdx = 0;
    else if (config.AtlasWidth == 2048)
        atlasIdx = 2;

    const char *atlasOptions[] = {"512 x 512", "1024 x 1024", "2048 x 2048"};
    if (TimeGUI::Combo("Atlas Size", &atlasIdx, atlasOptions, 3))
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
}

TE_REGISTER_ASSET_EDITOR(FontAssetEditor);
