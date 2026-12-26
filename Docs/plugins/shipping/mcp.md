<div class="te-plugin-header">
  <img src="../../../Plugins/Shipping/MCPPlugin/Resources/Icons/PluginIcon.png" alt="MCPPlugin Icon" />
  <div>
    <strong>Shipping Plugin</strong> · <code>Plugins/Shipping/MCPPlugin/</code>
  </div>
</div>

# MCPPlugin

`MCPPlugin` embeds a **Model Context Protocol (MCP)** HTTP and Server-Sent Events (SSE) automation server inside TimeEditor so external AI clients and scripts can inspect scenes, manipulate entities, trigger input, capture viewport screenshots, and open asset editors programmatically.

## Endpoints

Server address: `http://127.0.0.1:3000`

| Method & Path | Role |
| :--- | :--- |
| `GET /health` | Server health probe. |
| `GET /sse` | Opens SSE stream emitting `endpoint` (`http://127.0.0.1:3000/message`) and `message` events. |
| `POST /message` | JSON-RPC / tool invocation endpoint dispatching to built-in handlers and `MCPToolRegistry`. |

## Built-in Automation Tools (16)

Verified directly in `Plugins/Shipping/MCPPlugin/src/MCPPlugin.cpp`:

| Category | Tools |
| :--- | :--- |
| **Engine & Editor** | `get_engine_info`, `get_editor_modes`, `set_editor_mode`, `open_asset_editor` |
| **Scene & Entities** | `get_scene_hierarchy`, `create_entity`, `destroy_entity`, `create_sprite`, `select_entity`, `set_entity_properties`, `add_component` |
| **Viewport & Input** | `get_viewport_screenshot`, `delete_screenshot`, `send_editor_input` |
| **Filesystem** | `create_directory`, `delete_file_or_directory` |

## Registering Custom Tools (`MCPToolRegistry`)

Other plugins and engine modules extend the server dynamically without editing `MCPPlugin` using `MCPToolRegistry::RegisterTool(...)`:

```cpp
// Register a custom tool from your plugin's OnLoad()
MCPToolRegistry::RegisterTool(toolDef);
```

See [Extending TimeEngine](/architecture/extending) for plugin registration guidelines.
