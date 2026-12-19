#include "PreRequisites.h"
#include "FlipBookAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "TextureSerializer.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET_EDITOR(FlipBookAssetEditor)

void FlipBookAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/FlipBookIcon", min, max);
}

void FlipBookAssetEditor::LoadSpriteSheet(const TEString &sheetPath)
{
    m_SelectedSheetPath = sheetPath;
    m_LoadedSheet = nullptr;
    if (sheetPath.IsEmpty() || !TEFileSystem::Exists(sheetPath))
        return;

    auto sheet = CreateRef<SpriteSheet>();
    if (sheet->LoadFromFile(sheetPath))
    {
        if (sheet->GetSubFrames().IsEmpty())
            sheet->SliceGrid();
        m_LoadedSheet = sheet;
    }
}

void FlipBookAssetEditor::DrawEditor(EditorTab &tab)
{
    auto flipbook = DynamicCastRef<FlipBookAnimation>(tab.LoadedAsset);
    if (!flipbook)
    {
        flipbook = CreateRef<FlipBookAnimation>(tab.Title);
        if (TEFileSystem::Exists(tab.AssetPath))
            flipbook->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = flipbook;
    }

    if (!flipbook)
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.3f, 0.3f, 1.0f), "Failed to load FlipBook Animation asset.");
        return;
    }

    // Top Header & Save Button
    TimeGUI::TextColored(TEColor(0.95f, 0.65f, 0.35f, 1.0f), "FlipBook Animation: %s", flipbook->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.GetFilename().c_str());

    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 135.0f);
    if (EditorUtils::SuccessButton("Save (Ctrl+S)", TEVector2(120.0f, 24.0f)))
    {
        flipbook->SaveToFile(tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        TE_CORE_INFO("FlipBookAssetEditor: Saved '{0}'", tab.AssetPath.c_str());
    }

    TimeGUI::Separator();

    // Toolbar Settings
    float fps = flipbook->GetFramesPerSecond();
    TimeGUI::SetNextItemWidth(110.0f);
    if (TimeGUI::SliderFloat("FPS", &fps, 1.0f, 60.0f, "%.0f"))
    {
        flipbook->SetFramesPerSecond(fps);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::SameLine();
    int loopModeIdx = TECast<int>(flipbook->GetLoopMode());
    const char *loopNames[] = {"Looping", "Once", "PingPong"};
    TimeGUI::SetNextItemWidth(120.0f);
    if (TimeGUI::Combo("Loop Mode", &loopModeIdx, loopNames, 3))
    {
        flipbook->SetLoopMode(TECast<FlipBookLoopMode>(loopModeIdx));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::SameLine();
    TimeGUI::Text("Duration: %.2fs | Frames: %zu", flipbook->GetTotalDuration(), flipbook->GetFrameCount());

    TimeGUI::Separator();

    // Split Columns: Left = Viewport & UE5-style Event Sequencer, Right = SpriteSheet Grid Picker & Frame Inspector
    TimeGUI::Columns(2, "FlipBookSplitColumns", true);

    TimeGUI::BeginChild("FlipBookLeftPanel", TEVector2(0.0f, 0.0f), false);
    DrawPlaybackViewport(*flipbook);
    TimeGUI::Spacing();
    DrawEventSequencer(*flipbook, tab.AssetPath);
    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    TimeGUI::BeginChild("FlipBookRightPanel", TEVector2(0.0f, 0.0f), false);
    DrawSpriteSheetPickerAndInspector(*flipbook, tab.AssetPath);
    TimeGUI::EndChild();

    TimeGUI::Columns(1);
}

void FlipBookAssetEditor::DrawPlaybackViewport(FlipBookAnimation &flipbook)
{
    EditorUtils::DrawSectionHeader("Live Animation Preview");

    if (m_IsPlaying ? EditorUtils::WarningButton("Pause", TEVector2(64.0f, 24.0f))
                    : EditorUtils::SuccessButton("Play", TEVector2(64.0f, 24.0f)))
    {
        m_IsPlaying = !m_IsPlaying;
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("<< Prev", TEVector2(68.0f, 24.0f)) && flipbook.GetFrameCount() > 0)
    {
        m_IsPlaying = false;
        m_SelectedFrameIndex =
            (m_SelectedFrameIndex - 1 + TECast<int32>(flipbook.GetFrameCount())) % TECast<int32>(flipbook.GetFrameCount());
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Next >>", TEVector2(68.0f, 24.0f)) && flipbook.GetFrameCount() > 0)
    {
        m_IsPlaying = false;
        m_SelectedFrameIndex = (m_SelectedFrameIndex + 1) % TECast<int32>(flipbook.GetFrameCount());
    }

    size_t activeFrameIdx = 0;
    if (flipbook.GetFrameCount() > 0)
    {
        if (m_IsPlaying)
        {
            m_PlaybackTime += Clamp(TimeGUI::GetIO().DeltaTime, 0.001f, 0.05f);
            float totalDur = flipbook.GetTotalDuration();
            if (totalDur > 0.0f)
            {
                float wrapped = m_PlaybackTime;
                if (flipbook.GetLoopMode() == FlipBookLoopMode::Looping)
                {
                    while (wrapped >= totalDur)
                        wrapped -= totalDur;
                }
                else if (wrapped > totalDur)
                {
                    wrapped = totalDur;
                }

                float accum = 0.0f;
                for (size_t f = 0; f < flipbook.GetFrameCount(); ++f)
                {
                    const auto *fr = flipbook.GetFrame(f);
                    accum += fr->Duration;
                    if (wrapped <= accum || f == flipbook.GetFrameCount() - 1)
                    {
                        activeFrameIdx = f;
                        break;
                    }
                }
            }
        }
        else
        {
            activeFrameIdx = TECast<size_t>(Max(0, Min(m_SelectedFrameIndex, TECast<int32>(flipbook.GetFrameCount() - 1))));
        }
    }

    TimeGUI::SameLine();
    TimeGUI::TextDisabled("Frame %zu / %zu", flipbook.GetFrameCount() > 0 ? activeFrameIdx + 1 : 0,
                          flipbook.GetFrameCount());

    TimeGUI::BeginChild("FlipBookCanvasBox", TEVector2(0.0f, 220.0f), true);
    if (flipbook.GetFrameCount() > 0)
    {
        const auto *curFrame = flipbook.GetFrame(activeFrameIdx);
        if (curFrame)
        {
            TERef<Texture> tex = m_LoadedSheet ? m_LoadedSheet->GetTexture() : nullptr;
            if (!tex && !curFrame->TexturePath.IsEmpty() && curFrame->TexturePath.EndsWith(".tetexture"))
            {
                if (m_CachedPreviewTexPath != curFrame->TexturePath)
                {
                    m_CachedPreviewTexPath = curFrame->TexturePath;
                    m_CachedPreviewTex = CreateRef<Texture>();
                    TextureSerializer ser(m_CachedPreviewTex);
                    if (!ser.Deserialize(curFrame->TexturePath))
                        m_CachedPreviewTex = nullptr;
                }
                tex = m_CachedPreviewTex;
            }

            TEVector2 avail = TimeGUI::GetContentRegionAvail();
            if (tex && tex->GetRendererID() != 0)
            {
                float boxSz = Min(avail.x - 16.0f, avail.y - 36.0f);
                boxSz = Max(64.0f, boxSz);
                TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + (avail.x - boxSz) * 0.5f);
                TimeGUI::Image((void *)(uintptr_t)tex->GetRendererID(), TEVector2(boxSz, boxSz),
                               TEVector2(curFrame->UVRect.x, curFrame->UVRect.y),
                               TEVector2(curFrame->UVRect.z, curFrame->UVRect.w));
            }
            else
            {
                TimeGUI::Text("UV: (%.2f, %.2f) -> (%.2f, %.2f)", curFrame->UVRect.x, curFrame->UVRect.y,
                              curFrame->UVRect.z, curFrame->UVRect.w);
            }

            if (!curFrame->EventTrigger.IsEmpty())
            {
                TimeGUI::TextColored(TEColor(1.0f, 0.55f, 0.2f, 1.0f), "Notify Event: %s",
                                     curFrame->EventTrigger.c_str());
            }
        }
    }
    else
    {
        TimeGUI::TextDisabled("Select a .tespritesheet on the right and click grid cells to build frames.");
    }
    TimeGUI::EndChild();
}

void FlipBookAssetEditor::DrawEventSequencer(FlipBookAnimation &flipbook, const TEString &assetPath)
{
    EditorUtils::DrawSectionHeader("Animation Sequencer & Event Notifies");

    if (flipbook.GetFrameCount() == 0)
    {
        TimeGUI::TextDisabled("No frames in sequence yet.");
        return;
    }

    TimeGUI::BeginChild("FlipBookSequencerStrip", TEVector2(0.0f, 130.0f), true,
                        TimeGUI::TimeGUIWindowFlags_HorizontalScrollbar);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    for (size_t i = 0; i < flipbook.GetFrameCount(); ++i)
    {
        const auto *fr = flipbook.GetFrame(i);
        bool isSelected = (m_SelectedFrameIndex == TECast<int32>(i));
        TimeGUI::PushID(TECast<int>(i));

        if (i > 0)
            TimeGUI::SameLine();

        TEVector2 p0 = TimeGUI::GetCursorScreenPos();
        const float cellW = 54.0f;
        const float cellH = 72.0f;
        TEVector2 p1(p0.x + cellW, p0.y + cellH);

        if (TimeGUI::InvisibleButton("##SeqCell", TEVector2(cellW, cellH)))
        {
            m_SelectedFrameIndex = TECast<int32>(i);
            m_IsPlaying = false;
        }

        unsigned int bg = isSelected ? TIMEGUI_COL32(45, 95, 155, 255) : TIMEGUI_COL32(28, 32, 42, 255);
        unsigned int border = isSelected ? TIMEGUI_COL32(95, 195, 255, 255) : TIMEGUI_COL32(60, 68, 84, 255);
        dl.AddRectFilled(p0, p1, bg, 4.0f);
        dl.AddRect(p0, p1, border, 4.0f, 0, isSelected ? 2.0f : 1.0f);

        TEString idxLbl = TEString::Format("#%zu", i + 1);
        dl.AddText(TEVector2(p0.x + 6.0f, p0.y + 6.0f), 0xFFFFFFFF, idxLbl.c_str());

        TEString durLbl = TEString::Format("%.2fs", fr->Duration);
        dl.AddText(TEVector2(p0.x + 6.0f, p0.y + 24.0f), TIMEGUI_COL32(170, 180, 195, 255), durLbl.c_str());

        // Event Notify diamond marker track at bottom of sequencer cell
        if (!fr->EventTrigger.IsEmpty())
        {
            TEVector2 c(p0.x + cellW * 0.5f, p0.y + 52.0f);
            dl.AddQuadFilled(TEVector2(c.x, c.y - 6.0f), TEVector2(c.x + 6.0f, c.y),
                             TEVector2(c.x, c.y + 6.0f), TEVector2(c.x - 6.0f, c.y),
                             TIMEGUI_COL32(255, 155, 40, 255));
            TEString evShort = fr->EventTrigger.Length() > 7 ? fr->EventTrigger.Mid(0, 6) + "." : fr->EventTrigger;
            dl.AddText(TEVector2(p0.x + 4.0f, p0.y + 58.0f), TIMEGUI_COL32(255, 200, 110, 255), evShort.c_str());
        }

        TimeGUI::PopID();
    }

    TimeGUI::EndChild();

    // Quick Event Declare Bar for the active frame
    if (m_SelectedFrameIndex >= 0 && m_SelectedFrameIndex < TECast<int32>(flipbook.GetFrameCount()))
    {
        FlipBookFrame *sel = flipbook.GetFrame(TECast<size_t>(m_SelectedFrameIndex));
        if (sel)
        {
            TimeGUI::Text("Frame #%d Notify:", m_SelectedFrameIndex + 1);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(Max(120.0f, TimeGUI::GetContentRegionAvail().x - 10.0f));
            if (TimeGUI::InputTextWithHint("##SeqEvent", "Gameplay event (e.g. Footstep, HitboxOn)", sel->EventTrigger))
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
    }
}

void FlipBookAssetEditor::DrawSpriteSheetPickerAndInspector(FlipBookAnimation &flipbook, const TEString &assetPath)
{
    EditorUtils::DrawSectionHeader("Source SpriteSheet (.tespritesheet)");

    TEString assetDir = Project::GetAssetDirectory();
    TEString previewName = m_SelectedSheetPath.IsEmpty() ? "[Select .tespritesheet]" : m_SelectedSheetPath.GetFilename();

    const float availW = TimeGUI::GetContentRegionAvail().x;
    TimeGUI::SetNextItemWidth(Max(140.0f, availW - 36.0f));
    if (TimeGUI::BeginCombo("##SourceSpriteSheet", previewName.c_str()))
    {
        if (TimeGUI::Selectable("[None]", m_SelectedSheetPath.IsEmpty()))
            LoadSpriteSheet("");

        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> sheets = TEFileSystem::GetFiles(assetDir, ".tespritesheet", true);
            for (const auto &sheetPath : sheets)
            {
                bool isSelected = (m_SelectedSheetPath == sheetPath);
                if (TimeGUI::Selectable(sheetPath.GetFilename().c_str(), isSelected))
                {
                    LoadSpriteSheet(sheetPath);
                    if (m_LoadedSheet && flipbook.GetFrameCount() == 0)
                    {
                        float frameDur = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
                        for (const auto &sub : m_LoadedSheet->GetSubFrames())
                        {
                            FlipBookFrame f;
                            f.TextureHandle = m_LoadedSheet->GetTextureHandle();
                            f.TexturePath = m_LoadedSheet->GetTexturePath();
                            f.UVRect = TEVector4(sub.U0, sub.V0, sub.U1, sub.V1);
                            f.Duration = frameDur;
                            flipbook.AddFrame(f);
                        }
                        m_SelectedFrameIndex = 0;
                        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
                    }
                }
            }
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("...##BrowseSheet", TEVector2(28.0f, 0.0f)))
    {
        EditorUtils::FileBrowserConfig cfg;
        cfg.Title = "Select SpriteSheet (.tespritesheet)";
        cfg.ActionButtonText = "Select";
        cfg.InitialDirectory = assetDir;
        cfg.FilterExtension = ".tespritesheet";
        cfg.AllowFilenameInput = false;
        EditorUtils::OpenFileBrowser(cfg, [this, &flipbook, assetPath](const TEString &selected) {
            LoadSpriteSheet(selected);
            if (m_LoadedSheet && flipbook.GetFrameCount() == 0)
            {
                float frameDur = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
                for (const auto &sub : m_LoadedSheet->GetSubFrames())
                {
                    FlipBookFrame f;
                    f.TextureHandle = m_LoadedSheet->GetTextureHandle();
                    f.TexturePath = m_LoadedSheet->GetTexturePath();
                    f.UVRect = TEVector4(sub.U0, sub.V0, sub.U1, sub.V1);
                    f.Duration = frameDur;
                    flipbook.AddFrame(f);
                }
                m_SelectedFrameIndex = 0;
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        });
    }

    if (m_LoadedSheet)
    {
        const auto &subs = m_LoadedSheet->GetSubFrames();
        if (EditorUtils::SuccessButton("Select All Serial", TEVector2(140.0f, 22.0f)))
        {
            flipbook.ClearFrames();
            float frameDur = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
            for (const auto &sub : subs)
            {
                FlipBookFrame f;
                f.TextureHandle = m_LoadedSheet->GetTextureHandle();
                f.TexturePath = m_LoadedSheet->GetTexturePath();
                f.UVRect = TEVector4(sub.U0, sub.V0, sub.U1, sub.V1);
                f.Duration = frameDur;
                flipbook.AddFrame(f);
            }
            m_SelectedFrameIndex = 0;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        TimeGUI::SameLine();
        if (EditorUtils::DangerButton("Clear Frames", TEVector2(110.0f, 22.0f)))
        {
            flipbook.ClearFrames();
            m_SelectedFrameIndex = 0;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }

        EditorUtils::DrawSectionHeader("Click Grid Cells to Append Frames");
        TimeGUI::BeginChild("SpriteSheetGridCells", TEVector2(0.0f, 165.0f), true);
        TERef<Texture> sheetTex = m_LoadedSheet->GetTexture();
        const float cellSize = 48.0f;
        const int cols = Max(1, TECast<int>(TimeGUI::GetContentRegionAvail().x / (cellSize + 8.0f)));
        for (size_t i = 0; i < subs.Size(); ++i)
        {
            if (i % cols != 0)
                TimeGUI::SameLine();
            const auto &sub = subs[i];
            TimeGUI::PushID(TECast<int>(i));
            bool clicked = false;
            if (sheetTex && sheetTex->GetRendererID() != 0)
            {
                clicked = TimeGUI::ImageButton("##SubCell", (void *)(uintptr_t)sheetTex->GetRendererID(),
                                               TEVector2(cellSize, cellSize), TEVector2(sub.U0, sub.V0),
                                               TEVector2(sub.U1, sub.V1));
            }
            else
            {
                TEString lbl = TEString::Format("#%zu", i + 1);
                clicked = TimeGUI::Button(lbl.c_str(), TEVector2(cellSize, cellSize));
            }
            if (clicked)
            {
                FlipBookFrame f;
                f.TextureHandle = m_LoadedSheet->GetTextureHandle();
                f.TexturePath = m_LoadedSheet->GetTexturePath();
                f.UVRect = TEVector4(sub.U0, sub.V0, sub.U1, sub.V1);
                f.Duration = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
                flipbook.AddFrame(f);
                m_SelectedFrameIndex = TECast<int32>(flipbook.GetFrameCount() - 1);
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
            TimeGUI::PopID();
        }
        TimeGUI::EndChild();
    }

    EditorUtils::DrawSectionHeader("Selected Frame Properties");
    if (flipbook.GetFrameCount() > 0 && m_SelectedFrameIndex >= 0 &&
        m_SelectedFrameIndex < TECast<int32>(flipbook.GetFrameCount()))
    {
        FlipBookFrame *selectedFrame = flipbook.GetFrame(TECast<size_t>(m_SelectedFrameIndex));
        if (selectedFrame)
        {
            TimeGUI::Text("Editing Frame #%d", m_SelectedFrameIndex + 1);
            if (TimeGUI::DragFloat("Duration (s)", &selectedFrame->Duration, 0.01f, 0.01f, 5.0f, "%.2fs"))
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);

            if (TimeGUI::InputText("Event Trigger", selectedFrame->EventTrigger))
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);

            if (EditorUtils::DangerButton("Remove Frame", TEVector2(120.0f, 22.0f)))
            {
                flipbook.RemoveFrame(TECast<size_t>(m_SelectedFrameIndex));
                if (m_SelectedFrameIndex >= TECast<int32>(flipbook.GetFrameCount()) && m_SelectedFrameIndex > 0)
                    m_SelectedFrameIndex--;
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        }
    }
    else
    {
        TimeGUI::TextDisabled("No frame selected.");
    }
}
