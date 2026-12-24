# Markdown Asset Editor (`.md`, `.markdown`, `.txt`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

The **Markdown Asset Editor** lets you read, write, and preview **project documentation, design notes, checklists, and flowcharts** right inside TimeEngine without opening an external app.

**When to use it:**
- Keeping game design docs, TODO checklists, or level notes next to your assets in the project.
- Drawing quick architecture flowcharts using fenced ```` ```flowchart ```` blocks.
- Viewing plain `.txt` notes inside the editor.

**What it connects to:**
- **Markdown Viewer (`UIMarkdownViewer`)**: Renders formatted headings, lists, task checkboxes, code blocks, tables, quotes, and flowcharts live.
- **Runtime Class**: `MarkdownAsset` (`Engine/Source/Framework/Asset/Include/MarkdownAsset.hpp`).

---

## 2. Settings & Modes Permutation Matrix

The editor supports 3 internal modes (`EMarkdownEditorMode`), with a single toolbar toggle switching between **Preview** and **Edit (Split)** mode:

| Mode | What you see | How to enter it |
|---|---|---|
| **Preview** (default on open) | Fullscreen formatted document. Interactive checkboxes (`- [ ]` / `- [x]`) can be toggled right in Preview and automatically mark the document dirty. | Default when opening an asset, or click **Preview** in the toolbar while editing. |
| **Split (Edit)** | Left pane = raw Markdown source editor with **Text v** and **Blocks v** snippet menus. Right pane = live formatted preview. | Click **Edit** in the toolbar while in Preview mode. |
| **Source** | Fullscreen raw text editor (internal enum mode `EMarkdownEditorMode::Source`). | Not exposed directly by the single toggle button; used internally. |

### Snippet Menus Available in Split (Edit) Mode

| Menu | Snippets you can insert with one click |
|---|---|
| **Text v** | Heading 1 (`#`), Heading 2 (`##`), Heading 3 (`###`), Bold (`**text**`), Italic (`*text*`), Inline Code (`` `code` ``), Link (`[title](url)`), Divider (`---`) |
| **Blocks v** | Bullet List (`-`), Task List (`- [ ]`), Code Block (```` ```cpp ````), Table (`| Col |`), Quote (`>`) |

---

## 3. Step-by-Step Recipes

### Recipe A: Edit a Design Doc with Live Preview
1. Double-click any `.md`, `.markdown`, or `.txt` file in the Content Browser. It opens in **Preview** mode.
2. Click **Edit** in the top toolbar to switch to **Split** view.
3. Type your notes on the left (or use **Text v** / **Blocks v** to insert headings, tables, or task lists) and watch the formatted result update on the right.
4. Click **Save Document**.

### Recipe B: Check Off Tasks Without Entering Edit Mode
1. Open your `.md` document in **Preview** mode.
2. Click any task list checkbox (`- [ ]`). It toggles to checked and updates the underlying Markdown text automatically.
3. Click **Save Document** to save the updated checklist.

---

## 4. Common Mistakes & Troubleshooting

- **I opened a `.md` file and can't type in it:**
  - Files open in **Preview** mode by default. Click the **Edit** button in the top toolbar to switch to **Split** edit mode.
- **My interactive checkbox toggle disappeared after closing the tab:**
  - Toggling a checkbox in Preview marks the document dirty — click **Save Document** before closing the tab.
