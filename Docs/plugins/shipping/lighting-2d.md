<div class="te-plugin-header">
  <img src="../../../Plugins/Shipping/Lighting2DPlugin/Resources/Icons/PluginIcon.png" alt="Lighting2DPlugin Icon" />
  <div>
    <strong>Shipping Plugin</strong> · <code>Plugins/Shipping/Lighting2DPlugin/</code>
  </div>
</div>

# Lighting2DPlugin

`Lighting2DPlugin` extends core 2D lighting (`LightComponent` and `AmbientLightComponent`) with structured light descriptors, shadow caster definitions, lighting technique selection, and a **Project Settings -> Rendering -> 2D Lighting** panel.

![2D Lighting and Post-Process Showcase](../../../Resources/Media/Screenshots/Showcase_Lighting_PostProcess.png)

## Core Types (`Lighting2DTypes.hpp`)

Path: `Plugins/Shipping/Lighting2DPlugin/src/Core/Lighting2DTypes.hpp`

### `ELight2DType`
`Point`, `Spot`, `Directional`, `Line`, `Area`, `FreeformPolygon`

### `EShadowCasterType`
`BoundingBox`, `Circle`, `PolygonPoints`, `TilemapCollider`

### `ELightingTechnique`
| Technique | Description |
| :--- | :--- |
| `ShadowMap1D` | Polar 1D coordinate shadow mapping (fast / mobile-friendly). |
| `SDFRayTracing` | GPU Signed Distance Field (Jump Flood) ray marching for contact-hardening soft shadows. |
| `Radiosity2D` | 2D path-traced multi-bounce indirect radiance and color bleed. |

### `Light2DData` Fields
`Type`, `Position`, `Color`, `Intensity` (`1.0f`), `Radius` (`8.0f`), `InnerAngle` (`20.0f`), `OuterAngle` (`45.0f`), `Direction`, `SourceRadius` (`0.25f` penumbra softness), `ShadowStrength` (`1.0f`), `VolumetricIntensity` (`0.0f`).

## Pipeline & Project Settings

- **`Lighting2DPipeline`** (`Plugins/Shipping/Lighting2DPlugin/src/Pipeline/Lighting2DPipeline.hpp`) coordinates the plugin lighting pass.
- **`Lighting2DProjectSettings`** (`Plugins/Shipping/Lighting2DPlugin/src/Lighting2DProjectSettings.hpp`) registers **2D Lighting** under the **Rendering** category in Project Settings.
