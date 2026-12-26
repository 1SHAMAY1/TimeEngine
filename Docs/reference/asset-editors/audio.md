# Audio Asset Editors

Screenshots captured directly from `Resources/Media/EditorScreenshots/OpenGL/`.

## Audio Editor

`AudioAssetEditor` (`Engine/Source/Framework/Application/Include/Editor/Panels/AudioAssetEditor.hpp`) manages imported `.wav`, `.mp3`, `.ogg`, and `.flac` clips (`.teasset` wrapper), waveform preview, playback controls, bus routing, and default volume/pitch metadata.

![Audio Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/AudioClip.png)

## Audio Bus Editor

`AudioBusAssetEditor` (`Engine/Source/Framework/Application/Include/AudioBusAssetEditor.hpp`) configures named mixer buses routed under `Master`, controlling gain, mute/solo behavior, and parent bus hierarchy.

![Audio Bus Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/AudioBusAsset.png)
