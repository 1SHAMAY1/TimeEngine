#include "PreRequisites.h"
#include "FlipBookAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "Log.h"

TE_REGISTER_ASSET_EDITOR(FlipBookAssetEditor)

void FlipBookAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/FlipBookIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Card background in Coral/Orange
    dl.AddRectFilled(min, max, TIMEGUI_COL32(230, 95, 45, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(32, 20, 16, 255), 2.0f);

    // Filmstrip / Flipbook Page representation
    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;
    dl.AddRectFilled(TEVector2(cx - 8.0f, cy - 8.0f), TEVector2(cx + 8.0f, cy + 8.0f), TIMEGUI_COL32(255, 140, 80, 255), 2.0f);
    */
}

void FlipBookAssetEditor::DrawEditor(EditorTab &tab)
{
    auto flipbook = DynamicCastRef<FlipBookAnimation>(tab.LoadedAsset);
    if (!flipbook)
    {
        flipbook = CreateRef<FlipBookAnimation>(tab.Title);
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
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.c_str());

    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 110.0f);
    if (EditorUtils::SuccessButton("Save Asset", TEVector2(95.0f, 24.0f)))
    {
        flipbook->SaveToFile(tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        TE_CORE_INFO("FlipBookAssetEditor: Saved '{0}'", tab.AssetPath.c_str());
    }

    TimeGUI::Separator();

    // Toolbar Settings
    float fps = flipbook->GetFramesPerSecond();
    TimeGUI::SetNextItemWidth(100.0f);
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
    TimeGUI::Text("Total Duration: %.2fs | Frames: %zu", flipbook->GetTotalDuration(), flipbook->GetFrameCount());

    TimeGUI::Separator();

    // Split Columns: Left = Viewport & Timeline, Right = Source Texture & Frame Configuration
    TimeGUI::Columns(2, "FlipBookSplitColumns", true);

    // Left Column
    TimeGUI::BeginChild("FlipBookLeftPanel", TEVector2(0.0f, 0.0f), false);
    DrawPlaybackViewport(*flipbook);
    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    // Right Column
    TimeGUI::BeginChild("FlipBookRightPanel", TEVector2(0.0f, 0.0f), false);
    DrawFrameTimelineAndProperties(*flipbook, tab.AssetPath);
    TimeGUI::EndChild();

    TimeGUI::Columns(1);
}

void FlipBookAssetEditor::DrawPlaybackViewport(FlipBookAnimation &flipbook)
{
    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Live Animation Preview");
    TimeGUI::Separator();

    // Playback buttons
    if (m_IsPlaying ? EditorUtils::WarningButton("Pause", TEVector2(60.0f, 24.0f)) : EditorUtils::SuccessButton("Play", TEVector2(60.0f, 24.0f)))
    {
        m_IsPlaying = !m_IsPlaying;
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("<< Prev", TEVector2(65.0f, 24.0f)))
    {
        if (flipbook.GetFrameCount() > 0)
        {
            m_SelectedFrameIndex = (m_SelectedFrameIndex - 1 + TECast<int32>(flipbook.GetFrameCount())) % TECast<int32>(flipbook.GetFrameCount());
        }
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Next >>", TEVector2(65.0f, 24.0f)))
    {
        if (flipbook.GetFrameCount() > 0)
        {
            m_SelectedFrameIndex = (m_SelectedFrameIndex + 1) % TECast<int32>(flipbook.GetFrameCount());
        }
    }

    // Determine current active preview frame
    size_t activeFrameIdx = 0;
    if (flipbook.GetFrameCount() > 0)
    {
        if (m_IsPlaying)
        {
            m_PlaybackTime += 0.016f;
            float totalDur = flipbook.GetTotalDuration();
            if (totalDur > 0.0f)
            {
                float wrapped = m_PlaybackTime;
                if (flipbook.GetLoopMode() == FlipBookLoopMode::Looping)
                {
                    while (wrapped >= totalDur) wrapped -= totalDur;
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

    TimeGUI::Spacing();
    TimeGUI::Text("Previewing Frame: %zu / %zu", activeFrameIdx + 1, flipbook.GetFrameCount());

    // Preview Canvas Box
    TimeGUI::BeginChild("FlipBookCanvasBox", TEVector2(0.0f, 260.0f), true);
    if (flipbook.GetFrameCount() > 0)
    {
        const auto *curFrame = flipbook.GetFrame(activeFrameIdx);
        if (curFrame)
        {
            TimeGUI::TextColored(TEColor(0.2f, 0.9f, 0.4f, 1.0f), "[ Playing Frame #%zu ]", activeFrameIdx + 1);
            TimeGUI::Text("Texture: %s", curFrame->TexturePath.empty() ? "[Default Quad]" : curFrame->TexturePath.c_str());
            TimeGUI::Text("UV Bounds: (%.2f, %.2f) -> (%.2f, %.2f)", curFrame->UVRect.x, curFrame->UVRect.y, curFrame->UVRect.z, curFrame->UVRect.w);
            TimeGUI::Text("Duration: %.2fs", curFrame->Duration);
            if (!curFrame->EventTrigger.IsEmpty())
            {
                TimeGUI::TextColored(TEColor(1.0f, 0.4f, 0.2f, 1.0f), "Event Marker: %s", curFrame->EventTrigger.c_str());
            }
        }
    }
    else
    {
        TimeGUI::TextDisabled("No frames added yet. Use the right panel to add frames.");
    }
    TimeGUI::EndChild();
}

void FlipBookAssetEditor::DrawFrameTimelineAndProperties(FlipBookAnimation &flipbook, const TEString &assetPath)
{
    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Source Texture & SpriteSheet");
    TimeGUI::Separator();

    // Source Texture / SpriteSheet Dropdown
    TEString assetDir = Project::GetAssetDirectory();
    TEString previewName = m_SelectedTexturePath.IsEmpty() ? "[Select Texture / SpriteSheet]" : m_SelectedTexturePath.GetFilename();

    if (TimeGUI::BeginCombo("Source Asset", previewName.c_str()))
    {
        if (TimeGUI::Selectable("[None]", m_SelectedTexturePath.IsEmpty()))
        {
            m_SelectedTexturePath = "";
        }

        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> extensions = {".png", ".tetexture", ".tespritesheet", ".tesheet", ".tesprite"};
            for (const auto &ext : extensions)
            {
                TEArray<TEString> files = TEFileSystem::GetFiles(assetDir, ext, true);
                for (const auto &filePath : files)
                {
                    TEString filename = filePath.GetFilename();
                    bool isSelected = (m_SelectedTexturePath == filePath || m_SelectedTexturePath == filename);
                    if (TimeGUI::Selectable(filename.c_str(), isSelected))
                    {
                        m_SelectedTexturePath = filePath;
                    }
                }
            }
        }
        TimeGUI::EndCombo();
    }

    // Quick Add Frames from Slices button
    if (!m_SelectedTexturePath.IsEmpty())
    {
        TimeGUI::SameLine();
        if (EditorUtils::SuccessButton("Append Frame"))
        {
            FlipBookFrame newFrame;
            newFrame.TexturePath = m_SelectedTexturePath;
            newFrame.Duration = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
            newFrame.UVRect = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
            flipbook.AddFrame(newFrame);
            m_SelectedFrameIndex = TECast<int32>(flipbook.GetFrameCount() - 1);
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }

        // Quick 2-frame / 4-frame grid split buttons
        if (TimeGUI::Button("Split 2 Horizontal Frames"))
        {
            flipbook.ClearFrames();
            float frameDur = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
            FlipBookFrame f0{0, m_SelectedTexturePath, TEVector4(0.0f, 0.0f, 0.5f, 1.0f), frameDur, ""};
            FlipBookFrame f1{0, m_SelectedTexturePath, TEVector4(0.5f, 0.0f, 1.0f, 1.0f), frameDur, ""};
            flipbook.AddFrame(f0);
            flipbook.AddFrame(f1);
            m_SelectedFrameIndex = 0;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("Split 4 Horizontal Frames"))
        {
            flipbook.ClearFrames();
            float frameDur = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
            for (int i = 0; i < 4; ++i)
            {
                float uMin = TECast<float>(i) * 0.25f;
                float uMax = uMin + 0.25f;
                FlipBookFrame f{0, m_SelectedTexturePath, TEVector4(uMin, 0.0f, uMax, 1.0f), frameDur, ""};
                flipbook.AddFrame(f);
            }
            m_SelectedFrameIndex = 0;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
    }

    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(0.2f, 0.8f, 1.0f, 1.0f), "Frame Timeline & Inspector");

    // Frame Selection Combo Dropdown
    if (flipbook.GetFrameCount() > 0)
    {
        TEString curFrameLabel = TEString::Format("Frame #%d (%.2fs)", m_SelectedFrameIndex + 1,
            flipbook.GetFrame(TECast<size_t>(m_SelectedFrameIndex)) ? flipbook.GetFrame(TECast<size_t>(m_SelectedFrameIndex))->Duration : 0.1f);

        if (TimeGUI::BeginCombo("Select Frame", curFrameLabel.c_str()))
        {
            for (size_t i = 0; i < flipbook.GetFrameCount(); ++i)
            {
                const auto *f = flipbook.GetFrame(i);
                TEString itemLabel = TEString::Format("Frame #%zu: %s (%.2fs)", i + 1, f->TexturePath.GetFilename().c_str(), f->Duration);
                bool isSelected = (m_SelectedFrameIndex == TECast<int32>(i));
                if (TimeGUI::Selectable(itemLabel.c_str(), isSelected))
                {
                    m_SelectedFrameIndex = TECast<int32>(i);
                }
            }
            TimeGUI::EndCombo();
        }

        // Current Frame Property Editing
        FlipBookFrame *selectedFrame = flipbook.GetFrame(TECast<size_t>(m_SelectedFrameIndex));
        if (selectedFrame)
        {
            TimeGUI::Spacing();
            TimeGUI::TextColored(TEColor(0.85f, 0.88f, 0.92f, 1.0f), "Editing Frame #%d:", m_SelectedFrameIndex + 1);

            // Frame Texture Selector Dropdown
            TEString curTexPreview = selectedFrame->TexturePath.IsEmpty() ? "[None]" : selectedFrame->TexturePath.GetFilename();
            if (TimeGUI::BeginCombo("Frame Texture", curTexPreview.c_str()))
            {
                if (TimeGUI::Selectable("[None]", selectedFrame->TexturePath.IsEmpty()))
                {
                    selectedFrame->TexturePath = "";
                    AssetEditorRegistry::MarkAssetDirty(assetPath, true);
                }

                if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
                {
                    TEArray<TEString> extensions = {".png", ".tetexture", ".tespritesheet", ".tesheet", ".tesprite"};
                    for (const auto &ext : extensions)
                    {
                        TEArray<TEString> files = TEFileSystem::GetFiles(assetDir, ext, true);
                        for (const auto &filePath : files)
                        {
                            TEString filename = filePath.GetFilename();
                            bool isSelected = (selectedFrame->TexturePath == filePath || selectedFrame->TexturePath == filename);
                            if (TimeGUI::Selectable(filename.c_str(), isSelected))
                            {
                                selectedFrame->TexturePath = filePath;
                                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
                            }
                        }
                    }
                }
                TimeGUI::EndCombo();
            }

            // Duration
            if (TimeGUI::DragFloat("Frame Duration (s)", &selectedFrame->Duration, 0.01f, 0.01f, 5.0f, "%.2fs"))
            {
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }

            // UV Rect
            if (TimeGUI::DragFloat4("UV Rect (MinU, MinV, MaxU, MaxV)", &selectedFrame->UVRect.x, 0.01f, 0.0f, 1.0f))
            {
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }

            // Event Marker Tag
            if (TimeGUI::InputText("Event Marker (e.g. Footstep)", selectedFrame->EventTrigger))
            {
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }

            TimeGUI::Spacing();
            if (TimeGUI::Button("Duplicate Frame"))
            {
                FlipBookFrame dup = *selectedFrame;
                flipbook.AddFrame(dup);
                m_SelectedFrameIndex = TECast<int32>(flipbook.GetFrameCount() - 1);
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
            TimeGUI::SameLine();
            if (EditorUtils::DangerButton("Delete Frame"))
            {
                flipbook.RemoveFrame(TECast<size_t>(m_SelectedFrameIndex));
                if (m_SelectedFrameIndex >= TECast<int32>(flipbook.GetFrameCount()) && m_SelectedFrameIndex > 0)
                {
                    m_SelectedFrameIndex--;
                }
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        }
    }
    else
    {
        TimeGUI::TextDisabled("No frames defined in this flipbook.");
        if (EditorUtils::SuccessButton("+ Add First Frame"))
        {
            FlipBookFrame f;
            f.Duration = 0.1f;
            f.UVRect = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
            f.TexturePath = m_SelectedTexturePath;
            flipbook.AddFrame(f);
            m_SelectedFrameIndex = 0;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
    }
}
