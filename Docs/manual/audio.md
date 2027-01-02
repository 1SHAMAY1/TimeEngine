# Audio & Mixing

TimeEngine's cross-platform audio engine (`Engine/Source/Runtime/Core/Include/Audio/`) is powered by **miniaudio** (`ThirdParty/miniaudio/`) behind `AudioEngine`, `AudioWorld`, `TEAudioClipAsset`, and `AudioBusAsset`.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/AudioClip.png" alt="Audio Clip Editor" />
    <p><strong>AudioClip Editor</strong> — Waveform preview, playback, and bus routing.</p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/AudioBusAsset.png" alt="Audio Bus Editor" />
    <p><strong>AudioBus Editor</strong> — Hierarchical gain and mute/solo mixing under <code>Master</code>.</p>
  </div>
</div>

## Core Concepts

- **Audio Clip (`.teasset`):** Wraps an imported `.wav`, `.mp3`, `.ogg`, or `.flac` file with playback metadata. Edit and preview clips in the [Audio Editor](/reference/asset-editors/audio#audio-editor).
- **Audio Bus (`.teasset`):** Defines a named mixer channel routed hierarchically under the built-in `Master` bus (for example, `BGM`, `SFX`, `Ambience`, `UI`). Configure volume, mute/solo, and routing in the [Audio Bus Editor](/reference/asset-editors/audio#audio-bus-editor).
- **Spatial Attenuation:** Sounds with `Spatial = true` attenuate and pan automatically based on the 2D distance between an `AudioSource2DComponent` and the active `AudioListenerComponent`.

## Scene Components

### `AudioListenerComponent`

Header: `Engine/Source/Runtime/Scene/Include/AudioListenerComponent.hpp`

Attach to the player or main camera entity so `AudioWorld` knows where the player's ears are positioned:
- `Active` (`bool`, default `true`) — designates this entity as the active spatial listener.

### `AudioSource2DComponent`

Header: `Engine/Source/Runtime/Scene/Include/AudioSource2DComponent.hpp`

Attach to any entity that emits sound effects, ambience, or music:

| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `ClipPath` | `TEString` | `""` | Path to the Audio `.teasset` clip. |
| `BusName` | `TEString` | `"SFX"` | Target `AudioBus` name (routes under `Master`). |
| `Volume` | `float` | `1.0f` | Linear gain multiplier. |
| `Pitch` | `float` | `1.0f` | Playback pitch/speed multiplier. |
| `Pan` | `float` | `0.0f` | Stereo pan (`-1.0` left to `+1.0` right) for non-spatial sounds. |
| `Loop` | `bool` | `false` | Loop playback continuously. |
| `PlayOnStart` | `bool` | `false` | Start playing automatically when Play mode begins. |
| `Spatial` | `bool` | `true` | Enable 2D distance attenuation and stereo panning relative to the listener. |
| `MinDistance` | `float` | `1.0f` | Distance within which the clip plays at full volume. |
| `MaxDistance` | `float` | `50.0f` | Distance at which attenuation reaches its floor. |
| `RollOff` | `float` | `1.0f` | Attenuation curve steepness factor. |

## Starter Audio Library

TimeEngine ships a starter library of **44.1 kHz, 16-bit PCM WAV** files under `Resources/Audio/`:
- `Resources/Audio/SampleTone.wav` — reference tone for `AudioAssetEditor`
- `Resources/Audio/BGM/` — 8 background music tracks
- `Resources/Audio/Ambience/` — 3 looping environmental beds (Wind, Campfire, Waterfall)
- `Resources/Audio/SFX/` — 12 2D gameplay sound effects
- `Resources/Audio/UI/` — 5 UI interaction sounds
- `Resources/Audio/Footsteps/` — Grass and Stone footsteps

Pre-configured `.teasset` buses, audio cues, synth instruments, and scores live in `Samples/SampleShowcase/TScript/Assets/Audio/`.

## Headless / CI Runs

Pass `--nosound` to `TimeEditor` to disable audio device initialization in headless or CI environments.

## Related Documentation

- [Audio Editors Reference](/reference/asset-editors/audio)
- [Experimental Audio Plugins](/plugins/experimental/world-and-audio) — `SoundSynthesizerPlugin` and `TextToAudioPlugin`.
