# RichTextPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Asset:** `.terichtext` | **Path:** `Plugins/Experimental/RichTextPlugin/`

Styled, animated rich text markup, inline effects (wave, shake, typewriter), layout engine, and rich text style tables.

---

## For Designers

- **Asset Editor (`RichTextAssetEditor`, `.terichtext`):** Author styled rich text blocks and preview alignment (`ERichTextAlign`) and animated text effects (`ERichTextEffect`) live.
- **Scene Setup:** Attach `RichTextComponent` to UI/world entities and reference a `.terichtext` asset or markup string.
- **Style Tables:** Define reusable tag styles via `RichTextTable` (extends `TEDataTable`).

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `RichTextDataAsset` & `RichTextTable` | `.terichtext` data asset (`DataAsset`) and style table (`TEDataTable`) |
| `RichTextParser` | Parses inline rich-text tags into styled spans |
| `RichTextLayoutEngine` & `RichTextAnimator` | Glyph layout wrapping/alignment and per-character animation |
| `RichTextRenderer` & `RichTextComponent` | Rendering backend & ECS `TComponent` |
