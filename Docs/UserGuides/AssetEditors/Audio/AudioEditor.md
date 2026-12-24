# Audio Editor (`.teaudio`)

> Back to [Audio Asset Editors](../Audio.md)

---

## 1. What Is It? (Plain-English Overview)

An **Audio Asset** (`.teaudio`) is a small "sound cue" file that wraps a real audio recording (`.wav`, `.mp3`, `.ogg`, or `.flac`) and saves how it should play by default: how loud it is, how high or low the pitch is, whether it loops forever, and whether it plays in 3D space.

**When to use it:**
- Whenever you want a sound effect, music track, voice line, or ambient loop in your game.
- Whenever you want to tweak volume or pitch *without* re-exporting the original `.wav`/`.mp3`/`.ogg`/`.flac` file.

**What it connects to:**
- **Raw Audio Files**: `.wav`, `.mp3`, `.ogg`, or `.flac` files in your project (or engine `Resources/Audio/`).
- **AudioBus Assets (`.teaudiobus`)**: Used to group and mix sounds through channels like `SFX`, `Music`, or `VO` (see [AudioBus Editor](AudioBusEditor.md)).
- **AudioEngine (`miniaudio`)**: Plays the clip in the editor preview and at runtime.

> **Tip:** Internally, a `.teaudio` file is saved as a simple readable text block (`sound_cue`) containing `clip`, `volume`, `pitch`, `loop`, and `spatial`.

---

## 2. Settings & Modes Permutation Matrix

Every `.teaudio` asset exposes **5 core settings** in the editor:

| Setting | Range / Values | Default | What it does |
|---|---|---|---|
| **Audio Clip** (`clip`) | Path to `.wav`, `.mp3`, `.ogg`, `.flac` (or wrapper `.teaudio`) | `Resources/Audio/SampleTone.wav` | Which sound file to play. |
| **Volume** (`volume`) | `0.00` to `2.00` | `1.00` | Loudness multiplier (`1.00` = normal, `0.00` = silent, `2.00` = double gain). |
| **Pitch** (`pitch`) | `0.20` to `3.00` | `1.00` | Playback speed/pitch multiplier (`0.50` = deep/slow, `1.00` = normal, `2.00` = chipmunk/fast). |
| **Loop** (`loop`) | `false` / `true` | `false` | Repeats the clip continuously until stopped. |
| **Spatial 3D** (`spatial`) | `false` / `true` | `false` | Plays in 3D space with distance/position attenuation instead of flat 2D/stereo. |

### "If You Want X, Set A = ..., B = ..."

| If you want... | Volume | Pitch | Loop | Spatial 3D |
|---|---|---|---|---|
| **UI Click / Menu Sound** | `0.70`–`1.00` | `1.00` | `false` | `false` |
| **Background Music** | `0.40`–`0.70` | `1.00` | `true` | `false` |
| **2D One-Shot SFX** (jump, coin, hit) | `1.00` | `1.00` | `false` | `false` |
| **3D World One-Shot SFX** (explosion, door slam) | `1.00`–`1.50` | `1.00` | `false` | `true` |
| **3D Looping Ambience** (campfire, waterfall, wind) | `0.50`–`0.90` | `1.00` | `true` | `true` |
| **Deep / Heavy Monster Voice or Slow Hit** | `1.10`–`1.40` | `0.50`–`0.75` | `false` | `true` |
| **High / Fast Pickup or Combo Chime** | `0.80`–`1.00` | `1.25`–`1.80` | `false` | `false` |
| **Silent Placeholder Cue** | `0.00` | `1.00` | `false` | `false` |

---

## 3. Step-by-Step Recipes

### Recipe A: Import a Sound File and Preview It
1. Drag a `.wav`, `.mp3`, `.ogg`, or `.flac` file into the Content Browser (or open an existing `.teaudio` asset).
2. Double-click the `.teaudio` asset to open the **Audio Editor**.
3. If you want to swap the underlying sound file, click **Import...** next to the **Audio Clip** picker and choose a new `.wav`/`.mp3`/`.ogg`/`.flac` file.
4. Click **Play Preview** to hear the clip with your current Volume, Pitch, Loop, and Spatial 3D settings. The waveform bars will animate while voices are active.
5. Click **Stop All** to silence looping previews.
6. Press `Ctrl+S` (or click **Save (Ctrl+S)**).

### Recipe B: Set Up Looping Background Music
1. Open your music `.teaudio` asset.
2. Set **Volume** to `0.50` (so it doesn't overpower sound effects).
3. Keep **Pitch** at `1.00`.
4. Check **Loop**.
5. Leave **Spatial 3D** unchecked (music should sound the same everywhere).
6. Click **Save (Ctrl+S)**.

### Recipe C: Create a Heavy 3D World Impact Sound
1. Open your impact `.teaudio` asset.
2. Set **Volume** to `1.20`.
3. Set **Pitch** to `0.70` for extra weight.
4. Uncheck **Loop**.
5. Check **Spatial 3D**.
6. Click **Save (Ctrl+S)**.

---

## 4. Common Mistakes & Troubleshooting

- **"Audio file not found" / Status says `Missing`:**
  - The `clip` path does not point to an existing file. Use the **Import...** button to pick the file again, or check that the file is inside your project or engine `Resources/Audio/` folder.
- **"Failed to decode audio clip":**
  - The file exists, but `AudioEngine` (`miniaudio`) could not decode it. Make sure it is a valid, uncorrupted `.wav`, `.mp3`, `.ogg`, or `.flac` file.
- **Preview keeps playing forever:**
  - **Loop** is enabled. Click **Stop All** in the Playback section to stop active preview voices.
- **Changes aren't saved after closing the tab:**
  - Make sure you press `Ctrl+S` or click **Save (Ctrl+S)**. The editor marks the tab dirty whenever you change the clip path or any slider/checkbox.
