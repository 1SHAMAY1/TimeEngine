# Audio Asset Editors

> Covers **2 core editors**: Audio (`.teaudio`) and AudioBus (`.teaudiobus`).  
> For procedural DSP audio graphs and TTS, see [SoundSynthesizerPlugin](../Plugins/Experimental/SoundSynthesizerPlugin.md) and [TextToAudioPlugin](../Plugins/Experimental/TextToAudioPlugin.md).

---

## Quick Reference

| Editor | Extension | Imports | Base Class | Runtime Header |
|---|---|---|---|---|
| **Audio** | `.teaudio` | `.wav`, `.mp3`, `.ogg`, `.flac` | `AssetEditor` | `Audio/AudioEngine.hpp` |
| **AudioBus** | `.teaudiobus` | — | `AssetEditor` | `Audio/AudioBusAsset.hpp` |

---

## 1. Audio (`AudioAssetEditor`)
- **Designer:**
  - Drag or import `.wav`, `.mp3`, `.ogg`, or `.flac` files in Content Browser to generate `.teaudio` clip/cue assets.
  - Preview playback directly in the editor tab, inspect clip metadata, and tune default gain/pitch/looping/routing bus.
  - Save with `Ctrl+S` or the toolbar **Save** button.
- **Programmer:**
  - Header: `Engine/Source/Framework/Application/Include/Editor/Panels/AudioAssetEditor.hpp`
  - Runtime playback runs through `AudioEngine` (`Engine/Source/Runtime/Core/Include/Audio/AudioEngine.hpp`, backed by `miniaudio`).

## 2. AudioBus (`AudioBusAssetEditor`)
- **Designer:**
  - Create hierarchical submix buses (e.g., `Master`, `SFX`, `Music`, `VO`).
  - Configure volume, pitch multiplier, **Mute** / **Solo** flags, and sidechain **Ducking** rules.
  - Save with `Ctrl+S`.
- **Programmer:**
  - Header: `Engine/Source/Framework/Application/Include/AudioBusAssetEditor.hpp`
  - Runtime asset: `AudioBusAsset` (`Audio/AudioBusAsset.hpp`), routed by `AudioEngine`.
