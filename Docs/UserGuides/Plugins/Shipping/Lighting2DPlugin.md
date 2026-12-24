# Lighting2DPlugin User Guide

**Location:** `Plugins/Shipping/Lighting2DPlugin/`  
**Category:** Shipping Plugin (2D Dynamic Lighting, Soft Shadows, Normal Mapping & 2D Radiosity)  
**Version:** `1.0.0` (Author: TimeEngine Team)  
**Project Settings:** `Rendering -> 2D Lighting` (`Lighting2DProjectSettings`)

---

## 1. Plain-English Overview

**Lighting2DPlugin** adds **dynamic 2D lights, soft shadows, normal mapping, and 2D indirect lighting (radiosity)** to your scenes. You can scale from ultra-fast mobile shadows all the way up to soft contact-hardening SDF shadows and cinematic multi-bounce 2D global illumination.

- **When to use it:** Whenever you want moody caves, glowing torches, flashlights, sunbeams, or colorful bounce light in a 2D game.
- **Where to configure global settings:** **Project Settings -> Rendering -> 2D Lighting**.

---

## 2. Settings & Modes Permutation Matrix

### A. Lighting Techniques (`ELightingTechnique`)
| If you want... | Set `ELightingTechnique` to... | Best For |
|---|---|---|
| **Maximum speed / mobile performance** | `ShadowMap1D` (Polar 1D shadow map) | Mobile, web, low-end GPUs |
| **Soft contact-hardening shadows** | `SDFRayTracing` (GPU Jump Flood SDF) | Desktop 2D indie games |
| **Cinematic color-bleed bounce light** | `Radiosity2D` (2D path-traced GI) | High-end cinematic 2D |

### B. Light Types (`ELight2DType`) & Properties (`Light2DData`)
| If you want... | Set `ELight2DType` to... | Key Properties |
|---|---|---|
| **Torch / lamp (all directions)** | `Point` | `Color`, `Intensity` (`1.0`), `Radius` (`8.0`) |
| **Flashlight / cone** | `Spot` | `Direction`, `InnerAngle` (`20.0°`), `OuterAngle` (`45.0°`) |
| **Sunlight / moonlight** | `Directional` | `Direction`, `Color`, `Intensity` |
| **Laser / neon tube** | `Line` | `Color`, `Intensity`, `Radius` |
| **Soft overhead panel** | `Area` | `Color`, `Intensity`, `SourceRadius` (`0.25`) |
| **Custom-shaped glow** | `FreeformPolygon` | `Color`, `Intensity`, `ShadowStrength` (`1.0`) |

### C. Shadow Casters (`EShadowCasterType`)
| Shape | `EShadowCasterType` |
|---|---|
| Simple box wall/crate | `BoundingBox` |
| Round pillar/barrel | `Circle` |
| Custom silhouette | `PolygonPoints` |
| Tilemap walls | `TilemapCollider` |

---

## 3. Step-by-Step Recipes

### Recipe A: Set Up a Soft-Shadow Torch Scene
1. Open **Project Settings -> Rendering -> 2D Lighting** and pick `SDFRayTracing`.
2. Add a `Point` light (`ELight2DType::Point`):
   - `Color`: warm orange
   - `Intensity`: `1.5`
   - `Radius`: `10.0`
   - `SourceRadius`: `0.35` (softer penumbra)
   - `VolumetricIntensity`: `0.2` (optional subtle haze)
3. Add a shadow caster (`BoundingBox` or `TilemapCollider`) to your walls.

### Recipe B: Flashlight Cone
1. Add a `Spot` light (`ELight2DType::Spot`).
2. Set `InnerAngle = 20.0`, `OuterAngle = 45.0`, and aim `Direction` toward where the character faces.

---

## 4. Common Mistakes & Troubleshooting

- **Shadows look too harsh or blocky:** Switch `ELightingTechnique` from `ShadowMap1D` to `SDFRayTracing` and increase `SourceRadius` (default `0.25`).
- **Spot light doesn't show a cone:** Check that `OuterAngle` is larger than `InnerAngle` and `Direction` points into the scene.
- **No shadows are cast at all:** Confirm your wall/obstacle has a shadow caster (`BoundingBox`, `Circle`, `PolygonPoints`, or `TilemapCollider`) and `ShadowStrength` is greater than `0.0`.
