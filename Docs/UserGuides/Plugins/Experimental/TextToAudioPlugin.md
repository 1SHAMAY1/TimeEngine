# TextToAudioPlugin User Guide

**Location:** `Plugins/Experimental/TextToAudioPlugin/`  
**Category:** Experimental Plugin (Text-to-Speech / TTS Synthesis)  
**Status:** Active (includes `TTSAsset` `.teasset` support added in commit `d665bc69`, `TTSAssetEditor`, `TTSAudioEngine`, `WinSAPIAudioBackend`, and rich-text/tag preprocessors)

---

## 1. Plain-English Overview

**TextToAudioPlugin** turns **written text into spoken audio** at runtime using Windows SAPI (`WinSAPIAudioBackend`) or custom backends implementing `ITTSAudioBackend`. It even understands **rich-text acoustic markup** (like `<color=gold>Hello!</color> <pause time="300ms"/>`) via `TTSRichTextPreprocessor` and filters speech with `TTSGameplayTagFilter`.

- **Default Asset Extension:** `.teasset` (`TTSAsset`, serialized in `Key: Value` format).
- **When to use it:** For accessibility narration, quick placeholder voice acting during prototyping, or dynamic AI dialogue.

---

## 2. Settings & Modes Permutation Matrix

### A. Speak Mode (`TTSSpeakMode`)
| If you want... | Set `TTSSpeakMode` to... | Exact Behavior |
|---|---|---|
| **Speak in the background (no game freeze)** | `Async` (default) | Non-blocking worker queue |
| **Wait until speech finishes** | `Sync` | Blocking completion on calling thread |

### B. `TTSAsset` Properties (`.teasset`)
| Property | Default | Purpose |
|---|---|---|
| `Text` | `"<color=gold>Hello!</color> <pause time=\"300ms\"/> Welcome to TimeEngine speech synthesis."` | Text (with optional markup) to speak |
| `Volume` | `1.0f` | Playback loudness (`0.0` to `1.0`) |
| `Pitch` | `1.0f` | Voice pitch (`0.5` to `2.0`) |
| `Rate` | `1.0f` | Speaking speed (`0.5` to `3.0`) |
| `EnableAcoustics` | `true` | Enables `TTSRichTextPreprocessor` prosody/pauses |

### C. `AcousticProsody` & `TTSSpeakRequest`
- `AcousticProsody`: `Pitch`, `Rate`, `Volume`, `Accent` (e.g., `"en-US"`, `"en-GB"`, `"fr-FR"`), `VoiceName`, `Emphasis` (`bool`), `Whisper` (`bool`).
- `TTSSpeakRequest`: `Priority`, `Interrupt` (`bool`), `EnableRichTextAcoustics` (`true`), `VoiceOverride`, `Spatial` (`bool`), `Position` (`TEVector2`).

---

## 3. Step-by-Step Recipes

### Recipe A: Create and Preview a Spoken Line (`.teasset`)
1. Enable `TextToAudioPlugin`.
2. Create a new **TTSAsset** (`.teasset`) in the Content Browser.
3. Open it in `TTSAssetEditor`, edit `Text`, and tune `Volume`, `Pitch`, and `Rate`.
4. Keep `EnableAcoustics = true` if using `<pause time="300ms"/>` or rich-text tags.
5. Save with `Ctrl+S`.

---

## 4. Common Mistakes & Troubleshooting

- **Game stutters when speaking:** Switch `TTSSpeakMode` from `Sync` to `Async`.
- **Rich-text tags are read out loud literally:** Make sure `EnableAcoustics` / `EnableRichTextAcoustics` is set to `true`.
- **No audio on non-Windows platforms:** The currently included backend is `WinSAPIAudioBackend`; other platforms need a custom `ITTSAudioBackend`.
