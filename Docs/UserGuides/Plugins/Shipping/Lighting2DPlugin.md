# Lighting2DPlugin

> **Tier:** Shipping | **Status:** `Shipping (Lightweight)` | **Path:** `Plugins/Shipping/Lighting2DPlugin/`

Lightweight 2D lighting configuration and shared type definitions (`ELight2DType`, `EShadowCasterType`, `ELightingTechnique`) integrated with `MaterialSystemPlugin`.

---

## For Designers

- Open **Project Settings -> Lighting 2D** (`Lighting2DProjectSettings`) to configure project-wide 2D lighting technique and defaults.
- No standalone asset editor; lighting parameters are consumed via `MaterialLighting2DBridge` and scene components.

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `Lighting2DTypes.hpp` | `ELight2DType`, `EShadowCasterType`, `ELightingTechnique` |
| `Lighting2DProjectSettings.hpp` | `TEProjectSettings` subclass for project lighting configuration |
| `Lighting2DPlugin.hpp` | `IPlugin` lifecycle entry point |
