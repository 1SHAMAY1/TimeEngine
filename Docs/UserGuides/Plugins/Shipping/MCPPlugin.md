# MCPPlugin

> **Tier:** Shipping | **Status:** `Shipping` | **Endpoint:** `http://127.0.0.1:3000` | **Path:** `Plugins/Shipping/MCPPlugin/`

Embedded Model Context Protocol (MCP) HTTP + Server-Sent Events (SSE) automation server allowing external AI agents and scripts to inspect and manipulate TimeEditor live.

---

## Endpoints

| Method | Path | Purpose |
|---|---|---|
| `GET` | `/health` | Server health check |
| `GET` | `/sse` | Establish MCP SSE event stream |
| `POST` | `/message` | JSON-RPC 2.0 MCP tool calls |

---

## Built-in Tools (`src/MCPPlugin.cpp`)

| Category | Tools |
|---|---|
| **Engine & Editor** | `get_engine_info`, `get_editor_modes`, `set_editor_mode`, `open_asset_editor` |
| **Scene & ECS** | `get_scene_hierarchy`, `create_entity`, `destroy_entity`, `select_entity`, `add_component`, `set_entity_properties` |
| **Assets & Files** | `create_sprite`, `create_directory`, `delete_file_or_directory` |
| **Viewport & Input** | `get_viewport_screenshot`, `delete_screenshot`, `send_editor_input` |

---

## For Programmers (Registering Custom Plugin Tools)

Other plugins (e.g. `MaterialSystemPlugin`, `Skeletal2DPlugin`, `IKPlugin`) extend MCP dynamically via `MCPToolRegistry::RegisterTool(toolDef)`.

```cpp
#include "MCPPlugin.hpp"
// Register a custom tool definition during IPlugin::OnLoad()
MCPToolRegistry::RegisterTool(toolDef);
```
