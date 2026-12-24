# FlipBook Animation Editor (`.teflipbook`)

> **What it is:** The FlipBook Animation Editor builds frame-by-frame 2D animations from a sliced SpriteSheet, with playback speed, looping modes, and gameplay event notifies.  
> **Supported Imports:** None  
> **Reimport Support:** No  
> **Connects to:** [SpriteSheet Editor](SpriteSheetEditor.md) (input) -> `FlipBookComponent` / `AnimationStateMachine2D`

---

## 1. Plain-English Overview

A **FlipBook (`.teflipbook`)** is a playable 2D animation sequence. You pick a `.tesheet`, choose which frames play in what order, set the speed (**FPS**), pick a **Loop Mode**, and optionally attach **Notify Events** (like `Footstep` or `HitboxOn`) to specific frames.

---

## 2. Settings & Modes Permutation Matrix

### Loop Modes

| If you want the animation to... | Loop Mode | Example |
|---|---|---|
| **Repeat forever** from frame 1 to the end | `Looping` | Idle, Run, Walk, Torch flame |
| **Play once and stop** on the last frame | `Once` | Death, Opening a chest, Attack |
| **Play forward, then backward** smoothly | `PingPong` | Floating gem, Breathing idle |

### Building Frames

| If you want to... | Button / Action |
|---|---|
| **Add every frame from the SpriteSheet in order** | Pick the SpriteSheet (auto-fills if empty) or click **Select All Serial** |
| **Build a custom frame order** (e.g. 1, 2, 3, 2) | Click individual grid cells in **Click Grid Cells to Append Frames** |
| **Start over** | Click **Clear Frames** |
| **Trigger gameplay code on a specific frame** | Select the frame in the sequencer strip, then type a name in **Frame # Notify** (e.g. `Footstep`, `HitboxOn`) |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a looping walk cycle
1. Open your `.teflipbook` asset.
2. On the right panel under **Source SpriteSheet**, pick your `.tesheet` asset.
   - If the FlipBook had 0 frames, it automatically adds every frame from the sheet!
3. At the top, set **FPS** (e.g. `12`) and **Loop Mode** = `Looping`.
4. Click **Play** in the **Live Animation Preview** to test it.
5. Click **Save (Ctrl+S)**.

### Recipe B: Add a footstep sound event on frame 3
1. Pause playback and click **#3** in the **Animation Sequencer & Event Notifies** strip on the bottom-left (or use `<< Prev` / `Next >>`).
2. In the **Frame #3 Notify:** box below the strip, type `Footstep`.
3. An orange diamond marker appears on frame **#3**.
4. Click **Save (Ctrl+S)**.

---

## 4. Common Mistakes & Troubleshooting

- **Preview says `"Preview texture unavailable"`.**  
  The linked SpriteSheet's `.tetexture` isn't loaded or is missing. Re-select the SpriteSheet on the right panel or check the source texture in the [Texture Editor](TextureEditor.md).
- **The animation plays too fast or too slow.**  
  Adjust the **FPS** slider (`1` – `60`) at the top toolbar.
- **I clicked Play on a `Once` animation and it didn't restart.**  
  When `Once` reaches the end, clicking **Play** resets `PlaybackTime` to `0.0s` and plays it again from the start.
- **Changes weren't saved.**  
  Click **Save (Ctrl+S)** in the top-right corner of the editor.
