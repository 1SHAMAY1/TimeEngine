#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Audio/AudioBusAsset.hpp"
#include "Audio/AudioEngine.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

static void DrawAudioBusEditor(AssetEditorTabComponent &tab)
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
    TimeGUI::BeginRow(8.0f);
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "AudioBus: " + busAsset->BusName);
    TimeGUI::TextMuted("(" + tab.AssetPath.GetFilename() + ")");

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

    if (EditorUtils::SuccessIconButton("Save (Ctrl+S)", "UI/SaveIcon", TEVector2(126.0f, 24.0f)))
    {
        AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();

    bool dirty = false;

    EditorUtils::BeginCard("##AudioBusIdentityCard", "Bus Identity & Routing", true,
                           "Configure the unique bus name and parent mixer bus routing target.");

    if (TimeGUI::InputText("Bus Name", busAsset->BusName))
        dirty = true;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Parent Bus");
    TEString parentPreview = busAsset->ParentBusName.IsEmpty() ? "Master" : busAsset->ParentBusName;
    if (TimeGUI::BeginCombo("##ParentBusCombo", parentPreview))
    {
        bool isMaster = (busAsset->ParentBusName == "Master" || busAsset->ParentBusName.IsEmpty());
        if (TimeGUI::Button(isMaster ? "> Master" : "  Master"))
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
                bool sel = (busAsset->ParentBusPath == filePath);
                if (EditorUtils::SelectableArrowItem(filePath.GetFilename(), sel))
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
            bool sel = (busAsset->ParentBusName == liveName);
            if (EditorUtils::SelectableArrowItem(liveName, sel))
            {
                busAsset->ParentBusName = liveName;
                busAsset->ParentBusPath = "";
                dirty = true;
            }
            listedBuses.Add(liveName);
        }
        TimeGUI::EndCombo();
    }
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
    TimeGUI::EndRow();
    EditorUtils::EndCard();

    EditorUtils::BeginCard("##AudioBusMixerCard", "Mixer Strip", true,
                           "Adjust bus volume, pitch multiplier, mute/solo state, and view effective gain.");

    if (TimeGUI::SliderFloat("Volume##BusVolume", &busAsset->Volume, 0.0f, 2.0f))
        dirty = true;

    if (TimeGUI::SliderFloat("Pitch##BusPitch", &busAsset->Pitch, 0.25f, 4.0f))
        dirty = true;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Channel State");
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
    TimeGUI::EndRow();

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Effective Gain:");
    float32 effGain = AudioEngine::GetEffectiveBusGain(busAsset->BusName);
    TimeGUI::TextColored(TEColor(0.3f, 0.9f, 0.5f, 1.0f), TEString::FromFloat(effGain, 2));
    TimeGUI::EndRow();
    EditorUtils::EndCard();

    EditorUtils::BeginCard("##AudioBusVoiceCard", "Voice Cap & Ducking", true,
                           "Limit concurrent voices on this bus and configure sidechain ducking.");

    if (TimeGUI::DragInt("Max Voices##MaxVoices", &busAsset->MaxConcurrentVoices, 1.0f, 0, 128))
        dirty = true;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text("Duck Target Bus");
    TEString duckPreview = busAsset->DuckingTargetBus.IsEmpty() ? "[None]" : busAsset->DuckingTargetBus;
    static TEString s_DuckSearch;
    if (TimeGUI::BeginCombo("##DuckTargetCombo", duckPreview))
    {
        TimeGUI::InputText("##DuckTargetSearch", s_DuckSearch, "Search buses...");
        TimeGUI::Separator();

        if (EditorUtils::SelectableArrowItem("[None]", busAsset->DuckingTargetBus.IsEmpty()))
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
            bool sel = (busAsset->DuckingTargetBus == candidate);
            if (EditorUtils::SelectableArrowItem(candidate, sel))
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
    TimeGUI::EndRow();

    if (TimeGUI::SliderFloat("Duck Amount##DuckAmount", &busAsset->DuckingAmount, 0.0f, 1.0f))
        dirty = true;
    const size_t activeVoices =
        AudioEngine::IsInitialized() ? AudioEngine::GetActiveBusVoiceCount(busAsset->BusName) : 0;
    const float32 duckGain = AudioEngine::GetBusDuckGain(busAsset->BusName);
    TimeGUI::TextMuted("Live: " + TEString::FromUInt64(TECast<uint64>(activeVoices)) +
                       " active voice(s) | Duck Gain: " + TEString::FromFloat(duckGain, 2));
    EditorUtils::EndCard();

    if (dirty)
    {
        AudioEngine::RegisterBus(busAsset->BusName, busAsset->ParentBusName, busAsset->Volume, busAsset->Pitch,
                                 busAsset->bMuted, busAsset->bSolo, busAsset->MaxConcurrentVoices,
                                 busAsset->DuckingTargetBus, busAsset->DuckingAmount);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

static AssetEditorDescriptorComponent BuildAudioBusEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "AudioBusAsset";
    desc.Category = "Audio";
    desc.Description = "AudioBus Asset: Data-driven audio submix bus with volume/pitch, mute/solo, and ducking.";
    desc.ReflectedTypeName = "AudioBusAsset";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "AudioBusAsset: " + name + "\nBusName: " + name +
               "\nParentBusName: Master\nParentBusPath: \nVolume: 1.0\nPitch: 1.0\n"
               "Muted: false\nSolo: false\nMaxConcurrentVoices: 0\n"
               "DuckingTargetBus: \nDuckingAmount: 0.0\n";
    };
    desc.DrawEditorFn = &DrawAudioBusEditor;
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
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/AudioIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(AudioBusAsset, BuildAudioBusEditorDesc)
