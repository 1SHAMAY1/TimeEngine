# SoundSynthesizerPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Assets:** `.tesoundgraph`, `.tesynth` | **Path:** `Plugins/Experimental/SoundSynthesizerPlugin/`

Node-based procedural DSP sound synthesizer, virtual piano studio, live oscilloscope, and offline audio baker.

---

## For Designers

- **Asset Editor (`SoundAssetEditor`, `.tesoundgraph` / `.tesynth`):** Dual-View audio graph editor featuring:
  - `SoundGraphCanvas` for patching oscillators, envelopes, filters, and effects
  - `VirtualPianoKeyboard` & `SoundTransportBar` for live auditioning
  - `SoundOscilloscope` for real-time waveform inspection
  - `SoundBakingModal` to bake procedural patches into static audio clips
- **DSP Building Blocks:** `OscillatorNode` (`WaveTableOscillator`), `ADSREnvelopeNode`, `FilterNode` (`BiquadFilter`), `DelayNode` (`DelayLine`), `ReverbNode` (`FreeverbReverb`), `GainNode` -> `AudioOutputNode`.
- **Scene Setup:** Attach `SoundGraphComponent` to trigger procedural sound graphs at runtime.

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `SoundGraphAsset` & `SoundGraphSerializer` | `.tesoundgraph`/`.tesynth` asset & serialization |
| `SoundBaker` | Renders a `SoundGraphAsset` offline to PCM/audio |
| `SoundGraphComponent` | ECS `TComponent` for real-time DSP playback |
| `AudioStudioLayer` | Standalone audio studio workspace layer |
| `AudioDSPContext` & `AudioDSPUtils` | Low-level sample buffer & DSP utility API |
