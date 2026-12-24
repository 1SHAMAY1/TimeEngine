# MCPPlugin User Guide

**Location:** `Plugins/Shipping/MCPPlugin/`  
**Category:** Shipping Plugin (Model Context Protocol & AI Automation)  
**Version:** `1.0.0` (Author: TimeEngine Team)

---

## 1. Plain-English Overview

**MCPPlugin** turns TimeEngine into a **Model Context Protocol (MCP) server** over HTTP + Server-Sent Events (SSE). It lets external AI assistants and automation scripts inspect your open scene, create or delete entities, change properties, capture viewport screenshots, and open asset editors automatically.

- **When to use it:** When you want an external AI agent or automated test harness to drive the TimeEngine editor remotely.
- **How it works:** Runs a background HTTP/SSE server thread (`m_ServerThread`) that dispatches incoming JSON tool calls via `DispatchToolCall`.

---

## 2. Settings & Modes Permutation Matrix (Available MCP Tools)

All tool handlers registered in `MCPPlugin.hpp`:

| If you want to... | Call this MCP Tool |
|---|---|
| Check engine info & status | `Tool_GetEngineInfo` |
| Read the current scene tree | `Tool_GetSceneHierarchy` |
| Create a new entity | `Tool_CreateEntity` |
| Destroy an entity | `Tool_DestroyEntity` |
| Create a sprite entity | `Tool_CreateSprite` |
| Create a folder / delete a path | `Tool_CreateDirectory`, `Tool_DeletePath` |
| List or switch editor modes | `Tool_GetEditorModes`, `Tool_SetEditorMode` |
| Select an entity in the editor | `Tool_SelectEntity` |
| Edit an entity's properties | `Tool_SetEntityProperties` |
| Add a component to an entity | `Tool_AddComponent` |
| Take or clean up a viewport screenshot | `Tool_GetViewportScreenshot`, `Tool_DeleteScreenshot` |
| Send simulated editor input | `Tool_SendEditorInput` |
| Open an asset editor tab | `Tool_OpenAssetEditor` |

---

## 3. Step-by-Step Recipes

### Recipe A: Connect an External AI Tool to TimeEngine
1. Ensure `MCPPlugin` is enabled and loaded (`OnLoad()` starts the background HTTP/SSE server).
2. Connect your MCP client to the plugin's HTTP/SSE endpoint.
3. Call `Tool_GetEngineInfo` first to verify the connection, then `Tool_GetSceneHierarchy` to inspect the active scene.

### Recipe B: Automated Scene Edit + Visual Verification
1. Call `Tool_CreateEntity` (or `Tool_CreateSprite`).
2. Call `Tool_AddComponent` and `Tool_SetEntityProperties`.
3. Call `Tool_GetViewportScreenshot` to inspect the result, then `Tool_DeleteScreenshot` to clean up.

---

## 4. Common Mistakes & Troubleshooting

- **Client cannot connect:** Make sure `MCPPlugin` is loaded (`OnLoad()` completed) and no firewall is blocking the local server port.
- **Entity edits don't show up on the intended object:** Call `Tool_GetSceneHierarchy` first to verify the exact entity ID/name before calling `Tool_SelectEntity` or `Tool_SetEntityProperties`.
- **Leftover screenshots piling up:** Always call `Tool_DeleteScreenshot` after verifying a capture.
