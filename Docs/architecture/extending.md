# Extending TimeEngine

All extension examples below follow TimeEngine's strict coding rules: `#pragma once`, includes at file head, global namespace (no `TE::` prefix), standalone engine types, and smart pointer factories (`CreateRef` / `CreateScope`).

## 1. Adding a Custom ECS Component

Place new engine components in `Engine/Source/Runtime/Scene/Include/` (or inside a plugin's `src/Components/` directory):

```cpp
#pragma once

#include "ComponentRegistry.hpp"
#include "Reflection/TEReflection.hpp"

TE_CLASS(Component, DisplayName = "Health Component", Category = "Gameplay")
class HealthComponent
{
public:
    GENERATED_BODY(HealthComponent)

    TE_PROPERTY(DisplayName = "Max Health", Category = "Gameplay")
    float32 MaxHealth = 100.0f;

    TE_PROPERTY(DisplayName = "Current Health", Category = "Gameplay")
    float32 CurrentHealth = 100.0f;
};
```

Because `TEHT` scans reflected `TE_CLASS()` and `TE_PROPERTY(...)` macros during Tier 2:
- **Properties** renders controls automatically with no manual UI code.
- `SceneSerializer` persists reflected fields cleanly in `.teasset` scenes.
- `TScriptInterpreter` reads and mutates reflected properties automatically.

## 2. Adding a Custom Asset Type & Asset Editor

Register pure-data asset types via `AssetTypeRegistry` (`TE_REGISTER_ASSET_TYPE(Name, Descriptor)` in engine code, or `RegisterAssetType` through `TEPluginHostAPI` in dynamic `.teplugin` DLLs):

```cpp
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"

static AssetTypeDescriptor MakeCustomAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "CustomData";
    desc.OwnerModule = "MyPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<CustomData>>();
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool { /* ... */ };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool { /* ... */ };
    return desc;
}

TE_REGISTER_ASSET_TYPE(CustomData, MakeCustomAssetDescriptor())
```

To expose a UI tool for editing the asset in `TimeEditor`, derive from `AssetEditor` (standard single-view) or `DualViewAssetEditor` (Code View + Visual Node Graph View) and register it with `TE_REGISTER_ASSET_EDITOR(...)`:

```cpp
#pragma once

#include "AssetEditor.hpp"
#include "AssetEditorRegistry.hpp"

class CustomDataEditor : public AssetEditor
{
public:
    TEString GetAssetType() const override { return "CustomData"; }
    // Read/mutate AssetWorld via tab.LoadedAssetHandle
};

TE_REGISTER_ASSET_EDITOR(CustomDataEditor);
```

Registered editors appear automatically in:
- **Content Browser** double-click dispatch
- Standalone **`AssetEditorHost --editor=...`**
- **`AssetEditorHost --capture-all`** automated screenshot capture

## 3. Writing a Dynamic Plugin (`.teplugin`)

1. Create a folder under `Plugins/Experimental/<YourPlugin>/` (or `<ProjectDir>/Plugins/<YourPlugin>/`), or scaffold one via:
   ```powershell
   .\Scripts\Windows\TimeEngineCLI.bat plugin create MyPlugin
   ```
2. Add `<YourPlugin>.teplugin`:
   ```text
   Name: MyPlugin
   Version: 1.0.0
   Author: Your Name
   Description: Short summary of what the plugin provides.
   State: Experimental
   Category: Gameplay
   SubCategory: Tools
   ```
3. Implement `IPlugin` via the versioned C-ABI SDK (`Engine/Source/Runtime/Core/Include/Plugin/TEPluginSDK.hpp` and `TE_DEFINE_PLUGIN(MyPlugin)`):

```cpp
#pragma once

#include "Plugin/TEPluginSDK.hpp"

class MyPlugin : public IPlugin
{
public:
    void OnLoad() override
    {
        TE_CORE_INFO("MyPlugin loaded.");
    }

    void OnUnload() override
    {
        TE_CORE_INFO("MyPlugin unloaded.");
    }

    void RegisterTests() override {}

    TEString GetName() const override { return "MyPlugin"; }
    TEString GetVersion() const override { return "1.0.0"; }
    TEString GetAuthor() const override { return "Your Name"; }
    TEString GetDescription() const override { return "Short summary."; }
};
```

When unloaded, `PluginManager` calls `OnUnload()`, executes `TEHT_UnregisterModule_<Name>()` (if exported), and calls `TEReflectionRegistry::Get().UnregisterByOwner(name)` so sibling plugins remain unaffected.

## 4. Registering a Custom MCP Automation Tool

Include `MCPToolRegistry.hpp` (`Engine/Source/Framework/Application/Include/MCPToolRegistry.hpp`) and register tools inside `IPlugin::OnLoad()`:

```cpp
MCPToolRegistry::RegisterTool(toolDef);
```

Registered tools are exposed automatically over `POST http://127.0.0.1:3000/message` when `MCPPlugin` is loaded.

## 5. Adding Automated Tests

Register unit or integration tests in `IPlugin::RegisterTests()` or engine test files using `TestRegistry::RegisterTest(...)`:

```cpp
TestRegistry::RegisterTest("MyPlugin", "BasicCheck", false, []() -> bool
{
    return true;
});
```

Run your suite headlessly via `TimeEngineCLI test --suite MyPlugin --json`.

## 6. Before Submitting a Change

```powershell
.\ThirdParty\Premake\Windows\premake5.exe --changed-only check-rules
.\Scripts\Windows\MSVC\Build.bat
.\Scripts\Windows\RunTests.bat
```
