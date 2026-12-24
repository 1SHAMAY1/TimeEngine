# DynamicSchemaComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/DynamicSchemaComponent.hpp`  
> **Category:** User Plugins

---

## 1. Plain-English Overview

`DynamicSchemaComponent` provides up to **32 data-driven component slots** that plugins can register at runtime from text schema files—no C++ recompilation required.

---

## 2. Properties & Permutation Matrix

Supported `EDynamicPropType` field types:

| Schema Type | Storage Map | Example Use |
| :--- | :--- | :--- |
| `int` | `IntFields` | Ammo count, level |
| `float` | `FloatFields` | Speed multiplier, health |
| `bool` | `BoolFields` | Active flags |
| `string` | `StringFields` | Labels, IDs |
| `vec2` | `Vec2Fields` | 2D offsets |
| `color` | `ColorFields` | Tint colors |
| `asset` | `AssetFields` | `.teasset` `AssetHandle` reference |

| If You Want... | Use... |
| :--- | :--- |
| Load a plugin component from disk | `DynamicSchemaRegistry::Get().RegisterSchemaFromFile(path, ownerPlugin)` |
| Register a schema from text in memory | `DynamicSchemaRegistry::Get().RegisterSchemaFromString(text, ownerPlugin)` |
| Unload all components for a plugin | `DynamicSchemaRegistry::Get().UnloadPluginSchemas(ownerPlugin)` |

---

## 3. Step-by-Step Recipes

### Define a Simple Plugin Component Schema
1. Create a schema text definition with `Component`, `DisplayName`, `Category`, and `Prop` lines (`Prop: FieldName|type|Display Label|defaultValue`).
2. Call `DynamicSchemaRegistry::Get().RegisterSchemaFromFile(...)` in your plugin startup.
3. The component appears automatically in the **Inspector** and **ComponentRegistry**.

---

## 4. Common Mistakes & Troubleshooting

- **Schema fails to register:** Check that `Component:` is non-empty and that fewer than `32` (`MaxDynamicSchemas`) schemas are registered at once.
