#include "PreRequisites.h"
#include "AudioBusAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Audio/AudioEngine.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET_EDITOR(AudioBusAssetEditor)

void AudioBusAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/AudioIcon", min, max);
}

void AudioBusAssetEditor::DrawEditor(EditorTab &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    AudioBusAsset *busAsset = world.GetData<AudioBusAsset>(tab.LoadedAssetHandle);
    if (!busAsset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
        {
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "AudioBusAsset");
        }
        else
        {
            TEString stem = tab.AssetPath.GetStem();
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "AudioBusAsset",
                                           stem.IsEmpty() ? "NewAudioBus" : stem, tab.AssetPath);
        }
        busAsset = world.GetData<AudioBusAsset>(tab.LoadedAssetHandle);
        if (!busAsset)
            return;
        AudioEngine::RegisterBus(busAsset->BusName, busAsset->ParentBusName, busAsset->Volume, busAsset->Pitch,
                                 busAsset->bMuted, busAsset->bSolo, busAsset->MaxConcurrentVoices,
                                 busAsset->DuckingTargetBus, busAsset->DuckingAmount);
    }

    // Top Header Toolbar
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "AudioBus: %s", busAsset->BusName.c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.GetFilename().c_str());

    float32 availHeader = TimeGUI::GetContentRegionAvail().x;
    if (availHeader > 246.0f)
        TimeGUI::SameLine(TimeGUI::GetCursorPosX() + availHeader - 238.0f);
    if (EditorUtils::PrimaryIconButton("Test Bus", "Playback/PlayButtonIcon", TEVector2(102.0f, 24.0f)))
    {
        if (!AudioEngine::IsInitialized())
            AudioEngine::Initialize();
        AudioEngine::RegisterBus(busAsset->BusName, busAsset->ParentBusName, busAsset->Volume, busAsset->Pitch,
                                 busAsset->bMuted, busAsset->bSolo, busAsset->MaxConcurrentVoices,
                                 busAsset->DuckingTargetBus, busAsset->DuckingAmount);

        float32 gain = AudioEngine::GetEffectiveBusGain(busAsset->BusName);
        float32 pitch = AudioEngine::GetEffectiveBusPitch(busAsset->BusName);
        const uint32 sampleRate = 44100;
        const uint32 frameCount = sampleRate / 3; // ~0.33s audition tone
        TEArray<float32> pcm;
        pcm.Resize(frameCount * 2);
        float32 freq = 440.0f * pitch;
        for (uint32 i = 0; i < frameCount; ++i)
        {
            float32 t = TECast<float32>(i) / TECast<float32>(sampleRate);
            float32 env = 1.0f - (TECast<float32>(i) / TECast<float32>(frameCount));
            float32 s = Sin(2.0f * 3.14159265f * freq * t) * 0.25f * gain * env;
            pcm[i * 2] = s;
            pcm[i * 2 + 1] = s;
        }
        AudioEngine::SubmitPCMFrames(pcm.Data(), frameCount, sampleRate, 2);
    }

    TimeGUI::SameLine();
    if (EditorUtils::SuccessIconButton("Save (Ctrl+S)", "UI/SaveIcon", TEVector2(126.0f, 24.0f)))
    {
        AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }

    const float32 fieldStartX = 140.0f;
    const float32 fieldWidth = Max(120.0f, TimeGUI::GetContentRegionAvail().x - fieldStartX - 16.0f);
    bool dirty = false;

    // ── Bus Identity & Routing ───────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Bus Identity & Routing");

    TimeGUI::Text("Bus Name");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldWidth);
    if (TimeGUI::InputText("##BusName", busAsset->BusName))
        dirty = true;

    TimeGUI::Text("Parent Bus");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldWidth - 34.0f);
    TEString parentPreview = busAsset->ParentBusName.IsEmpty() ? "Master" : busAsset->ParentBusName;
    if (TimeGUI::BeginCombo("##ParentBusCombo", parentPreview.c_str()))
    {
        if (TimeGUI::Selectable("Master", busAsset->ParentBusName == "Master" || busAsset->ParentBusName.IsEmpty()))
        {
            busAsset->ParentBusName = "Master";
            busAsset->ParentBusPath = "";
            dirty = true;
        }
        TEArray<TEString> listedBuses;
        listedBuses.Add("Master");
        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> busFiles = TEFileSystem::GetFiles(assetDir, ".teasset", true);
            for (const auto &filePath : busFiles)
            {
                if (!AssetRegistry::MatchesAssetType(filePath, "AudioBusAsset"))
                    continue;
                TEString stem = filePath.GetStem();
                if (stem == busAsset->BusName || stem == "Master")
                    continue;
                if (TimeGUI::Selectable(filePath.GetFilename().c_str(), busAsset->ParentBusPath == filePath))
                {
                    busAsset->ParentBusName = stem;
                    busAsset->ParentBusPath = filePath;
                    dirty = true;
                }
                listedBuses.Add(stem);
            }
        }
        TEArray<TEString> liveBuses = AudioEngine::GetRegisteredBusNames();
        for (const auto &liveName : liveBuses)
        {
            if (liveName == busAsset->BusName || listedBuses.Contains(liveName))
                continue;
            if (TimeGUI::Selectable(liveName.c_str(), busAsset->ParentBusName == liveName))
            {
                busAsset->ParentBusName = liveName;
                busAsset->ParentBusPath = "";
                dirty = true;
            }
            listedBuses.Add(liveName);
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryIconButton("##BrowseParentBus", "Assets/Core/FolderIcon", TEVector2(28.0f, 22.0f)))
    {
        EditorUtils::FileBrowserConfig cfg;
        cfg.Title = "Select Parent AudioBus (.teasset)";
        cfg.ActionButtonText = "Select";
        cfg.InitialDirectory = Project::GetAssetDirectory();
        cfg.FilterExtension = ".teasset";
        cfg.AllowFilenameInput = false;
        AssetHandle handle = tab.LoadedAssetHandle;
        TEString assetPath = tab.AssetPath;
        EditorUtils::OpenFileBrowser(cfg,
                                     [handle, assetPath](const TEString &selectedPath)
                                     {
                                         if (auto *b = AssetWorld::Get().GetData<AudioBusAsset>(handle))
                                         {
                                             b->ParentBusPath = selectedPath;
                                             b->ParentBusName = selectedPath.GetStem();
                                             AssetEditorRegistry::MarkAssetDirty(assetPath, true);
                                         }
                                     });
    }

    // ── Mixer Strip ──────────────────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Mixer Strip");

    TimeGUI::Text("Volume");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldWidth);
    if (TimeGUI::SliderFloat("##BusVolume", &busAsset->Volume, 0.0f, 2.0f, "%.2f"))
        dirty = true;

    TimeGUI::Text("Pitch");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldWidth);
    if (TimeGUI::SliderFloat("##BusPitch", &busAsset->Pitch, 0.25f, 4.0f, "%.2fx"))
        dirty = true;

    TimeGUI::Text("Channel State");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    if (busAsset->bMuted)
    {
        if (EditorUtils::DangerButton("Muted (Click to Unmute)", TEVector2(170.0f, 24.0f)))
        {
            busAsset->bMuted = false;
            dirty = true;
        }
    }
    else
    {
        if (EditorUtils::WarningButton("Mute", TEVector2(80.0f, 24.0f)))
        {
            busAsset->bMuted = true;
            dirty = true;
        }
    }
    TimeGUI::SameLine();
    if (busAsset->bSolo)
    {
        if (EditorUtils::SuccessButton("Solo: ON", TEVector2(90.0f, 24.0f)))
        {
            busAsset->bSolo = false;
            dirty = true;
        }
    }
    else
    {
        if (TimeGUI::Button("Solo: OFF", TEVector2(90.0f, 24.0f)))
        {
            busAsset->bSolo = true;
            dirty = true;
        }
    }

    TimeGUI::Text("Effective Gain");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    float32 effGain = AudioEngine::GetEffectiveBusGain(busAsset->BusName);
    TimeGUI::TextColored(TEColor(0.3f, 0.9f, 0.5f, 1.0f), "%.2f", effGain);

    // ── Voice Cap & Ducking ──────────────────────────────────────────────────
    EditorUtils::DrawSectionHeader("Voice Cap & Ducking");

    TimeGUI::Text("Max Voices");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldWidth);
    if (TimeGUI::DragInt("##MaxVoices", &busAsset->MaxConcurrentVoices, 1.0f, 0, 128))
        dirty = true;

    TimeGUI::Text("Duck Target Bus");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldWidth);
    TEString duckPreview = busAsset->DuckingTargetBus.IsEmpty() ? "[None]" : busAsset->DuckingTargetBus;
    static TEString s_DuckSearch;
    if (TimeGUI::BeginCombo("##DuckTargetCombo", duckPreview.c_str()))
    {
        TimeGUI::SetNextItemWidth(Max(120.0f, fieldWidth - 16.0f));
        TimeGUI::InputTextWithHint("##DuckTargetSearch", "Search buses...", s_DuckSearch);
        TimeGUI::Separator();

        if (TimeGUI::Selectable("[None]", busAsset->DuckingTargetBus.IsEmpty()))
        {
            busAsset->DuckingTargetBus = "";
            dirty = true;
        }

        TEArray<TEString> listedDuckBuses;
        auto offerDuckBus = [&](const TEString &candidate)
        {
            if (candidate.IsEmpty() || candidate == busAsset->BusName || listedDuckBuses.Contains(candidate))
                return;
            if (!s_DuckSearch.IsEmpty() && !candidate.Contains(s_DuckSearch, ESearchCase::IgnoreCase))
                return;
            if (TimeGUI::Selectable(candidate.c_str(), busAsset->DuckingTargetBus == candidate))
            {
                busAsset->DuckingTargetBus = candidate;
                dirty = true;
            }
            listedDuckBuses.Add(candidate);
        };

        offerDuckBus("Master");
        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> busFiles = TEFileSystem::GetFiles(assetDir, ".teasset", true);
            for (const auto &filePath : busFiles)
            {
                if (AssetRegistry::MatchesAssetType(filePath, "AudioBusAsset"))
                    offerDuckBus(filePath.GetStem());
            }
        }
        TEArray<TEString> liveBuses = AudioEngine::GetRegisteredBusNames();
        for (const auto &liveName : liveBuses)
            offerDuckBus(liveName);

        TimeGUI::EndCombo();
    }

    TimeGUI::Text("Duck Amount");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldWidth);
    if (TimeGUI::SliderFloat("##DuckAmount", &busAsset->DuckingAmount, 0.0f, 1.0f, "%.2f"))
        dirty = true;
    TimeGUI::TextDisabled("Note: Voice cap & ducking are forwarded to AudioEngine; DSP auto-mix pending.");

    if (dirty)
    {
        AudioEngine::RegisterBus(busAsset->BusName, busAsset->ParentBusName, busAsset->Volume, busAsset->Pitch,
                                 busAsset->bMuted, busAsset->bSolo, busAsset->MaxConcurrentVoices,
                                 busAsset->DuckingTargetBus, busAsset->DuckingAmount);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}
