#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "FlipBookAnimation.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "SpriteSheet.hpp"
#include "TextureSerializer.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

struct FlipBookTabState
{
    float PlaybackTime = 0.0f;
    bool IsPlaying = true;
    int32 SelectedFrameIndex = 0;
    bool AutoResolved = false;
    TEString AssetPath;
    TEString SelectedSheetPath;
    TERef<SpriteSheet> LoadedSheet;
    TERef<Texture> CachedPreviewTex;
    TEString CachedPreviewTexPath;
};

struct FlipBookThumb
{
    TERef<Texture> Tex;
    TEVector4 UV = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
};

static TEMap<TEString, FlipBookTabState> &GetFlipBookTabStates()
{
    static TEMap<TEString, FlipBookTabState> s_States;
    return s_States;
}

static TEMap<TEString, FlipBookThumb> &GetFlipBookThumbCache()
{
    static TEMap<TEString, FlipBookThumb> s_Cache;
    return s_Cache;
}

static bool DrawFlipBookThumbnail(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min,
                                  const TEVector2 &max)
{
    TEMap<TEString, FlipBookThumb> &cache = GetFlipBookThumbCache();
    FlipBookThumb *thumb = cache.Find(assetPath);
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
        cache[assetPath] = entry;
        thumb = cache.Find(assetPath);
    }

    if (!thumb || !thumb->Tex || thumb->Tex->GetRendererID() == 0)
        return false;

    dl.AddRectFilled(min, max, TEColor::FromRGBA8(24, 26, 32, 255), 4.0f);
    dl.AddImage(TECast<TimeGUITextureID>(thumb->Tex->GetRendererID()), min, max, TEVector2(thumb->UV.x, thumb->UV.y),
                TEVector2(thumb->UV.z, thumb->UV.w));
    return true;
}

static void FlipBookLoadSpriteSheet(FlipBookTabState &state, const TEString &sheetPath)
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

static void FlipBookAutoResolvePreview(FlipBookTabState &state, const FlipBookAnimation &flipbook)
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

static void FlipBookDrawPlaybackViewport(FlipBookTabState &state, FlipBookAnimation &flipbook);
static void FlipBookDrawEventSequencer(FlipBookTabState &state, FlipBookAnimation &flipbook, const TEString &assetPath);
static void FlipBookDrawSpriteSheetPickerAndInspector(FlipBookTabState &state, FlipBookAnimation &flipbook,
                                                      const TEString &assetPath);

static void DrawFlipBookEditor(AssetEditorTabComponent &tab)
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
        TimeGUI::TextColored(TimeGUI::GetTheme().Error, "Failed to load FlipBook Animation asset.");
        return;
    }

    const UITheme theme = TimeGUI::GetTheme();
    FlipBookTabState &state = GetFlipBookTabStates()[tab.AssetPath];
    state.AssetPath = tab.AssetPath;
    FlipBookAutoResolvePreview(state, *flipbook);

    // Top Header & Save Button
    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(theme.Accent, TEString::Format("FlipBook Animation: %s", flipbook->GetName().c_str()));
    TimeGUI::TextMuted(TEString::Format("(%s)", tab.AssetPath.GetFilename().c_str()));
    if (EditorUtils::SuccessButton("Save (Ctrl+S)", TEVector2(120.0f, 24.0f)))
    {
        AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        TE_CORE_INFO("FlipBookAssetEditor: Saved '{0}'", tab.AssetPath.c_str());
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    // Toolbar Settings
    TimeGUI::BeginRow(8.0f);
    float fps = flipbook->GetFramesPerSecond();
    if (TimeGUI::SliderFloat("FPS", &fps, 1.0f, 60.0f, "%.0f"))
    {
        flipbook->SetFramesPerSecond(Max(1.0f, fps));
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    int loopModeIdx = TECast<int>(flipbook->GetLoopMode());
    const TEArray<TEString> loopNames = {"Looping", "Once", "PingPong"};
    if (TimeGUI::Combo("Loop Mode", &loopModeIdx, loopNames))
    {
        flipbook->SetLoopMode(TECast<FlipBookLoopMode>(loopModeIdx));
        state.PlaybackTime = 0.0f;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Text(TEString::Format("Duration: %.2fs | Frames: %zu", flipbook->GetTotalDuration(),
                                   flipbook->GetFrameCount()));
    TimeGUI::EndRow();

    TimeGUI::Separator();

    // Split Columns: Left = Viewport & UE5-style Event Sequencer, Right = SpriteSheet Grid Picker & Frame Inspector
    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 leftW = Max(240.0f, avail.x * 0.5f - 6.0f);
    TimeGUI::BeginRow(8.0f);

    TimeGUI::BeginPanel("FlipBookLeftPanel", TEVector2(leftW, avail.y), false);
    FlipBookDrawPlaybackViewport(state, *flipbook);
    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
    FlipBookDrawEventSequencer(state, *flipbook, tab.AssetPath);
    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("FlipBookRightPanel", TEVector2(0.0f, avail.y), false);
    FlipBookDrawSpriteSheetPickerAndInspector(state, *flipbook, tab.AssetPath);
    TimeGUI::EndPanel();

    TimeGUI::EndRow();
}

static void FlipBookDrawPlaybackViewport(FlipBookTabState &state, FlipBookAnimation &flipbook)
{
    EditorUtils::SectionHeader("Live Animation Preview",
                               "Preview flipbook playback, frame stepping, loop mode, and playback speed.");

    TimeGUI::BeginRow(6.0f);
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
    if (TimeGUI::Button("<< Prev", TEVector2(68.0f, 24.0f)) && flipbook.GetFrameCount() > 0)
    {
        state.IsPlaying = false;
        state.SelectedFrameIndex = (state.SelectedFrameIndex - 1 + TECast<int32>(flipbook.GetFrameCount())) %
                                   TECast<int32>(flipbook.GetFrameCount());
        state.PlaybackTime = ComputeFrameStartTime(flipbook, TECast<size_t>(state.SelectedFrameIndex));
    }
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
            state.PlaybackTime += Clamp(TimeGUI::GetDeltaTime(), 0.001f, 0.05f);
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

    TimeGUI::TextMuted(TEString::Format("Frame %zu / %zu", flipbook.GetFrameCount() > 0 ? activeFrameIdx + 1 : 0,
                                        flipbook.GetFrameCount()));
    TimeGUI::EndRow();

    TimeGUI::BeginPanel("FlipBookCanvasBox", TEVector2(0.0f, 220.0f), true);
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

            TEVector2 avail = TimeGUI::GetAvailableRegion();
            if (tex && tex->GetRendererID() != 0)
            {
                float boxSz = Min(avail.x - 16.0f, avail.y - 36.0f);
                boxSz = Max(64.0f, boxSz);
                TimeGUI::Image(TECast<TimeGUITextureID>(tex->GetRendererID()), TEVector2(boxSz, boxSz),
                               TEVector2(curFrame->UVRect.x, curFrame->UVRect.y),
                               TEVector2(curFrame->UVRect.z, curFrame->UVRect.w));
            }
            else
            {
                TimeGUI::TextColored(TimeGUI::GetTheme().Warning, "Preview texture unavailable");
                TimeGUI::Text(TEString::Format("UV: (%.2f, %.2f) -> (%.2f, %.2f)", curFrame->UVRect.x,
                                               curFrame->UVRect.y, curFrame->UVRect.z, curFrame->UVRect.w));
            }

            if (!curFrame->EventTrigger.IsEmpty())
            {
                TimeGUI::TextColored(TimeGUI::GetTheme().Accent,
                                     TEString::Format("Notify Event: %s", curFrame->EventTrigger.c_str()));
            }
        }
    }
    else
    {
        TimeGUI::TextMuted("Select a SpriteSheet on the right and click grid cells to build frames.");
    }
    TimeGUI::EndPanel();
}

static void FlipBookDrawEventSequencer(FlipBookTabState &state, FlipBookAnimation &flipbook, const TEString &assetPath)
{
    EditorUtils::SectionHeader("Animation Sequencer & Event Notifies",
                               "Arrange frame order, adjust durations, and attach animation notify events.");

    if (flipbook.GetFrameCount() == 0)
    {
        TimeGUI::TextMuted("No frames in sequence yet.");
        return;
    }

    TimeGUI::BeginPanel("FlipBookSequencerStrip", TEVector2(0.0f, 130.0f), true);
    TimeGUIDrawList dl = TimeGUI::GetDrawList();

    TimeGUI::BeginRow(4.0f);
    for (size_t i = 0; i < flipbook.GetFrameCount(); ++i)
    {
        const auto *fr = flipbook.GetFrame(i);
        bool isSelected = (state.SelectedFrameIndex == TECast<int32>(i));
        TimeGUI::PushID(TECast<int>(i));

        const float cellW = 54.0f;
        const float cellH = 72.0f;

        if (TimeGUI::InvisibleButton("##SeqCell", TEVector2(cellW, cellH)))
        {
            state.SelectedFrameIndex = TECast<int32>(i);
            state.PlaybackTime = ComputeFrameStartTime(flipbook, i);
            state.IsPlaying = false;
        }

        TEVector4 cellRect = TimeGUI::GetItemRect();
        TEVector2 p0(cellRect.x, cellRect.y);
        TEVector2 p1(p0.x + cellW, p0.y + cellH);

        TEColor bg = isSelected ? TEColor::FromRGBA8(45, 95, 155, 255) : TEColor::FromRGBA8(28, 32, 42, 255);
        TEColor border = isSelected ? TEColor::FromRGBA8(95, 195, 255, 255) : TEColor::FromRGBA8(60, 68, 84, 255);
        dl.AddRectFilled(p0, p1, bg, 4.0f);
        dl.AddRect(p0, p1, border, 4.0f, isSelected ? 2.0f : 1.0f);

        TEString idxLbl = TEString::Format("#%zu", i + 1);
        dl.AddText(TEVector2(p0.x + 6.0f, p0.y + 6.0f), idxLbl, TEColor::White());

        TEString durLbl = TEString::Format("%.2fs", fr->Duration);
        dl.AddText(TEVector2(p0.x + 6.0f, p0.y + 24.0f), durLbl, TEColor::FromRGBA8(170, 180, 195, 255));

        // Event Notify marker track at bottom of sequencer cell
        if (!fr->EventTrigger.IsEmpty())
        {
            TEVector2 c(p0.x + cellW * 0.5f, p0.y + 52.0f);
            dl.AddCircleFilled(c, 5.0f, TEColor::FromRGBA8(255, 155, 40, 255));
            TEString evShort = fr->EventTrigger.Length() > 7 ? fr->EventTrigger.Mid(0, 6) + "." : fr->EventTrigger;
            dl.AddText(TEVector2(p0.x + 4.0f, p0.y + 58.0f), evShort, TEColor::FromRGBA8(255, 200, 110, 255));
        }

        TimeGUI::PopID();
    }
    TimeGUI::EndRow();

    TimeGUI::EndPanel();

    // Quick Event Declare Bar for the active frame
    if (state.SelectedFrameIndex >= 0 && state.SelectedFrameIndex < TECast<int32>(flipbook.GetFrameCount()))
    {
        FlipBookFrame *sel = flipbook.GetFrame(TECast<size_t>(state.SelectedFrameIndex));
        if (sel)
        {
            TimeGUI::BeginRow(6.0f);
            TimeGUI::Text(TEString::Format("Frame #%d Notify:", state.SelectedFrameIndex + 1));
            if (TimeGUI::InputText("##SeqEvent", sel->EventTrigger, "Gameplay event (e.g. Footstep, HitboxOn)"))
                AssetEditorRegistry::MarkAssetDirty(assetPath, true);
            TimeGUI::EndRow();
        }
    }
}

static void FlipBookDrawSpriteSheetPickerAndInspector(FlipBookTabState &state, FlipBookAnimation &flipbook,
                                                      const TEString &assetPath)
{
    EditorUtils::SectionHeader("Source SpriteSheet",
                               "Select the source SpriteSheet texture atlas supplying animation frames.");

    if (EditorUtils::DrawAssetPathPicker("SpriteSheet", state.SelectedSheetPath, "SpriteSheet"))
    {
        FlipBookLoadSpriteSheet(state, state.SelectedSheetPath);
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
        TimeGUI::BeginRow(6.0f);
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
        if (EditorUtils::DangerButton("Clear Frames", TEVector2(110.0f, 22.0f)))
        {
            flipbook.ClearFrames();
            state.SelectedFrameIndex = 0;
            state.PlaybackTime = 0.0f;
            AssetEditorRegistry::MarkAssetDirty(assetPath, true);
        }
        TimeGUI::EndRow();

        EditorUtils::SectionHeader("Click Grid Cells to Append Frames",
                                   "Click any cell from the SpriteSheet grid to append it to the animation timeline.");
        TimeGUI::BeginPanel("SpriteSheetGridCells", TEVector2(0.0f, 165.0f), true);
        TERef<Texture> sheetTex = state.LoadedSheet->GetTexture();
        const float cellSize = 48.0f;
        const int cols = Max(1, TECast<int>(TimeGUI::GetAvailableRegion().x / (cellSize + 8.0f)));
        if (TimeGUI::BeginTable("SpriteSheetGridTable", cols))
        {
            for (size_t i = 0; i < subs.Size(); ++i)
            {
                TimeGUI::TableNextColumn();
                const auto &sub = subs[i];
                TimeGUI::PushID(TECast<int>(i));
                bool clicked = false;
                if (sheetTex && sheetTex->GetRendererID() != 0)
                {
                    clicked = TimeGUI::ImageButton("##SubCell", TECast<TimeGUITextureID>(sheetTex->GetRendererID()),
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
            TimeGUI::EndTable();
        }
        TimeGUI::EndPanel();
    }

    EditorUtils::SectionHeader("Selected Frame Properties",
                               "Fine-tune duration, UV crop, and notify events for the currently selected frame.");
    if (flipbook.GetFrameCount() > 0 && state.SelectedFrameIndex >= 0 &&
        state.SelectedFrameIndex < TECast<int32>(flipbook.GetFrameCount()))
    {
        FlipBookFrame *selectedFrame = flipbook.GetFrame(TECast<size_t>(state.SelectedFrameIndex));
        if (selectedFrame)
        {
            TimeGUI::Text(TEString::Format("Editing Frame #%d", state.SelectedFrameIndex + 1));
            if (TimeGUI::DragFloat("Duration (s)", &selectedFrame->Duration, 0.01f, 0.01f, 5.0f))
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
        TimeGUI::TextMuted("No frame selected.");
    }
}

static AssetEditorDescriptorComponent BuildFlipBookEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "FlipBookAnimation";
    desc.Extension = ".teasset";
    desc.Category = "2D Animation";
    desc.Description = "Single-animation 2D FlipBook & Event Sequencer";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "FlipBook: " + name + "\nLoopMode: 0\nFPS: 12.0\nFrameCount: 0\n"; };
    desc.DrawEditorFn = &DrawFlipBookEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab)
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
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetFlipBookTabStates().Remove(assetPath); };
    desc.OnShutdownFn = []()
    {
        GetFlipBookTabStates().Clear();
        GetFlipBookThumbCache().Clear();
    };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/2D/FlipBookIcon", min, max); };
    desc.DrawThumbnailFn = &DrawFlipBookThumbnail;
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(FlipBookAnimation, BuildFlipBookEditorDesc)
