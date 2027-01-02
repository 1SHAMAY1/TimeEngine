# Downloads

Download pre-built `TimeEditor` binaries published through GitHub Releases, or build from source on Windows, Linux, and macOS. Release metadata is fetched at site build time into static JSON with SHA-256 checksums so download links never hit client-side API rate limits.

<DownloadPortal />

## Supported Platforms

| Platform | Binary Release Pipeline | Build from Source | Primary Graphics Backends |
| :--- | :--- | :--- | :--- |
| **Windows (x64)** | Automated on `v*` tags (`TimeEngine-Windows-x64.zip`) | MSVC, ClangCL, MinGW | DirectX 11, OpenGL 4.5+, OpenGL ES 3.0 (ANGLE) |
| **Linux (x64)** | Source builds today | GCC, Clang | OpenGL 4.5+, OpenGL ES 3.0 |
| **macOS** | Source builds today | Xcode, Makefiles | Metal, OpenGL |

See [Installation & Building](/getting-started/installation) for prerequisites, submodule setup, and compiler flags.

## Verifying Downloads

Every archive published by `.github/workflows/release.yml` includes a companion `.sha256` checksum file. On Windows PowerShell:

```powershell
Get-FileHash -Algorithm SHA256 .\TimeEngine-Windows-x64.zip
```

## Plugin & Template Marketplace (Planned)

::: info Planned Feature
A standalone community marketplace catalog (plugins, templates, and starter assets distributed via a static `catalog.json` index) is planned after the core website extraction. Until then, explore the built-in extensions in [Plugins](/plugins/).
:::
