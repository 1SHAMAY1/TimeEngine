# AudioBus Editor (`.teaudiobus`)

> Back to [Audio Asset Editors](../Audio.md)

---

## 1. What Is It? (Plain-English Overview)

An **AudioBus Asset** (`.teaudiobus`) is a mixer channel (submix bus) that lets you control a whole group of sounds at once — for example `SFX`, `Music`, `VO` (dialogue), or `Ambience`. Instead of lowering the volume of 50 sound files one by one, you adjust their shared bus.

**When to use it:**
- Whenever you want separate volume sliders for **Music**, **SFX**, and **Dialogue** in your game.
- Whenever you want to **Mute** or **Solo** a category of sounds while testing.
- Whenever you want to define parent-child bus routing (for example: `Footsteps` → `SFX` → `Master`).

**What it connects to:**
- **Parent Bus**: Another `.teaudiobus` asset or the built-in `Master` bus.
- **AudioEngine**: Registers your bus settings live whenever you open or edit the asset, and calculates **Effective Gain** and **Effective Pitch** through the parent chain.
- **Audio Assets (`.teaudio`)**: Sounds routed to this bus inherit its gain and pitch (see [Audio Editor](AudioEditor.md)).

---

## 2. Settings & Modes Permutation Matrix

Every `.teaudiobus` asset has these sections in the editor:

| Setting | Range / Values | Default | What it does |
|---|---|---|---|
| **Bus Name** | Text (e.g. `SFX`, `Music`, `VO`) | Filename / `SFX` | The unique name of this bus. |
| **Parent Bus** | `Master`, any `.teaudiobus`, or live bus | `Master` | The upstream bus this channel feeds into. |
| **Volume** | `0.00` to `2.00` | `1.00` | Loudness multiplier for this bus. |
| **Pitch** | `0.25x` to `4.00x` | `1.00x` | Pitch/speed multiplier for this bus. |
| **Mute** | `false` / `true` | `false` | Silences this bus when muted. |
| **Solo** | `false` / `true` | `false` | Isolates this bus when soloed. |
| **Max Voices** | `0` to `128` (`0` = unlimited) | `0` | Voice cap forwarded to `AudioEngine`. |
| **Duck Target Bus** | `[None]`, `Master`, or any bus name | `[None]` | Target bus to turn down when this bus is active. |
| **Duck Amount** | `0.00` to `1.00` | `0.00` | How strongly to duck the target bus. |

> **Current Status Note:** The editor explicitly notes: *"Voice cap & ducking are forwarded to AudioEngine; DSP auto-mix pending."* You can configure and save them today, and the values are already stored and passed to `AudioEngine`.

### "If You Want X, Set A = ..., B = ..."

| If you want... | Parent Bus | Volume | Pitch | Mute | Solo | Max Voices | Duck Target / Amount |
|---|---|---|---|---|---|---|---|
| **Main SFX Bus** | `Master` | `1.00` | `1.00x` | `false` | `false` | `0` (or `32`) | `[None]` / `0.00` |
| **Sub-bus for Footsteps under SFX** | `SFX` | `0.70` | `1.00x` | `false` | `false` | `4`–`8` | `[None]` / `0.00` |
| **Background Music Bus** | `Master` | `0.60` | `1.00x` | `false` | `false` | `0` (or `2`) | `[None]` / `0.00` |
| **Voice-Over Bus that Ducks Music** | `Master` | `1.00` | `1.00x` | `false` | `false` | `0` (or `4`) | `Music` / `0.50` |
| **Temporarily Silence a Bus while Debugging** | *(any)* | *(any)* | *(any)* | `true` | `false` | *(any)* | *(any)* |
| **Listen to Only One Bus while Mixing** | *(any)* | *(any)* | *(any)* | `false` | `true` | *(any)* | *(any)* |
| **Slow-Motion Effect Bus** | `Master` | `1.00` | `0.50x` | `false` | `false` | `0` | `[None]` / `0.00` |

---

## 3. Step-by-Step Recipes

### Recipe A: Build a Simple `Master` → `SFX` → `Footsteps` Hierarchy
1. Create an AudioBus named `SFX.teaudiobus` and leave **Parent Bus** as `Master`. Save with `Ctrl+S`.
2. Create another AudioBus named `Footsteps.teaudiobus`.
3. Open **Parent Bus** dropdown and choose `SFX.teaudiobus` (or click the folder button to browse for it).
4. Lower **Volume** on `Footsteps` to `0.70` so footsteps sit nicely under louder impacts.
5. Click **Save (Ctrl+S)**. Now lowering `SFX` automatically lowers `Footsteps` too.

### Recipe B: Audition a Bus with the Test Tone
1. Open your `.teaudiobus` asset.
2. Adjust **Volume**, **Pitch**, **Mute**, or **Solo**.
3. Check the **Effective Gain** readout (shown in green) — it shows the final gain after walking up the parent chain.
4. Click **Test Bus** in the top toolbar to play a short ~0.33s audition tone using the bus's effective gain and pitch.

### Recipe C: Configure Dialogue Ducking on Music
1. Open your `VO.teaudiobus` asset.
2. Set **Duck Target Bus** to `Music` (use the search box in the dropdown if you have many buses).
3. Set **Duck Amount** to `0.50`.
4. Click **Save (Ctrl+S)**.

---

## 4. Common Mistakes & Troubleshooting

- **Test Bus plays silence:**
  - Check if **Mute** is ON (red button: `Muted (Click to Unmute)`), **Volume** is `0.00`, or a **Parent Bus** is muted/set to `0.00`. Look at the **Effective Gain** readout.
- **I can't see my new bus in the Parent Bus or Duck Target dropdown:**
  - Make sure the `.teaudiobus` file is saved inside the project's asset directory. You can also click the folder button next to **Parent Bus** to browse directly.
- **A bus can't pick itself as its own Parent or Duck Target:**
  - This is intentional to prevent circular routing loops. Pick `Master` or a different bus.
