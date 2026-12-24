# PCGPlugin User Guide

**Location:** `Plugins/Experimental/PCGPlugin/`  
**Category:** Experimental Plugin (Procedural Content Generation)  
**Status:** Active (deterministic, zero-graph, potato-PC-safe PCG engine & editor)

---

## 1. Plain-English Overview

**PCGPlugin** generates levels, foliage scatter, chunks, and tile grids **deterministically** from simple settings and texture masks — no messy node graphs required.

- **When to use it:** Whenever you want repeatable procedural worlds, dungeon layouts, side-scroller chunks, or scattered props.
- **Built-in registered modes (`PCGModeRegistry`):** `"Scatter"`, `"OpenWorldChunk"`, `"LinearLevel"`, `"SideScroller"` (and custom modes can be registered at runtime).

---

## 2. Settings & Modes Permutation Matrix

### A. Generator Placement Modes (`EPCGGeneratorMode`)
| If you want... | Set `EPCGGeneratorMode` to... |
|---|---|
| **Evenly spaced tiles / props** | `Grid` |
| **Quick organic scatter** | `RandomScatter` |
| **Natural non-overlapping spacing** | `PoissonDisk` |

### B. Quality Tiers (`EPCGQualityTier`)
| Tier | Points | Grid | Noise Octaves | Best For |
|---|---|---|---|---|
| `Low` | `512` | `32x32` | 1-octave | Potato-PC / mobile |
| `Medium` | `2,048` | `64x64` | 2-octave FBM | Standard laptops |
| `High` | `8,192` | `128x128` | 4-octave FBM | Desktop |
| `Ultra` | `32,768` | `256x256` | 5-octave FBM | High-end |
| `Auto` | Auto | Auto | Auto | Automatic selection |

### C. Cell Flags (`EPCGCellFlags`)
`Walkable`, `Solid`, `Liquid`, `Climbable`, `Stair`, `Ledge`, `Cliff`, `OneWay`.

---

## 3. Step-by-Step Recipes

### Recipe A: Scatter Trees Using a Texture Mask
1. Create a `PCGAsset` (`.teasset`).
2. Choose mode `"Scatter"` with `EPCGGeneratorMode = PoissonDisk`.
3. Provide a `PCGTextureMask` (normalized `0.0..1.0` alpha density values) to control where trees can spawn.
4. Pick `EPCGQualityTier = Medium` (or `Low` for fast testing) and generate.

---

## 4. Common Mistakes & Troubleshooting

- **Generation feels slow on older hardware:** Lower `EPCGQualityTier` to `Low` (512 pts, 32x32 grid).
- **Nothing spawns with a texture mask:** Ensure `PCGTextureMask` has `Width > 0`, `Height > 0`, and `AlphaValues.Size() == Width * Height`.
