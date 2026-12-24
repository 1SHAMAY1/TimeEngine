# Audio Asset Editors

> Everything you need to play sound effects, music, voice lines, and mix them cleanly in TimeEngine.  
> For procedural sound synthesis and text-to-speech, see [SoundSynthesizerPlugin](../Plugins/Experimental/SoundSynthesizerPlugin.md) and [TextToAudioPlugin](../Plugins/Experimental/TextToAudioPlugin.md).

---

## Which Audio Asset Should I Use?

| If you want to... | Use this guide | File Extension | Imports |
|---|---|---|---|
| Play a sound effect, music track, or ambient loop (and tweak its volume, pitch, looping, or 3D mode) | [Audio Editor](Audio/AudioEditor.md) | `.teaudio` | `.wav`, `.mp3`, `.ogg`, `.flac` |
| Group sounds into mixer channels (like `SFX`, `Music`, `VO`), adjust group volume/pitch, mute/solo them, or set up ducking | [AudioBus Editor](Audio/AudioBusEditor.md) | `.teaudiobus` | — |

---

## Audio Signal Flow

Here is how sound travels from your audio file on disk to the player's speakers:

```mermaid
flowchart LR
    A["Raw Audio File (.wav, .mp3, .ogg, .flac)"] --> B["Audio Asset (.teaudio)"]
    B --> C["AudioBus (.teaudiobus) e.g. SFX / Music / VO"]
    C --> D["Parent AudioBus (e.g. Master)"]
    D --> E["AudioEngine (miniaudio) -> Speakers"]
```

1. **Raw Audio File**: Your `.wav`, `.mp3`, `.ogg`, or `.flac` recording.
2. **Audio Asset (`.teaudio`)**: A lightweight sound cue wrapper that points to the raw file and stores default **Volume**, **Pitch**, **Loop**, and **Spatial 3D** settings.
3. **AudioBus (`.teaudiobus`)**: A mixer channel that groups sounds together with shared volume, pitch, mute/solo, voice cap, and ducking settings.
4. **Parent Bus & Master**: Every submix bus feeds up into its **Parent Bus** (defaulting to `Master`) before reaching the speakers through `AudioEngine`.

---

## Dedicated Guides

- [Audio Editor (`AudioAssetEditor`, `.teaudio`)](Audio/AudioEditor.md) — Import clips, preview waveforms, tune volume/pitch/loop/3D flags, and fix missing clip paths.
- [AudioBus Editor (`AudioBusAssetEditor`, `.teaudiobus`)](Audio/AudioBusEditor.md) — Build your mixer hierarchy, audition buses with a test tone, mute/solo channels, and configure voice caps & ducking.
