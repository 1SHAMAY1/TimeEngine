#include "PreRequisites.h"
#include "Editor/UIIconAtlas.hpp"
#include "AssetManager.hpp"
#include "Log.h"
#include "Plugin/PluginManager.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

#include <string.h>

UIIconAtlas &UIIconAtlas::Get()
{
    static UIIconAtlas instance;
    return instance;
}

TEString UIIconAtlas::ResolveEditorResourcesDir(const TEString &overrideDir)
{
    if (!overrideDir.empty() && TEFileSystem::Exists(overrideDir))
        return overrideDir;

    if (TEFileSystem::Exists("Resources/Editor"))
        return TEFileSystem::GetAbsolutePath("Resources/Editor");

    TEString roots[2] = {TEFileSystem::GetCurrentWorkingDirectory(), PlatformUtils::GetExecutablePath().GetParentPath()};
    for (int r = 0; r < 2; ++r)
    {
        TEString curr = roots[r];
        for (int i = 0; i < 8 && !curr.empty(); ++i)
        {
            TEString candidate = curr / "Resources" / "Editor";
            if (TEFileSystem::Exists(candidate))
                return candidate;
            TEString parent = curr.GetParentPath();
            if (parent == curr)
                break;
            curr = parent;
        }
    }

    return "Resources/Editor";
}

TEString UIIconAtlas::NormalizeKey(const TEString &rawKey)
{
    TEString key = rawKey.Replace("\\", "/");

    const char *prefixes[] = {"Resources/Editor/Icons/", "Resources/Editor/UI/", "Resources/Editor/"};
    for (const char *prefix : prefixes)
    {
        if (key.StartsWith(prefix))
        {
            key = key.Substr(strlen(prefix));
            break;
        }
    }

    if (key.EndsWith(".png", ESearchCase::IgnoreCase))
        key = key.Substr(0, key.Length() - 4);

    return key;
}

void UIIconAtlas::Initialize(const TEString &editorResourcesDir)
{
    if (IsInitialized())
        return;

    m_MountedSources.Clear();
    TEString resDir = ResolveEditorResourcesDir(editorResourcesDir);
    TE_CORE_INFO("UIIconAtlas: Initializing from '{}'", resDir.c_str());

    TEString iconsDir = resDir / "Icons";
    if (TEFileSystem::Exists(iconsDir))
        MountDirectory(iconsDir, "");

    TEString uiDir = resDir / "UI";
    if (TEFileSystem::Exists(uiDir))
        MountDirectory(uiDir, "");

    MountLoadedPlugins();
    RebuildAtlas();
}

void UIIconAtlas::MountDirectory(const TEString &dirPath, const TEString &keyPrefix)
{
    if (dirPath.empty() || !TEFileSystem::Exists(dirPath))
        return;

    for (const auto &src : m_MountedSources)
    {
        if (src.Directory == dirPath && src.KeyPrefix == keyPrefix)
            return;
    }

    MountedSource src;
    src.Directory = dirPath;
    src.KeyPrefix = keyPrefix;
    m_MountedSources.Add(src);
}

void UIIconAtlas::MountLoadedPlugins()
{
    TEString repoRoot;
    TEString resDir = ResolveEditorResourcesDir("");
    if (TEFileSystem::Exists(resDir))
        repoRoot = resDir.GetParentPath().GetParentPath();

    const auto &plugins = PluginManager::GetLoadedPlugins();
    for (const auto &plugin : plugins)
    {
        if (plugin.Path.empty())
            continue;

        TEString pluginDir = plugin.Path.GetParentPath();
        TEString prefix = plugin.Name + "/";

        bool mountedAny = false;
        TEString pluginIcons = pluginDir / "Resources" / "Icons";
        if (TEFileSystem::Exists(pluginIcons))
        {
            MountDirectory(pluginIcons, prefix);
            mountedAny = true;
        }

        TEString pluginUI = pluginDir / "Resources" / "UI";
        if (TEFileSystem::Exists(pluginUI))
        {
            MountDirectory(pluginUI, prefix);
            mountedAny = true;
        }

        if (!mountedAny && !repoRoot.empty() && !plugin.Name.empty())
        {
            const char *categories[] = {"Shipping", "Experimental"};
            for (const char *cat : categories)
            {
                TEString srcPluginDir = repoRoot / "Plugins" / cat / plugin.Name;
                TEString srcIcons = srcPluginDir / "Resources" / "Icons";
                if (TEFileSystem::Exists(srcIcons))
                {
                    MountDirectory(srcIcons, prefix);
                    mountedAny = true;
                }
                TEString srcUI = srcPluginDir / "Resources" / "UI";
                if (TEFileSystem::Exists(srcUI))
                {
                    MountDirectory(srcUI, prefix);
                    mountedAny = true;
                }
                if (mountedAny)
                    break;
            }
        }
    }
}

bool UIIconAtlas::RebuildAtlas()
{
    m_Entries.Clear();
    m_AtlasTexture.Reset();

    struct PendingImage
    {
        TEString Key;
        ImageData Data;
    };

    TEArray<PendingImage> pending;

    for (const auto &src : m_MountedSources)
    {
        TEString normBase = src.Directory.Replace("\\", "/");
        if (!normBase.EndsWith("/"))
            normBase += "/";

        TEArray<TEString> files = TEFileSystem::GetFiles(src.Directory, ".png", true);
        for (const auto &filePath : files)
        {
            ImageData imgData = AssetManager::ImportImage(filePath, 4);
            if (!imgData.IsValid())
                continue;

            TEString normFile = filePath.Replace("\\", "/");
            TEString rel = normFile.StartsWith(normBase) ? normFile.Substr(normBase.Length()) : normFile.GetFilename();
            TEString key = NormalizeKey(src.KeyPrefix + rel);

            PendingImage img;
            img.Key = key;
            img.Data = TEMove(imgData);
            pending.Add(TEMove(img));
        }
    }

    if (pending.empty())
    {
        TE_CORE_WARN("UIIconAtlas::RebuildAtlas: No PNG assets found in mounted directories.");
        return false;
    }

    // Sort descending by height for tighter shelf packing
    for (size_t i = 0; i < pending.size(); ++i)
    {
        for (size_t j = i + 1; j < pending.size(); ++j)
        {
            if (pending[j].Data.Height > pending[i].Data.Height)
            {
                PendingImage tmp = TEMove(pending[i]);
                pending[i] = TEMove(pending[j]);
                pending[j] = TEMove(tmp);
            }
        }
    }

    const uint32_t padding = 1;
    TEArray<uint8_t> atlasPixels;
    atlasPixels.Resize(StaticCast<size_t>(m_AtlasWidth) * m_AtlasHeight * 4, 0);

    uint32_t cursorX = padding;
    uint32_t cursorY = padding;
    uint32_t shelfHeight = 0;

    for (const auto &img : pending)
    {
        uint32_t iw = StaticCast<uint32_t>(img.Data.Width);
        uint32_t ih = StaticCast<uint32_t>(img.Data.Height);

        if (cursorX + iw + padding > m_AtlasWidth)
        {
            cursorX = padding;
            cursorY += shelfHeight + padding;
            shelfHeight = 0;
        }

        if (cursorY + ih + padding > m_AtlasHeight)
        {
            TE_CORE_ERROR("UIIconAtlas::RebuildAtlas: Atlas overflow at key '{}' ({}x{}).", img.Key.c_str(), iw, ih);
            continue;
        }

        for (uint32_t row = 0; row < ih; ++row)
        {
            size_t srcOffset = StaticCast<size_t>(row) * iw * 4;
            size_t dstOffset = (StaticCast<size_t>(cursorY + row) * m_AtlasWidth + cursorX) * 4;
            memcpy(&atlasPixels[dstOffset], &img.Data.Pixels[srcOffset], StaticCast<size_t>(iw) * 4);
        }

        UIAtlasEntry entry;
        entry.UVMin = TEVector2(StaticCast<float>(cursorX) / StaticCast<float>(m_AtlasWidth),
                                StaticCast<float>(cursorY) / StaticCast<float>(m_AtlasHeight));
        entry.UVMax = TEVector2(StaticCast<float>(cursorX + iw) / StaticCast<float>(m_AtlasWidth),
                                StaticCast<float>(cursorY + ih) / StaticCast<float>(m_AtlasHeight));
        entry.PixelSize = TEVector2(StaticCast<float>(iw), StaticCast<float>(ih));
        m_Entries[img.Key] = entry;

        cursorX += iw + padding;
        if (ih > shelfHeight)
            shelfHeight = ih;
    }

    m_AtlasTexture = Texture2D::Create(m_AtlasWidth, m_AtlasHeight, atlasPixels.Data());
    if (m_AtlasTexture)
        m_AtlasTexture->SetFilterMode(TextureFilterMode::Linear);

    // Register 9-slice UI skins globally with TimeGUI
    if (TimeGUITextureID texID = GetTextureID())
    {
        struct SkinDef
        {
            const char *Name;
            TEVector4 Margins;
        };
        static constexpr SkinDef s_Skins[] = {
            {"PanelFrame", {10.0f, 10.0f, 10.0f, 10.0f}},
            {"ButtonNormal", {8.0f, 8.0f, 8.0f, 8.0f}},
            {"ButtonHover", {8.0f, 8.0f, 8.0f, 8.0f}},
            {"ButtonPressed", {8.0f, 8.0f, 8.0f, 8.0f}},
            {"InputBox", {8.0f, 8.0f, 8.0f, 8.0f}},
            {"InputBoxFocused", {8.0f, 8.0f, 8.0f, 8.0f}},
            {"SliderTrack", {8.0f, 8.0f, 8.0f, 8.0f}},
            {"SliderFill", {8.0f, 8.0f, 8.0f, 8.0f}},
            {"SliderKnob", {0.0f, 0.0f, 0.0f, 0.0f}},
            {"CheckboxOff", {0.0f, 0.0f, 0.0f, 0.0f}},
            {"CheckboxOn", {0.0f, 0.0f, 0.0f, 0.0f}},
            {"ToggleOff", {12.0f, 8.0f, 12.0f, 8.0f}},
            {"ToggleOn", {12.0f, 8.0f, 12.0f, 8.0f}},
            {"TabActive", {8.0f, 8.0f, 8.0f, 4.0f}},
        };
        for (const auto &s : s_Skins)
        {
            if (const UIAtlasEntry *entry = Find(s.Name))
            {
                TimeGUI::NineSliceSkin skin;
                skin.TextureID = texID;
                skin.UVMin = entry->UVMin;
                skin.UVMax = entry->UVMax;
                skin.TexSize = entry->PixelSize;
                skin.Margins = s.Margins;
                TimeGUI::RegisterNineSliceSkin(s.Name, skin);
            }
        }
    }

    TE_CORE_INFO("UIIconAtlas: Packed {} UI/icon assets into {}x{} atlas (TexID={}).", m_Entries.size(), m_AtlasWidth,
                 m_AtlasHeight, ReinterpretCast<uintptr_t>(GetTextureID()));
    return m_AtlasTexture != nullptr;
}

void UIIconAtlas::Shutdown()
{
    TimeGUI::ClearNineSliceSkins();
    m_Entries.Clear();
    m_MountedSources.Clear();
    m_AtlasTexture.Reset();
}

TimeGUITextureID UIIconAtlas::GetTextureID() const
{
    return m_AtlasTexture ? ReinterpretCast<TimeGUITextureID>(m_AtlasTexture->GetRendererID()) : nullptr;
}

const UIAtlasEntry *UIIconAtlas::Find(const TEString &key) const
{
    return m_Entries.Find(NormalizeKey(key));
}

bool UIIconAtlas::DrawIcon(TimeGUIDrawList &dl, const TEString &key, const TEVector2 &min, const TEVector2 &max,
                           uint32_t tintColor) const
{
    TimeGUITextureID texID = GetTextureID();
    if (!texID)
    {
        static bool s_LoggedNoTex = false;
        if (!s_LoggedNoTex)
        {
            s_LoggedNoTex = true;
            TE_CORE_WARN("UIIconAtlas::DrawIcon('{}'): GetTextureID() is null (Initialized={}).", key.c_str(),
                         IsInitialized() ? "true" : "false");
        }
        return false;
    }

    const UIAtlasEntry *entry = Find(key);
    if (!entry)
    {
        static bool s_LoggedMissing = false;
        if (!s_LoggedMissing)
        {
            s_LoggedMissing = true;
            TE_CORE_WARN("UIIconAtlas::DrawIcon: Missing key '{}' (normalized='{}', entries={}).", key.c_str(),
                         NormalizeKey(key).c_str(), m_Entries.size());
        }
        return false;
    }

    dl.AddImage(texID, min, max, entry->UVMin, entry->UVMax, tintColor);
    return true;
}

bool UIIconAtlas::DrawNineSlice(const TEString &key, const TEVector2 &pos, const TEVector2 &size,
                                const TEVector4 &margins, const TEVector4 &tintCol) const
{
    TimeGUITextureID texID = GetTextureID();
    if (!texID)
        return false;

    const UIAtlasEntry *entry = Find(key);
    if (!entry)
        return false;

    TimeGUI::DrawImageNineSlice(texID, pos, size, margins, entry->PixelSize, tintCol, entry->UVMin, entry->UVMax);
    return true;
}
