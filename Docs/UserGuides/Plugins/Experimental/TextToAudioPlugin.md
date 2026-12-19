# TextToAudioPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Asset:** `.tetts` | **Path:** `Plugins/Experimental/TextToAudioPlugin/`

In-editor and runtime Text-to-Speech (TTS) synthesis with rich-text preprocessing, gameplay tag filtering, and pluggable OS backends (Windows SAPI).

---

## For Designers

- **Asset Editor (`TTSAssetEditor`, `.tetts`):** Author spoken lines, choose voice/rate/pitch and speak mode (`TTSSpeakMode`), and audition TTS playback directly in-editor.
- **Scene Setup:** Add `TTSAudioComponent` to an entity to trigger runtime speech synthesis (integrates with `RichTextPlugin` markup stripping and `GameplayTagPlugin` filters).

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `TTSAudioEngine` (`TTSAudioEngine.hpp`) | Core speech queue and playback controller |
| `ITTSAudioBackend` & `WinSAPIAudioBackend` | Platform TTS backend abstraction (Windows SAPI implemented) |
| `TTSAudioComponent` | ECS `TComponent` for entity-attached TTS |
| `TTSRichTextPreprocessor` | Strips/adapts rich-text markup before synthesis |
| `TTSGameplayTagFilter` | Filters/routes TTS voices or rules via `GameplayTag`s |
