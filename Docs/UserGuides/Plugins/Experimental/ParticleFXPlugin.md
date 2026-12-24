# ParticleFXPlugin User Guide

**Location:** `Plugins/Experimental/ParticleFXPlugin/`  
**Category:** Experimental Plugin (2D/FX Particle Systems)  
**Status:** Active (emitter, attribute set, and editor support)

---

## 1. Plain-English Overview

**ParticleFXPlugin** provides customizable **particle emitters** for visual effects like sparks, smoke, fire, magic bursts, and rain.

- **When to use it:** Whenever you want lightweight dynamic visual polish without baking FlipBook animations for every effect.
- **Key parts in `src/`:** `ParticleAttributeSet` and `ParticleEmitter` (plus emitter editor/rendering hooks in the plugin folder).

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Configure on `ParticleEmitter` / `ParticleAttributeSet` |
|---|---|
| **Continuous ambient effect** (rain, embers, smoke) | Keep emission running continuously with moderate lifetime |
| **One-shot impact burst** (sparks, explosion) | Emit a burst on impact with short lifetime |
| **Custom look & feel** | Adjust attributes inside `ParticleAttributeSet` (color, size, velocity, lifetime) |

---

## 3. Step-by-Step Recipes

### Recipe A: Add a Basic Emitter Effect
1. Enable `ParticleFXPlugin`.
2. Create or attach a particle emitter with a `ParticleAttributeSet`.
3. Tune spawn rate, velocity, size, and lifetime until the effect matches your game's style.

---

## 4. Common Mistakes & Troubleshooting

- **Particles never appear:** Check that the plugin is loaded, the emitter is active, and spawn rate/lifetime are greater than zero.
- **Performance drops with many emitters:** Lower particle counts and lifetimes, especially on overlapping effects.
