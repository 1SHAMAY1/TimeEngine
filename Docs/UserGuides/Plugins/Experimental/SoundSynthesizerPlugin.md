# SoundSynthesizerPlugin User Guide

**Location:** `Plugins/Experimental/SoundSynthesizerPlugin/`  
**Category:** Experimental Plugin (Procedural Audio & Synth Studio)  
**Status:** Active (DSP engine, sequencer, parameter collections, and asset editor)

---

## 1. Plain-English Overview

**SoundSynthesizerPlugin** lets you **generate sound effects and music procedurally** using built-in synth engines (Unison, FM, Additive, Karplus-Strong plucked strings) instead of importing large `.wav` files.

- **When to use it:** For retro chiptune SFX, dynamic footsteps, procedural UI blips, or adaptive musical stems.
- **Key files:** `SoundSynthAsset`, `SoundSynthAssetEditor`, `SoundDSP`, `SoundSequencer`, `SoundScoreAsset`, `SoundModuleAsset`, `SoundParamCollectionAsset`.

---

## 2. Settings & Modes Permutation Matrix

### A. Synth Engine Modes (`ESynthEngineMode`)
| If you want... | Set `ESynthEngineMode` to... |
|---|---|
| **Thick leads / pads** | `Unison` |
| **Metallic bells / sci-fi tones** | `FM` |
| **Harmonic organs / chimes** | `Additive` |
| **Plucked guitar / harp strings** | `KarplusStrong` |

### B. Waveforms (`EOscWaveform`) & Filters (`EFilterType`)
- **Waveforms:** `Sine`, `Square`, `Sawtooth`, `Triangle`, `WhiteNoise`, `PinkNoise`.
- **Filters:** `LowPass`, `HighPass`, `BandPass`, `Notch`.

### C. Quality Tiers (`ESynthQualityTier`)
| Tier | Sample Rate | Max Voices | Max Unison | Chorus | Delay | Reverb (Taps) |
|---|---|---|---|---|---|---|
| `Low` | `22050 Hz` | `8` | `1` | Off | Off | On (2) |
| `Medium` | `44100 Hz` | `16` | `3` | Off | On | On (3) |
| `High` / `Auto` | `44100 Hz` | `32` | `5` | On | On | On (4) |
| `Ultra` | `48000 Hz` | `64` | `7` | On | On | On |

---

## 3. Step-by-Step Recipes

### Recipe A: Quick Retro Laser / UI Blip
1. Create a `SoundSynthAsset` and open it in `SoundSynthAssetEditor`.
2. Pick `ESynthEngineMode = Unison` with `EOscWaveform = Square` (or `Sawtooth`).
3. Apply a `LowPass` filter and audition your sound.

---

## 4. Common Mistakes & Troubleshooting

- **Audio crackles on a low-end PC:** Drop `ESynthQualityTier` to `Low` (`22050 Hz`, 8 voices, chorus/delay off).
- **No sound when changing parameters:** Ensure you are triggering a note/sequence in `SoundSequencer` or auditioning in the editor.
