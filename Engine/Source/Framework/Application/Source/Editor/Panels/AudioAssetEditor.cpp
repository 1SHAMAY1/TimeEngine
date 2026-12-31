#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "Audio/AudioEngine.hpp"
#include "Audio/TEAudioClipAsset.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

struct AudioClipTabState
{
    bool Loaded = false;
    TEString ClipPath = "Resources/Audio/SampleTone.wav";
    TEString LastPlayError;
    uint64_t ActivePreviewClip = 0;
    float ClipVolume = 1.0f;
    float ClipPitch = 1.0f;
    bool ClipLoop = false;
    bool IsSpatial = false;
};

static TEMap<TEString, AudioClipTabState> &GetAudioClipTabStates()
{
    static TEMap<TEString, AudioClipTabState> s_TabStates;
    return s_TabStates;
}

static TEString ResolveAudioClipPath(const TEString &clipPath, const TEString &ownerAssetPath = "", int depth = 0)
{
    if (clipPath.IsEmpty() || depth > 2)
        return clipPath;

    TEString resolved = clipPath;
    if (!TEFileSystem::Exists(resolved))
    {
        TEString root = PlatformUtils::GetEngineRootDirectory();
        if (!root.IsEmpty() && TEFileSystem::Exists(root / clipPath))
        {
            resolved = root / clipPath;
        }
        else
        {
            TEArray<TEString> seeds;
            seeds.Add(TEFileSystem::GetCurrentWorkingDirectory());
            seeds.Add(PlatformUtils::GetExecutablePath());

            bool found = false;
            for (const auto &seed : seeds)
            {
                TEString dir = seed;
                for (int d = 0; d < 6 && !dir.IsEmpty(); ++d)
                {
                    if (TEFileSystem::Exists(dir / clipPath))
                    {
                        resolved = dir / clipPath;
                        found = true;
                        break;
                    }

                    int lastSlash = -1;
                    for (int idx = TECast<int>(dir.Length()) - 1; idx >= 0; --idx)
                    {
                        if (dir[TECast<size_t>(idx)] == '/' || dir[TECast<size_t>(idx)] == '\\')
                        {
                            lastSlash = idx;
                            break;
                        }
                    }
                    if (lastSlash <= 0)
                        break;
                    dir = dir.Substr(0, TECast<size_t>(lastSlash));
                }
                if (found)
                    break;
            }
        }
    }

    if (resolved.EndsWith(".teasset", ESearchCase::IgnoreCase) && TEFileSystem::Exists(resolved) &&
        AssetRegistry::MatchesAssetType(resolved, "AudioClip") &&
        (ownerAssetPath.IsEmpty() || resolved.LexicallyNormal() != ownerAssetPath.LexicallyNormal()))
    {
        TEString text = TEFileSystem::ReadAllText(resolved);
        auto lines = text.Split("\n");
        for (size_t i = 0; i < lines.Num(); ++i)
        {
            TEString ln = lines[i].Trim();
            if (ln.StartsWith("Source:"))
            {
                TEString inner = ln.Mid(7).Trim();
                if (!inner.IsEmpty())
                    return ResolveAudioClipPath(inner, ownerAssetPath, depth + 1);
            }
            if (ln.StartsWith("clip ="))
            {
                TEString inner = ln.Mid(6).Trim();
                if (inner.Length() >= 2 && inner[0] == '"' && inner[inner.Length() - 1] == '"')
                    inner = inner.Mid(1, inner.Length() - 2);
                if (!inner.IsEmpty())
                    return ResolveAudioClipPath(inner, ownerAssetPath, depth + 1);
            }
        }
    }

    return resolved;
}

static AudioClipTabState &EnsureAudioClipLoaded(const TEString &assetPath)
{
    AudioClipTabState &state = GetAudioClipTabStates()[assetPath];
    if (state.Loaded)
        return state;

    state.Loaded = true;
    state.LastPlayError.Clear();

    if (!TEFileSystem::Exists(assetPath))
        return state;

    TEString content = TEFileSystem::ReadAllText(assetPath);
    int sStart = content.Find("---BeginTScript---");
    int sEnd = content.Find("---EndTScript---");
    if (sStart >= 0 && sEnd > sStart)
        content = content.Mid(sStart + 18, sEnd - (sStart + 18)).Trim();

    auto lines = content.Split("\n");
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString ln = lines[i].Trim();
        int eq = ln.Find("=");
        if (eq <= 0)
            continue;
        TEString key = ln.Mid(0, eq).Trim();
        TEString val = ln.Mid(eq + 1).Trim();
        if (val.Length() >= 2 && val[0] == '"' && val[val.Length() - 1] == '"')
            val = val.Mid(1, val.Length() - 2);

        if (key == "clip")
            state.ClipPath = val;
        else if (key == "volume")
            state.ClipVolume = val.ToFloat();
        else if (key == "pitch")
            state.ClipPitch = val.ToFloat();
        else if (key == "loop")
            state.ClipLoop = val.Equals("true", ESearchCase::IgnoreCase);
        else if (key == "spatial")
            state.IsSpatial = val.Equals("true", ESearchCase::IgnoreCase);
    }
    return state;
}

static bool SaveAudioClipTab(AssetEditorTabComponent &tab)
{
    AudioClipTabState &state = EnsureAudioClipLoaded(tab.AssetPath);
    TEAudioClipAsset clip;
    clip.Name = tab.AssetPath.GetStem();
    clip.SourceFilePath = state.ClipPath;
    clip.Volume = state.ClipVolume;
    clip.Pitch = state.ClipPitch;
    clip.Loop = state.ClipLoop;
    clip.Spatial = state.IsSpatial;

    if (TEAudioClipAsset::SaveToFile(clip, tab.AssetPath))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

static void DrawAudioClipEditor(AssetEditorTabComponent &tab)
{
    AudioClipTabState &state = EnsureAudioClipLoaded(tab.AssetPath);
    const UITheme theme = TimeGUI::GetTheme();

    TimeGUI::BeginRow(8.0f);
    TEString audioDispPath = EditorUtils::MakeProjectRelative(tab.AssetPath, Project::GetProjectDirectory());
    if (audioDispPath.Contains(":/") || audioDispPath.Contains(":\\") || audioDispPath.StartsWith("/"))
        audioDispPath = tab.AssetPath.GetFilename();
    TimeGUI::TextColored(theme.Accent, "Audio Clip: " + audioDispPath);
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip(tab.AssetPath);
    if (EditorUtils::SuccessIconButton("Save (Ctrl+S)##AudioSave", "UI/SaveIcon"))
        SaveAudioClipTab(tab);
    TimeGUI::EndRow();
    TimeGUI::Separator();

    EditorUtils::BeginCard("##AudioClipWaveformCard", "Waveform Preview", true,
                           "Visual overview of the active audio clip and real-time playback activity.");
    TEString resolvedClip = ResolveAudioClipPath(state.ClipPath, tab.AssetPath);
    bool clipExists = !state.ClipPath.IsEmpty() && TEFileSystem::Exists(resolvedClip);
    size_t activeVoices = AudioEngine::IsInitialized() ? AudioEngine::GetActiveSoundCount() : 0;

    TimeGUI::TextMuted("Clip: " + (state.ClipPath.IsEmpty() ? TEString("<none>") : state.ClipPath) + " (" +
                       (clipExists ? "Ready" : "Missing") + ") | Vol: " + TEString::FromFloat(state.ClipVolume, 2) +
                       " | Pitch: " + TEString::FromFloat(state.ClipPitch, 2));

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float w = Max(160.0f, avail.x);
    float h = 110.0f;
    TimeGUI::InvisibleButton("##AudioWaveform", TEVector2(w, h));
    TEVector4 rect = TimeGUI::GetItemRect();
    TEVector2 p0(rect.x, rect.y);
    TEVector2 p1(p0.x + w, p0.y + h);

    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    dl.AddRectFilled(p0, p1, theme.Background, 4.0f);
    dl.AddRect(p0, p1, theme.Border, 4.0f);

    float cy = (p0.y + p1.y) * 0.5f;
    dl.AddLine(TEVector2(p0.x + 8.0f, cy), TEVector2(p1.x - 8.0f, cy), theme.Border, 1.0f);

    const int barCount = 40;
    float barStep = (w - 16.0f) / TECast<float>(barCount);
    static double s_WaveTime = 0.0;
    s_WaveTime += TimeGUI::GetDeltaTime();
    bool playing = activeVoices > 0;

    for (int i = 0; i < barCount; ++i)
    {
        float phase = TECast<float>(i) * 0.42f + (playing ? TECast<float>(s_WaveTime) * 8.0f * state.ClipPitch : 0.0f);
        float env = Sin((TECast<float>(i) / TECast<float>(barCount - 1)) * 3.14159265f);
        float amp = playing ? (0.25f + 0.75f * Abs(Sin(phase))) * env * Clamp(state.ClipVolume, 0.1f, 1.5f)
                            : (0.15f + 0.35f * Abs(Sin(TECast<float>(i) * 0.55f))) * env;
        float barH = Max(3.0f, amp * (h * 0.38f));
        float bx = p0.x + 8.0f + i * barStep + barStep * 0.2f;
        float bw = Max(2.0f, barStep * 0.6f);
        TEColor col = playing ? theme.Accent : theme.TextMuted;
        dl.AddRectFilled(TEVector2(bx, cy - barH), TEVector2(bx + bw, cy + barH), col, 1.5f);
    }

    TimeGUI::Spacer(4.0f);
    EditorUtils::EndCard();

    bool changed = false;

    EditorUtils::BeginCard("##AudioClipSourceCard", "Audio Clip", true,
                           "Select or import the source audio file (.wav, .mp3, .ogg, .flac).");
    if (EditorUtils::DrawAssetPathPicker("Audio Clip", state.ClipPath, "AudioClip"))
    {
        if (state.ActivePreviewClip != InvalidAudioClip && AudioEngine::IsInitialized())
        {
            AudioEngine::Stop(state.ActivePreviewClip);
            state.ActivePreviewClip = InvalidAudioClip;
        }
        state.LastPlayError.Clear();
        changed = true;
    }
    TimeGUI::Spacer(4.0f);
    if (EditorUtils::PrimaryIconButton("Import Audio File...##AudioClipImport", "Assets/Core/FolderIcon",
                                       TEVector2(158.0f, 24.0f)))
    {
        TEString picked = PlatformUtils::OpenFile(
            "Audio Files (*.wav;*.mp3;*.ogg;*.flac)\0*.wav;*.mp3;*.ogg;*.flac\0All Files (*.*)\0*.*\0");
        if (!picked.IsEmpty())
        {
            if (state.ActivePreviewClip != InvalidAudioClip && AudioEngine::IsInitialized())
            {
                AudioEngine::Stop(state.ActivePreviewClip);
                state.ActivePreviewClip = InvalidAudioClip;
            }
            TEString root = PlatformUtils::GetEngineRootDirectory();
            if (!root.IsEmpty() && picked.StartsWith(root))
            {
                TEString rel = picked.Substr(root.Length());
                if (rel.StartsWith("/") || rel.StartsWith("\\"))
                    rel = rel.Substr(1);
                state.ClipPath = rel;
            }
            else
            {
                state.ClipPath = picked;
            }
            state.LastPlayError.Clear();
            changed = true;
        }
    }

    if (state.ClipPath.IsEmpty() || !clipExists)
        TimeGUI::TextColored(theme.Warning, "Audio file not found: " + state.ClipPath);

    EditorUtils::EndCard();

    EditorUtils::BeginCard("##AudioClipPlaybackCard", "Playback", true,
                           "Audition the audio clip with current volume, pitch, loop, and spatial settings.");
    TimeGUI::BeginRow(6.0f);
    if (EditorUtils::SuccessIconButton("Play Preview", "Playback/PlayButtonIcon", TEVector2(132.0f, 32.0f)))
    {
        if (!AudioEngine::IsInitialized())
            AudioEngine::Initialize();

        if (state.ActivePreviewClip != InvalidAudioClip)
        {
            AudioEngine::Stop(state.ActivePreviewClip);
            state.ActivePreviewClip = InvalidAudioClip;
        }

        if (state.ClipPath.IsEmpty() || !clipExists)
        {
            state.LastPlayError = "Missing audio clip: " + state.ClipPath;
        }
        else
        {
            AudioClipHandle handle = AudioEngine::LoadClip(resolvedClip);
            if (handle != InvalidAudioClip)
            {
                AudioPlayParams params;
                params.Volume = state.ClipVolume;
                params.Pitch = state.ClipPitch;
                params.Loop = state.ClipLoop;
                params.Spatial = state.IsSpatial;
                AudioEngine::Play(handle, params);
                state.ActivePreviewClip = handle;
                state.LastPlayError.Clear();
            }
            else
            {
                state.LastPlayError = "Failed to decode audio clip: " + resolvedClip;
            }
        }
    }

    if (EditorUtils::DangerIconButton("Stop All##AudioStop", "Playback/StopIcon", TEVector2(102.0f, 32.0f)))
    {
        if (AudioEngine::IsInitialized())
            AudioEngine::StopAll();
        state.ActivePreviewClip = InvalidAudioClip;
    }
    TimeGUI::EndRow();

    if (!state.LastPlayError.IsEmpty())
        TimeGUI::TextColored(theme.Error, state.LastPlayError);

    EditorUtils::EndCard();

    EditorUtils::BeginCard("##AudioClipParamsCard", "Sound Parameters", true,
                           "Configure playback volume, pitch shift, looping, and 3D spatialization.");
    if (TimeGUI::SliderFloat("Volume##ClipVol", &state.ClipVolume, 0.0f, 2.0f))
        changed = true;
    if (TimeGUI::SliderFloat("Pitch##ClipPitch", &state.ClipPitch, 0.2f, 3.0f))
        changed = true;
    if (TimeGUI::Checkbox("Loop##ClipLoop", &state.ClipLoop))
        changed = true;
    if (TimeGUI::Checkbox("Spatial 3D##ClipSpatial", &state.IsSpatial))
        changed = true;

    if (changed)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    TimeGUI::Spacer(4.0f);
    TimeGUI::Separator();
    TimeGUI::TextMuted(
        "Active Voices: " +
        TEString::FromUInt64(TECast<uint64>(AudioEngine::IsInitialized() ? AudioEngine::GetActiveSoundCount() : 0)) +
        " | Loaded Clips: " +
        TEString::FromUInt64(TECast<uint64>(AudioEngine::IsInitialized() ? AudioEngine::GetLoadedClipCount() : 0)));
    EditorUtils::EndCard();
}

static void DrawAudioImportSettings(AssetImportConfig &config)
{
    auto getStr = [&](const TEString &key, const TEString &defVal) -> TEString
    {
        if (const TEString *v = config.CustomSettings.Find(key))
            return *v;
        return defVal;
    };

    float volume = getStr("Volume", "1.0").ToFloat();
    if (TimeGUI::SliderFloat("Default Volume##AudioImpVol", &volume, 0.0f, 2.0f))
        config.CustomSettings["Volume"] = TEString::FromFloat(volume);

    float pitch = getStr("Pitch", "1.0").ToFloat();
    if (TimeGUI::SliderFloat("Default Pitch##AudioImpPitch", &pitch, 0.2f, 3.0f))
        config.CustomSettings["Pitch"] = TEString::FromFloat(pitch);

    bool loop = getStr("Loop", "false").Equals("true", ESearchCase::IgnoreCase);
    if (TimeGUI::Checkbox("Loop##AudioImpLoop", &loop))
        config.CustomSettings["Loop"] = loop ? "true" : "false";

    bool spatial = getStr("Spatial", "false").Equals("true", ESearchCase::IgnoreCase);
    if (TimeGUI::Checkbox("Spatial 3D##AudioImpSpatial", &spatial))
        config.CustomSettings["Spatial"] = spatial ? "true" : "false";

    bool stream = getStr("Stream", "false").Equals("true", ESearchCase::IgnoreCase);
    if (TimeGUI::Checkbox("Stream From Disk##AudioImpStream", &stream))
        config.CustomSettings["Stream"] = stream ? "true" : "false";

    bool normalize = getStr("Normalize", "false").Equals("true", ESearchCase::IgnoreCase);
    if (TimeGUI::Checkbox("Normalize Peak##AudioImpNorm", &normalize))
        config.CustomSettings["Normalize"] = normalize ? "true" : "false";
}

static AssetEditorDescriptorComponent BuildAudioClipEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "AudioClip";
    desc.Category = "Audio";
    desc.Description = "Audio Sound Cue & Clip Playback Asset";
    desc.ImportHeaderLabel = "Import Audio Clip into Project";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.ImportExtensions = {".wav", ".mp3", ".ogg", ".flac"};
    desc.CanImportExtensionFn = [](const TEString &sourceExt)
    {
        return sourceExt.Equals(".wav", ESearchCase::IgnoreCase) || sourceExt.Equals(".mp3", ESearchCase::IgnoreCase) ||
               sourceExt.Equals(".ogg", ESearchCase::IgnoreCase) || sourceExt.Equals(".flac", ESearchCase::IgnoreCase);
    };
    desc.InitImportConfigFn = [](AssetImportConfig &config)
    {
        if (!config.CustomSettings.Contains("Volume"))
            config.CustomSettings["Volume"] = "1.0";
        if (!config.CustomSettings.Contains("Pitch"))
            config.CustomSettings["Pitch"] = "1.0";
        if (!config.CustomSettings.Contains("Loop"))
            config.CustomSettings["Loop"] = "false";
        if (!config.CustomSettings.Contains("Spatial"))
            config.CustomSettings["Spatial"] = "false";
        if (!config.CustomSettings.Contains("Stream"))
            config.CustomSettings["Stream"] = "false";
        if (!config.CustomSettings.Contains("Normalize"))
            config.CustomSettings["Normalize"] = "false";
    };
    desc.DrawImportSettingsFn = &DrawAudioImportSettings;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "// AssetType: AudioClip\n"
               "---BeginTScript---\n"
               "sound_cue \"" +
               name +
               "\" {\n"
               "    clip = \"Resources/Audio/SampleTone.wav\"\n"
               "    volume = 1.0\n"
               "    pitch = 1.0\n"
               "    loop = false\n"
               "    spatial = false\n"
               "}\n"
               "---EndTScript---\n";
    };
    desc.DrawEditorFn = &DrawAudioClipEditor;
    desc.SaveFn = &SaveAudioClipTab;
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        auto &states = GetAudioClipTabStates();
        if (AudioClipTabState *st = states.Find(assetPath))
        {
            if (st->ActivePreviewClip != InvalidAudioClip && AudioEngine::IsInitialized())
                AudioEngine::Stop(st->ActivePreviewClip);
            states.Remove(assetPath);
        }
    };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/AudioIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(AudioClip, BuildAudioClipEditorDesc)
