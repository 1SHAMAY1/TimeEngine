#include "PreRequisites.h"
#include "Editor/Panels/AudioAssetEditor.hpp"
#include "Audio/AudioEngine.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"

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
                    for (int idx = (int)dir.Length() - 1; idx >= 0; --idx)
                    {
                        if (dir[(size_t)idx] == '/' || dir[(size_t)idx] == '\\')
                        {
                            lastSlash = idx;
                            break;
                        }
                    }
                    if (lastSlash <= 0)
                        break;
                    dir = dir.Substr(0, (size_t)lastSlash);
                }
                if (found)
                    break;
            }
        }
    }

    // Dereference AudioClip .teasset wrappers (Source: or DSL clip =) safely without self-recursion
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

TEString AudioAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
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
}

void AudioAssetEditor::LoadFromFileIfNeeded(const TEString &assetPath)
{
    if (m_LoadedPath == assetPath)
        return;

    if (m_ActivePreviewClip != InvalidAudioClip && AudioEngine::IsInitialized())
    {
        AudioEngine::Stop(m_ActivePreviewClip);
        m_ActivePreviewClip = InvalidAudioClip;
    }

    m_LoadedPath = assetPath;
    m_LastPlayError.Clear();

    if (!TEFileSystem::Exists(assetPath))
        return;

    TEString content = TEFileSystem::ReadAllText(assetPath);
    int sStart = content.Find("---BeginTScript---");
    int sEnd = content.Find("---EndTScript---");
    if (sStart >= 0 && sEnd > sStart)
    {
        content = content.Mid(sStart + 18, sEnd - (sStart + 18)).Trim();
    }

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
            m_ClipPath = val;
        else if (key == "volume")
            m_ClipVolume = val.ToFloat();
        else if (key == "pitch")
            m_ClipPitch = val.ToFloat();
        else if (key == "loop")
            m_ClipLoop = val.Equals("true", ESearchCase::IgnoreCase);
        else if (key == "spatial")
            m_IsSpatial = val.Equals("true", ESearchCase::IgnoreCase);
    }
}

void AudioAssetEditor::DrawEditor(EditorTab &tab)
{
    LoadFromFileIfNeeded(tab.AssetPath);

    TimeGUI::TextColored(TEVector4(0.3f, 0.85f, 0.95f, 1.0f), "Audio Clip: %s", tab.AssetPath.c_str());
    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save (Ctrl+S)##AudioSave", "UI/SaveIcon"))
    {
        SaveTab(tab);
    }
    TimeGUI::Separator();

    // Waveform preview
    TEString resolvedClip = ResolveAudioClipPath(m_ClipPath, tab.AssetPath);
    bool clipExists = !m_ClipPath.IsEmpty() && TEFileSystem::Exists(resolvedClip);
    size_t activeVoices = AudioEngine::IsInitialized() ? AudioEngine::GetActiveSoundCount() : 0;

    TimeGUI::TextDisabled("Clip: %s (%s) | Vol: %.2f | Pitch: %.2f",
                          m_ClipPath.IsEmpty() ? "<none>" : m_ClipPath.c_str(), clipExists ? "Ready" : "Missing",
                          m_ClipVolume, m_ClipPitch);

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float w = Max(160.0f, avail.x);
    float h = 110.0f;
    TEVector2 p0 = TimeGUI::GetCursorScreenPos();
    TEVector2 p1(p0.x + w, p0.y + h);

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(p0, p1, TIMEGUI_COL32(16, 22, 32, 255), 4.0f);
    dl.AddRect(p0, p1, TIMEGUI_COL32(45, 70, 95, 255), 4.0f);

    float cy = (p0.y + p1.y) * 0.5f;
    dl.AddLine(TEVector2(p0.x + 8.0f, cy), TEVector2(p1.x - 8.0f, cy), TIMEGUI_COL32(40, 65, 85, 180), 1.0f);

    const int barCount = 40;
    float barStep = (w - 16.0f) / (float)barCount;
    double timeSec = TimeGUI::GetTime();
    bool playing = activeVoices > 0;

    for (int i = 0; i < barCount; ++i)
    {
        float phase = (float)i * 0.42f + (playing ? (float)timeSec * 8.0f * m_ClipPitch : 0.0f);
        float env = Sin(((float)i / (float)(barCount - 1)) * 3.14159265f);
        float amp = playing ? (0.25f + 0.75f * Abs(Sin(phase))) * env * Clamp(m_ClipVolume, 0.1f, 1.5f)
                            : (0.15f + 0.35f * Abs(Sin((float)i * 0.55f))) * env;
        float barH = Max(3.0f, amp * (h * 0.38f));
        float bx = p0.x + 8.0f + i * barStep + barStep * 0.2f;
        float bw = Max(2.0f, barStep * 0.6f);
        uint32 col = playing ? TIMEGUI_COL32(60, 220, 255, 230) : TIMEGUI_COL32(70, 120, 160, 160);
        dl.AddRectFilled(TEVector2(bx, cy - barH), TEVector2(bx + bw, cy + barH), col, 1.5f);
    }

    TimeGUI::Dummy(TEVector2(w, h));
    TimeGUI::Spacing();

    bool changed = false;

    EditorUtils::DrawSectionHeader("Audio Clip");
    if (EditorUtils::DrawAssetPathPicker("Audio Clip", m_ClipPath, "AudioClip"))
    {
        if (m_ActivePreviewClip != InvalidAudioClip && AudioEngine::IsInitialized())
        {
            AudioEngine::Stop(m_ActivePreviewClip);
            m_ActivePreviewClip = InvalidAudioClip;
        }
        m_LastPlayError.Clear();
        changed = true;
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("Import...##AudioClipImport", "Assets/Core/FolderIcon", TEVector2(94.0f, 24.0f)))
    {
        TEString picked = PlatformUtils::OpenFile(
            "Audio Files (*.wav;*.mp3;*.ogg;*.flac)\0*.wav;*.mp3;*.ogg;*.flac\0All Files (*.*)\0*.*\0");
        if (!picked.IsEmpty())
        {
            if (m_ActivePreviewClip != InvalidAudioClip && AudioEngine::IsInitialized())
            {
                AudioEngine::Stop(m_ActivePreviewClip);
                m_ActivePreviewClip = InvalidAudioClip;
            }
            TEString root = PlatformUtils::GetEngineRootDirectory();
            if (!root.IsEmpty() && picked.StartsWith(root))
            {
                TEString rel = picked.Substr(root.Length());
                if (rel.StartsWith("/") || rel.StartsWith("\\"))
                    rel = rel.Substr(1);
                m_ClipPath = rel;
            }
            else
            {
                m_ClipPath = picked;
            }
            m_LastPlayError.Clear();
            changed = true;
        }
    }

    if (m_ClipPath.IsEmpty() || !clipExists)
    {
        TimeGUI::TextColored(TEVector4(1.0f, 0.45f, 0.35f, 1.0f), "Audio file not found: %s", m_ClipPath.c_str());
    }

    TimeGUI::Spacing();
    EditorUtils::DrawSectionHeader("Playback");
    if (EditorUtils::SuccessIconButton("Play Preview", "Playback/PlayButtonIcon", TEVector2(132.0f, 32.0f)))
    {
        if (!AudioEngine::IsInitialized())
            AudioEngine::Initialize();

        if (m_ActivePreviewClip != InvalidAudioClip)
        {
            AudioEngine::Stop(m_ActivePreviewClip);
            m_ActivePreviewClip = InvalidAudioClip;
        }

        if (m_ClipPath.IsEmpty() || !clipExists)
        {
            m_LastPlayError = "Missing audio clip: " + m_ClipPath;
        }
        else
        {
            AudioClipHandle handle = AudioEngine::LoadClip(resolvedClip);
            if (handle != InvalidAudioClip)
            {
                AudioPlayParams params;
                params.Volume = m_ClipVolume;
                params.Pitch = m_ClipPitch;
                params.Loop = m_ClipLoop;
                params.Spatial = m_IsSpatial;
                AudioEngine::Play(handle, params);
                m_ActivePreviewClip = handle;
                m_LastPlayError.Clear();
            }
            else
            {
                m_LastPlayError = "Failed to decode audio clip: " + resolvedClip;
            }
        }
    }

    TimeGUI::SameLine();
    if (EditorUtils::DangerIconButton("Stop All##AudioStop", "Playback/StopIcon", TEVector2(102.0f, 32.0f)))
    {
        if (AudioEngine::IsInitialized())
            AudioEngine::StopAll();
        m_ActivePreviewClip = InvalidAudioClip;
    }

    if (!m_LastPlayError.IsEmpty())
    {
        TimeGUI::TextColored(TEVector4(1.0f, 0.35f, 0.35f, 1.0f), "%s", m_LastPlayError.c_str());
    }

    TimeGUI::Spacing();
    EditorUtils::DrawSectionHeader("Sound Parameters");
    if (TimeGUI::SliderFloat("Volume##ClipVol", &m_ClipVolume, 0.0f, 2.0f, "%.2f"))
        changed = true;
    if (TimeGUI::SliderFloat("Pitch##ClipPitch", &m_ClipPitch, 0.2f, 3.0f, "%.2f"))
        changed = true;
    if (TimeGUI::Checkbox("Loop##ClipLoop", &m_ClipLoop))
        changed = true;
    if (TimeGUI::Checkbox("Spatial 3D##ClipSpatial", &m_IsSpatial))
        changed = true;

    if (changed)
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextDisabled("Active Voices: %zu | Loaded Clips: %zu",
                          AudioEngine::IsInitialized() ? AudioEngine::GetActiveSoundCount() : (size_t)0,
                          AudioEngine::IsInitialized() ? AudioEngine::GetLoadedClipCount() : (size_t)0);
}

bool AudioAssetEditor::SaveTab(EditorTab &tab)
{
    TEString content = "---BeginTScript---\n"
                       "sound_cue \"AudioCue\" {\n"
                       "    clip = \"" +
                       m_ClipPath +
                       "\"\n"
                       "    volume = " +
                       TEString::FromFloat(m_ClipVolume) +
                       "\n"
                       "    pitch = " +
                       TEString::FromFloat(m_ClipPitch) +
                       "\n"
                       "    loop = " +
                       TEString(m_ClipLoop ? "true" : "false") +
                       "\n"
                       "    spatial = " +
                       TEString(m_IsSpatial ? "true" : "false") +
                       "\n"
                       "}\n"
                       "---EndTScript---\n";

    if (TEFileSystem::WriteAllText(tab.AssetPath, content))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

void AudioAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/AudioIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Background in Ocean Blue
    dl.AddRectFilled(min, max, TIMEGUI_COL32(25, 95, 160, 230), 4.0f);

    TEVector2 cMin(min.x + pad, min.y + pad);
    TEVector2 cMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(15, 28, 45, 255), 2.0f);

    float cx = (cMin.x + cMax.x) * 0.5f - 4.0f;
    float cy = (cMin.y + cMax.y) * 0.5f;

    // Speaker body
    dl.AddRectFilled(TEVector2(cx - 8.0f, cy - 6.0f), TEVector2(cx - 2.0f, cy + 6.0f), TIMEGUI_COL32(0, 210, 255, 255),
                     1.0f);
    dl.AddTriangleFilled(TEVector2(cx - 2.0f, cy - 6.0f), TEVector2(cx + 4.0f, cy - 11.0f),
                         TEVector2(cx + 4.0f, cy + 11.0f), TIMEGUI_COL32(0, 210, 255, 255));

    // Sound waves
    dl.AddCircle(TEVector2(cx + 4.0f, cy), 8.0f, TIMEGUI_COL32(100, 230, 255, 200), 16, 2.0f);
    dl.AddCircle(TEVector2(cx + 4.0f, cy), 14.0f, TIMEGUI_COL32(100, 230, 255, 120), 16, 1.5f);
    */
}

TE_REGISTER_ASSET_EDITOR(AudioAssetEditor);
