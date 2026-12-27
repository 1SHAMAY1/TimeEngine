#include "PreRequisites.h"
#include "FlipBookAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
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

bool FlipBookAssetEditor::DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const
{
    FlipBookThumb *thumb = m_ThumbnailCache.Find(assetPath);
    if (!thumb)
    {
        FlipBookThumb entry;
        FlipBookAnimation anim;
        if (anim.LoadFromFile(assetPath) && anim.GetFrameCount() > 0)
        {
            const FlipBookFrame *f = anim.GetFrame(0);
            if (f && !f->TexturePath.IsEmpty())
            {
                TEString resolved = f->TexturePath;
                if (!TEFileSystem::Exists(resolved))
                {
                    TEString rel = (assetPath.GetParentPath() / f->TexturePath).LexicallyNormal();
                    if (TEFileSystem::Exists(rel))
                        resolved = rel;
                }
                if (TEFileSystem::Exists(resolved))
                {
                    entry.Tex = CreateRef<Texture>(resolved);
                    entry.UV = f->UVRect;
                }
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

void FlipBookAssetEditor::LoadSpriteSheet(FlipBookTabState &state, const TEString &sheetPath)
{
    state.SelectedSheetPath = sheetPath;
    state.LoadedSheet = nullptr;
    if (sheetPath.IsEmpty() || !TEFileSystem::Exists(sheetPath))
        return;

    auto sheet = CreateRef<SpriteSheet>();
    if (sheet->LoadFromFile(sheetPath))
    {
        if (sheet->GetSubFrames().IsEmpty())
            sheet->SliceGrid();
        state.LoadedSheet = sheet;
    }
}

void FlipBookAssetEditor::AutoResolvePreview(FlipBookTabState &state, const FlipBookAnimation &flipbook)
{
    if (state.AutoResolved)
        return;
    state.AutoResolved = true;

    if (flipbook.GetFrameCount() == 0)
        return;

    const FlipBookFrame *first = flipbook.GetFrame(0);
    if (!first || first->TexturePath.IsEmpty())
        return;

    // Preload preview texture for frame 0 immediately
    TEString resolvedFirst = first->TexturePath;
    if (!TEFileSystem::Exists(resolvedFirst) && !state.AssetPath.IsEmpty())
    {
        TEString rel = (state.AssetPath.GetParentPath() / first->TexturePath).LexicallyNormal();
        if (TEFileSystem::Exists(rel))
            resolvedFirst = rel;
    }
    if (resolvedFirst.EndsWith(".teasset", ESearchCase::IgnoreCase) && TEFileSystem::Exists(resolvedFirst) &&
        AssetRegistry::MatchesAssetType(resolvedFirst, "Texture2D"))
    {
        state.CachedPreviewTexPath = resolvedFirst;
        state.CachedPreviewTex = CreateRef<Texture>();
        TextureSerializer ser(state.CachedPreviewTex);
        if (!ser.Deserialize(resolvedFirst))
            state.CachedPreviewTex = nullptr;
    }

    // Best-effort match to a SpriteSheet sharing the same resolved source texture
    TEString assetDir = Project::GetAssetDirectory();
    if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
    {
        TEString normTarget = TEFileSystem::GetAbsolutePath(resolvedFirst).LexicallyNormal();
        TEArray<TEString> allAssets = TEFileSystem::GetFiles(assetDir, ".teasset", true);
        for (size_t i = 0; i < allAssets.Num(); ++i)
        {
            if (!AssetRegistry::MatchesAssetType(allAssets[i], "SpriteSheet"))
                continue;
            auto probe = CreateRef<SpriteSheet>();
            if (!probe->LoadFromFile(allAssets[i]))
                continue;

            TEString probeTex = probe->GetTexturePath();
            if (probeTex.IsEmpty())
                continue;
            if (!TEFileSystem::Exists(probeTex))
                probeTex = (allAssets[i].GetParentPath() / probeTex).LexicallyNormal();
            TEString normProbe = TEFileSystem::GetAbsolutePath(probeTex).LexicallyNormal();

            if (normProbe.Equals(normTarget, ESearchCase::IgnoreCase) ||
                probeTex.GetFilename().Equals(resolvedFirst.GetFilename(), ESearchCase::IgnoreCase))
            {
                if (probe->GetSubFrames().IsEmpty())
                    probe->SliceGrid();
                state.SelectedSheetPath = allAssets[i];
                state.LoadedSheet = probe;
                break;
            }
        }
    }
}

static float ComputeFrameStartTime(const FlipBookAnimation &flipbook, size_t targetIdx)
{
    float accum = 0.0f;
    for (size_t i = 0; i < targetIdx && i < flipbook.GetFrameCount(); ++i)
    {
        if (const auto *fr = flipbook.GetFrame(i))
            accum += fr->Duration;
    }
    return accum;
}

void FlipBookAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    FlipBookAnimation *flipbook = world.GetData<FlipBookAnimation>(tab.LoadedAssetHandle);
    if (!flipbook)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "FlipBookAnimation");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "FlipBookAnimation", tab.Title, tab.AssetPath);
        flipbook = world.GetData<FlipBookAnimation>(tab.LoadedAssetHandle);
    }

    if (!flipbook)
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.3f, 0.3f, 1.0f), "Failed to load FlipBook Animation asset.");
        return;
    }

    FlipBookTabState &state = m_TabStates[tab.AssetPath];
    state.AssetPath = tab.AssetPath;
    AutoResolvePreview(state, *flipbook);

    // Top Header & Save Button (uses content region width so it never clips on narrow tabs)
    TimeGUI::TextColored(TEColor(0.95f, 0.65f, 0.35f, 1.0f), "FlipBook Animation: %s", flipbook->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.GetFilename().c_str());

    float availForSave = TimeGUI::GetContentRegionAvail().x;
    if (availForSave > 130.0f)
        TimeGUI::SameLine(TimeGUI::GetCursorPosX() + availForSave - 124.0f);
    if (EditorUtils::SuccessButton("Save (Ctrl+S)", TEVector2(120.0f, 24.0f)))
    {
        AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        TE_CORE_INFO("FlipBookAssetEditor: Saved '{0}'", tab.AssetPath.c_str());
    }

    TimeGUI::Separator();

    // Toolbar Settings
    float fps = flipbook->GetFramesPerSecond();
    TimeGUI::SetNextItemWidth(110.0f);
    if (TimeGUI::SliderFloat("FPS", &fps, 1.0f, 60.0f, "%.0f"))
    {
        flipbook->SetFramesPerSecond(Max(1.0f, fps));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::SameLine();
    int loopModeIdx = TECast<int>(flipbook->GetLoopMode());
    const char *loopNames[] = {"Looping", "Once", "PingPong"};
    TimeGUI::SetNextItemWidth(120.0f);
    if (TimeGUI::Combo("Loop Mode", &loopModeIdx, loopNames, 3))
    {
        flipbook->SetLoopMode(TECast<FlipBookLoopMode>(loopModeIdx));
        state.PlaybackTime = 0.0f;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::SameLine();
    TimeGUI::Text("Duration: %.2fs | Frames: %zu", flipbook->GetTotalDuration(), flipbook->GetFrameCount());

    TimeGUI::Separator();

    // Split Columns: Left = Viewport & UE5-style Event Sequencer, Right = SpriteSheet Grid Picker & Frame Inspector
    TimeGUI::Columns(2, "FlipBookSplitColumns", true);

    TimeGUI::BeginChild("FlipBookLeftPanel", TEVector2(0.0f, 0.0f), false);
    DrawPlaybackViewport(state, *flipbook);
    TimeGUI::Spacing();
    DrawEventSequencer(state, *flipbook, tab.AssetPath);
    TimeGUI::EndChild();

    TimeGUI::NextColumn();

    TimeGUI::BeginChild("FlipBookRightPanel", TEVector2(0.0f, 0.0f), false);
    DrawSpriteSheetPickerAndInspector(state, *flipbook, tab.AssetPath);
    TimeGUI::EndChild();

    TimeGUI::Columns(1);
}

void FlipBookAssetEditor::DrawPlaybackViewport(FlipBookTabState &state, FlipBookAnimation &flipbook)
{
    EditorUtils::DrawSectionHeader("Live Animation Preview");

    if (state.IsPlaying ? EditorUtils::WarningButton("Pause", TEVector2(64.0f, 24.0f))
                        : EditorUtils::SuccessButton("Play", TEVector2(64.0f, 24.0f)))
    {
        state.IsPlaying = !state.IsPlaying;
        if (state.IsPlaying && flipbook.GetLoopMode() == FlipBookLoopMode::Once &&
            state.PlaybackTime >= flipbook.GetTotalDuration())
        {
            state.PlaybackTime = 0.0f;
        }
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("<< Prev", TEVector2(68.0f, 24.0f)) && flipbook.GetFrameCount() > 0)
    {
        state.IsPlaying = false;
        state.SelectedFrameIndex = (state.SelectedFrameIndex - 1 + TECast<int32>(flipbook.GetFrameCount())) %
                                   TECast<int32>(flipbook.GetFrameCount());
        state.PlaybackTime = ComputeFrameStartTime(flipbook, TECast<size_t>(state.SelectedFrameIndex));
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Next >>", TEVector2(68.0f, 24.0f)) && flipbook.GetFrameCount() > 0)
    {
        state.IsPlaying = false;
        state.SelectedFrameIndex = (state.SelectedFrameIndex + 1) % TECast<int32>(flipbook.GetFrameCount());
        state.PlaybackTime = ComputeFrameStartTime(flipbook, TECast<size_t>(state.SelectedFrameIndex));
    }

    size_t activeFrameIdx = 0;
    if (flipbook.GetFrameCount() > 0)
    {
        float totalDur = flipbook.GetTotalDuration();
        if (state.IsPlaying && totalDur > 0.0f)
        {
            state.PlaybackTime += Clamp(TimeGUI::GetIO().DeltaTime, 0.001f, 0.05f);
            if (flipbook.GetLoopMode() == FlipBookLoopMode::Once && state.PlaybackTime >= totalDur)
            {
                state.PlaybackTime = totalDur;
                state.IsPlaying = false;
            }
            int idx = flipbook.GetFrameIndexAtTime(state.PlaybackTime);
            activeFrameIdx = idx >= 0 ? TECast<size_t>(idx) : 0;
        }
        else
        {
            activeFrameIdx =
                TECast<size_t>(Max(0, Min(state.SelectedFrameIndex, TECast<int32>(flipbook.GetFrameCount() - 1))));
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
            TERef<Texture> tex = state.LoadedSheet ? state.LoadedSheet->GetTexture() : nullptr;
            if (!tex && !curFrame->TexturePath.IsEmpty())
            {
                TEString resolvedTex = curFrame->TexturePath;
                if (!TEFileSystem::Exists(resolvedTex) && !state.AssetPath.IsEmpty())
                {
                    TEString rel = (state.AssetPath.GetParentPath() / curFrame->TexturePath).LexicallyNormal();
                    if (TEFileSystem::Exists(rel))
                        resolvedTex = rel;
                }
                if (resolvedTex.EndsWith(".teasset", ESearchCase::IgnoreCase) && TEFileSystem::Exists(resolvedTex) &&
                    AssetRegistry::MatchesAssetType(resolvedTex, "Texture2D"))
                {
                    if (state.CachedPreviewTexPath != resolvedTex)
                    {
                        state.CachedPreviewTexPath = resolvedTex;
                        state.CachedPreviewTex = CreateRef<Texture>();
                        TextureSerializer ser(state.CachedPreviewTex);
                        if (!ser.Deserialize(resolvedTex))
                            state.CachedPreviewTex = nullptr;
                    }
                    tex = state.CachedPreviewTex;
                }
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
                TimeGUI::TextColored(TEColor(0.95f, 0.5f, 0.35f, 1.0f), "Preview texture unavailable");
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
        TimeGUI::TextDisabled("Select a SpriteSheet on the right and click grid cells to build frames.");
    }
    TimeGUI::EndChild();
}

void FlipBookAssetEditor::DrawEventSequencer(FlipBookTabState &state, FlipBookAnimation &flipbook,
                                             const TEString &assetPath)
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
        bool isSelected = (state.SelectedFrameIndex == TECast<int32>(i));
        TimeGUI::PushID(TECast<int>(i));

        if (i > 0)
            TimeGUI::SameLine();

        TEVector2 p0 = TimeGUI::GetCursorScreenPos();
        const float cellW = 54.0f;
        const float cellH = 72.0f;
        TEVector2 p1(p0.x + cellW, p0.y + cellH);

        if (TimeGUI::InvisibleButton("##SeqCell", TEVector2(cellW, cellH)))
        {
            state.SelectedFrameIndex = TECast<int32>(i);
            state.PlaybackTime = ComputeFrameStartTime(flipbook, i);
            state.IsPlaying = false;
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
            dl.AddQuadFilled(TEVector2(c.x, c.y - 6.0f), TEVector2(c.x + 6.0f, c.y), TEVector2(c.x, c.y + 6.0f),
                             TEVector2(c.x - 6.0f, c.y), TIMEGUI_COL32(255, 155, 40, 255));
            TEString evShort = fr->EventTrigger.Length() > 7 ? fr->EventTrigger.Mid(0, 6) + "." : fr->EventTrigger;
            dl.AddText(TEVector2(p0.x + 4.0f, p0.y + 58.0f), TIMEGUI_COL32(255, 200, 110, 255), evShort.c_str());
        }

        TimeGUI::PopID();
    }

    TimeGUI::EndChild();

    // Quick Event Declare Bar for the active frame
    if (state.SelectedFrameIndex >= 0 && state.SelectedFrameIndex < TECast<int32>(flipbook.GetFrameCount()))
    {
        FlipBookFrame *sel = flipbook.GetFrame(TECast<size_t>(state.SelectedFrameIndex));
        if (sel)
        {
            TimeGUI::Text("Frame #%d Notify:", state.SelectedFrameIndex + 1);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(Max(120.0f, TimeGUI::GetContentRegionAvail().x - 10.0f));
            if (TimeGUI::InputTextWithHint("##SeqEvent", "Gameplay event (e.g. Footstep, HitboxOn)", sel->EventTrigger))
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
    }
}

void FlipBookAssetEditor::DrawSpriteSheetPickerAndInspector(FlipBookTabState &state, FlipBookAnimation &flipbook,
                                                            const TEString &assetPath)
{
    EditorUtils::DrawSectionHeader("Source SpriteSheet");

    if (EditorUtils::DrawAssetPathPicker("SpriteSheet", state.SelectedSheetPath, "SpriteSheet"))
    {
        LoadSpriteSheet(state, state.SelectedSheetPath);
        if (state.LoadedSheet && flipbook.GetFrameCount() == 0)
        {
            float frameDur = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
            for (const auto &sub : state.LoadedSheet->GetSubFrames())
            {
                FlipBookFrame f;
                f.TextureHandle = state.LoadedSheet->GetTextureHandle();
                f.TexturePath = state.LoadedSheet->GetTexturePath();
                f.UVRect = TEVector4(sub.U0, sub.V0, sub.U1, sub.V1);
                f.Duration = frameDur;
                flipbook.AddFrame(f);
            }
            state.SelectedFrameIndex = 0;
            state.PlaybackTime = 0.0f;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
    }

    if (state.LoadedSheet)
    {
        const auto &subs = state.LoadedSheet->GetSubFrames();
        if (EditorUtils::SuccessButton("Select All Serial", TEVector2(140.0f, 22.0f)))
        {
            flipbook.ClearFrames();
            float frameDur = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
            for (const auto &sub : subs)
            {
                FlipBookFrame f;
                f.TextureHandle = state.LoadedSheet->GetTextureHandle();
                f.TexturePath = state.LoadedSheet->GetTexturePath();
                f.UVRect = TEVector4(sub.U0, sub.V0, sub.U1, sub.V1);
                f.Duration = frameDur;
                flipbook.AddFrame(f);
            }
            state.SelectedFrameIndex = 0;
            state.PlaybackTime = 0.0f;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        TimeGUI::SameLine();
        if (EditorUtils::DangerButton("Clear Frames", TEVector2(110.0f, 22.0f)))
        {
            flipbook.ClearFrames();
            state.SelectedFrameIndex = 0;
            state.PlaybackTime = 0.0f;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }

        EditorUtils::DrawSectionHeader("Click Grid Cells to Append Frames");
        TimeGUI::BeginChild("SpriteSheetGridCells", TEVector2(0.0f, 165.0f), true);
        TERef<Texture> sheetTex = state.LoadedSheet->GetTexture();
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
                f.TextureHandle = state.LoadedSheet->GetTextureHandle();
                f.TexturePath = state.LoadedSheet->GetTexturePath();
                f.UVRect = TEVector4(sub.U0, sub.V0, sub.U1, sub.V1);
                f.Duration = 1.0f / Max(1.0f, flipbook.GetFramesPerSecond());
                flipbook.AddFrame(f);
                state.SelectedFrameIndex = TECast<int32>(flipbook.GetFrameCount() - 1);
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
            TimeGUI::PopID();
        }
        TimeGUI::EndChild();
    }

    EditorUtils::DrawSectionHeader("Selected Frame Properties");
    if (flipbook.GetFrameCount() > 0 && state.SelectedFrameIndex >= 0 &&
        state.SelectedFrameIndex < TECast<int32>(flipbook.GetFrameCount()))
    {
        FlipBookFrame *selectedFrame = flipbook.GetFrame(TECast<size_t>(state.SelectedFrameIndex));
        if (selectedFrame)
        {
            TimeGUI::Text("Editing Frame #%d", state.SelectedFrameIndex + 1);
            if (TimeGUI::DragFloat("Duration (s)", &selectedFrame->Duration, 0.01f, 0.01f, 5.0f, "%.2fs"))
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);

            if (TimeGUI::InputText("Event Trigger", selectedFrame->EventTrigger))
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);

            if (EditorUtils::DangerButton("Remove Frame", TEVector2(120.0f, 22.0f)))
            {
                flipbook.RemoveFrame(TECast<size_t>(state.SelectedFrameIndex));
                if (state.SelectedFrameIndex >= TECast<int32>(flipbook.GetFrameCount()) && state.SelectedFrameIndex > 0)
                    state.SelectedFrameIndex--;
                state.PlaybackTime = 0.0f;
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            }
        }
    }
    else
    {
        TimeGUI::TextDisabled("No frame selected.");
    }
}
