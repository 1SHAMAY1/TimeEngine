# Mannequin2D — Standardized 2D Character Assets

Neutral articulated pixel-art mannequins for TimeEngine templates and prototyping, designed for 1:1 parity with future 3D mannequins.

## Specs
- **Cell Size**: `32x32` RGBA (nearest-neighbor pixel art, transparent background)
- **Pivot**: Bottom-center (`x=16, y=30`) for both Side-Scroller and Top-Down
- **Palette**:
  - Outline: `#1E2329`
  - Body: `#A7B0BD` (shadow `#6E7785`, highlight `#D5DCE6`)
  - Joint markers: `#EEF2F6` / `#3A414C`
  - Accent stripe: Male Teal `#2EC4B6`, Female Coral/Amber `#FF8A5B`

## Side-Scroller (`SideScroller/Male/`, `SideScroller/Female/`)
Facing **right** (mirror horizontally for left).
- `Idle`: 2 frames (`64x32`)
- `Run`: 6 frames (`192x32`)
- `Jump`: 2 frames (`64x32`) — rising, falling
- `Dash`: 2 frames (`64x32`)
- `Sheet`: Combined grid (`192x128`), rows: `Idle`, `Run`, `Jump`, `Dash`

## Top-Down (`TopDown/Male/`, `TopDown/Female/`)
4-directional using horizontal mirroring on `Side` (faces **right**; mirror for left).
- `Idle_Down`, `Idle_Up`, `Idle_Side`: 2 frames each (`64x32`)
- `Walk_Down`, `Walk_Up`, `Walk_Side`: 4 frames each (`128x32`)
- `Sheet`: Combined grid (`128x192`), rows: `Idle_Down`, `Idle_Up`, `Idle_Side`, `Walk_Down`, `Walk_Up`, `Walk_Side`
