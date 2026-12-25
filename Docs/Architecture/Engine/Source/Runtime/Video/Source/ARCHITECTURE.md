# Video Recorder Subsystem Architecture

The Video Recorder subsystem (`Engine/Source/Runtime/Video/`) provides cross-platform, native `.mp4` frame-by-frame recording for gameplay and editor capture without GPL/LGPL dependencies.

---

## Backends & Licensing

| Library | License | Role |
|---|---|---|
| **OpenH264** (`ThirdParty/openh264`) | BSD-2-Clause | H.264 video encoding (built as a pure C/C++ `StaticLib` in `ThirdParty/premake5.lua`, no NASM required) |
| **minimp4** (`ThirdParty/minimp4`) | CC0 | MP4 container muxing (`MP4E_open`, `mp4_h26x_write_init`, `mp4_h26x_write_nal`, `mp4_h26x_write_close`, `MP4E_close`) |

---

## Design Notes

- **No ImageSequence Fallback**: `EVideoBackend::Auto` and `OpenH264MP4` always target native `.mp4` output directly (no silent fallback to an image sequence).
- **Standalone Engine I/O & Memory**: `OpenH264MP4Backend.cpp` buffers muxed MP4 bytes into a `TEArray<uint8>` write callback and persists the final file using `TEFileSystem::WriteAllBytes` on `Close()` (zero raw `new`/`delete`, zero `FILE*`).
- **Premake Integration**: `Engine/premake5.lua` adds `ThirdParty/minimp4` and `ThirdParty/openh264/codec/api` include directories, defines `TE_HAS_OPENH264_MP4`, and links `"openh264"`.
- **CLI Entry Points**: Driven via `TimeEditor.exe --headless --play --record <path.mp4> --record-fps <n> --quit-after <frames>`. Default recording directory is `Saved/Recordings`.
