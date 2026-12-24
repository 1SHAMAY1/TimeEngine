#pragma once

#include "PreRequisites.h"
#include "MathUtils.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"

struct TE_API UIAtlasEntry
{
    TEVector2 UVMin = {0.0f, 0.0f};
    TEVector2 UVMax = {1.0f, 1.0f};
    TEVector2 PixelSize = {0.0f, 0.0f};
};

/**
 * Runtime dynamic texture atlas for editor icons, 9-slice UI art, and plugin icons.
 * Packs loose PNGs at startup/plugin-mount into a single GPU Texture2D for 1-draw-call batching.
 */
class TE_API UIIconAtlas
{
public:
    static UIIconAtlas &Get();

    /** Discovers Resources/Editor/{Icons,UI} and loaded plugin Resources/{Icons,UI}, then builds the atlas. */
    void Initialize(const TEString &editorResourcesDir = "");

    /** Registers a directory of PNGs under an optional key prefix (e.g. "MyPlugin/"). Call RebuildAtlas() after. */
    void MountDirectory(const TEString &dirPath, const TEString &keyPrefix = "");

    /** Scans all mounted plugins from PluginManager and registers their Resources/Icons and Resources/UI folders. */
    void MountLoadedPlugins();

    /** Decodes all mounted PNGs, shelf-packs them into an RGBA8 atlas, and uploads to a single Texture2D. */
    bool RebuildAtlas();

    /** Releases the GPU atlas texture and clears all cached entries. */
    void Shutdown();

    bool IsInitialized() const { return m_AtlasTexture != nullptr; }
    TimeGUITextureID GetTextureID() const;

    /** Looks up an entry by normalized key (e.g. "Playback/PlayButtonIcon" or "ButtonNormal"). */
    const UIAtlasEntry *Find(const TEString &key) const;

    /** Draws an icon from the atlas into the given draw list rectangle. Returns false if key is missing. */
    bool DrawIcon(TimeGUIDrawList &dl, const TEString &key, const TEVector2 &min, const TEVector2 &max,
                  uint32_t tintColor = 0xFFFFFFFF) const;

    /** Draws any atlas entry 9-sliced at (pos, size) using pixel corner margins. */
    bool DrawNineSlice(const TEString &key, const TEVector2 &pos, const TEVector2 &size, const TEVector4 &margins,
                       const TEVector4 &tintCol = {1.0f, 1.0f, 1.0f, 1.0f}) const;

private:
    UIIconAtlas() = default;
    ~UIIconAtlas() = default;

    struct MountedSource
    {
        TEString Directory;
        TEString KeyPrefix;
    };

    static TEString NormalizeKey(const TEString &rawKey);
    static TEString ResolveEditorResourcesDir(const TEString &overrideDir);

    TEArray<MountedSource> m_MountedSources;
    TEMap<TEString, UIAtlasEntry> m_Entries;
    TERef<Texture2D> m_AtlasTexture;
    uint32_t m_AtlasWidth = 2048;
    uint32_t m_AtlasHeight = 2048;
};
