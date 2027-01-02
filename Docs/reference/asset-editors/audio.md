# Audio Asset Editors

Screenshots captured directly from `Resources/Media/EditorScreenshots/`. Sample serialized audio assets live under `Samples/SampleShowcase/TScript/Assets/Audio/`.

## Audio Editor

`AudioAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/Panels/AudioAssetEditor.cpp`) manages imported `.wav`, `.mp3`, `.ogg`, and `.flac` clips (`.teasset` wrapper), waveform preview, playback controls, bus routing, and default volume/pitch metadata.

![Audio Asset Editor](../../../Resources/Media/EditorScreenshots/AudioClip.png)

## Audio Bus Editor

`AudioBusAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/AudioBusAssetEditor.cpp`) configures named mixer buses routed under `Master`, controlling gain, mute/solo behavior, and parent bus hierarchy.

![Audio Bus Asset Editor](../../../Resources/Media/EditorScreenshots/AudioBusAsset.png)
