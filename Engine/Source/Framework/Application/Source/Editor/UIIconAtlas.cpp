#include "PreRequisites.h"
#include "Editor/UIIconAtlas.hpp"
#include "AssetManager.hpp"
#include "Log.h"
#include "Plugin/PluginManager.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

#include <string.h>

static UIIconAtlas *s_ActiveIconAtlas = nullptr;

UIIconAtlas &UIIconAtlas::Get()
{
    if (s_ActiveIconAtlas)
        return *s_ActiveIconAtlas;
    static UIIconAtlas instance;
    return instance;
}

void UIIconAtlas::SetActiveInstance(UIIconAtlas *instance) { s_ActiveIconAtlas = instance; }

TEString UIIconAtlas::ResolveEditorResourcesDir(const TEString &overrideDir)
{
    if (!overrideDir.empty() && TEFileSystem::Exists(overrideDir))
        return overrideDir;

    if (TEFileSystem::Exists("Resources/Editor"))
        return TEFileSystem::GetAbsolutePath("Resources/Editor");

    TEString roots[2] = {TEFileSystem::GetCurrentWorkingDirectory(),
                         PlatformUtils::GetExecutablePath().GetParentPath()};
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

    const char *prefixes[] = {"Resources/Editor/Icons/", "Resources/Editor/"};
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
    const auto &plugins = PluginManager::GetDiscoveredPlugins();
    for (const auto &plugin : plugins)
    {
        if (plugin.Name.empty())
            continue;

        TEString resourcesDir = plugin.ResourcesDir;
        if (resourcesDir.empty() && !plugin.Path.empty())
        {
            resourcesDir = plugin.Path.GetParentPath() / "Resources";
        }
        if (resourcesDir.empty() || !TEFileSystem::Exists(resourcesDir))
            continue;

        TEString prefix = plugin.Name + "/";

        TEString pluginIcons = resourcesDir / "Icons";
        if (TEFileSystem::Exists(pluginIcons))
        {
            MountDirectory(pluginIcons, prefix);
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

    // Downsample oversized source PNGs for memory-efficient UI atlas packing (4x-16x savings)
    auto downsampleRGBA = [](ImageData &img, uint32_t maxDim)
    {
        const uint32_t srcW = StaticCast<uint32_t>(img.Width);
        const uint32_t srcH = StaticCast<uint32_t>(img.Height);
        if (srcW <= maxDim && srcH <= maxDim)
            return;
        const float scale = (srcW >= srcH) ? (StaticCast<float>(maxDim) / StaticCast<float>(srcW))
                                           : (StaticCast<float>(maxDim) / StaticCast<float>(srcH));
        const uint32_t dstW = Max(1u, StaticCast<uint32_t>(srcW * scale + 0.5f));
        const uint32_t dstH = Max(1u, StaticCast<uint32_t>(srcH * scale + 0.5f));
        TEArray<uint8_t> out;
        out.Resize(StaticCast<size_t>(dstW) * dstH * 4u, 0);
        for (uint32_t dy = 0; dy < dstH; ++dy)
        {
            const float sy0 = (StaticCast<float>(dy) / StaticCast<float>(dstH)) * StaticCast<float>(srcH);
            const float sy1 = (StaticCast<float>(dy + 1u) / StaticCast<float>(dstH)) * StaticCast<float>(srcH);
            const uint32_t iy0 = Min(srcH - 1u, StaticCast<uint32_t>(sy0));
            const uint32_t iy1 = Min(srcH, Max(iy0 + 1u, StaticCast<uint32_t>(sy1 + 0.999f)));
            for (uint32_t dx = 0; dx < dstW; ++dx)
            {
                const float sx0 = (StaticCast<float>(dx) / StaticCast<float>(dstW)) * StaticCast<float>(srcW);
                const float sx1 = (StaticCast<float>(dx + 1u) / StaticCast<float>(dstW)) * StaticCast<float>(srcW);
                const uint32_t ix0 = Min(srcW - 1u, StaticCast<uint32_t>(sx0));
                const uint32_t ix1 = Min(srcW, Max(ix0 + 1u, StaticCast<uint32_t>(sx1 + 0.999f)));
                uint32_t accR = 0, accG = 0, accB = 0, accA = 0, count = 0;
                for (uint32_t y = iy0; y < iy1; ++y)
                {
                    for (uint32_t x = ix0; x < ix1; ++x)
                    {
                        const size_t idx = (StaticCast<size_t>(y) * srcW + x) * 4u;
                        const uint32_t a = img.Pixels[idx + 3u];
                        accR += img.Pixels[idx + 0u] * a;
                        accG += img.Pixels[idx + 1u] * a;
                        accB += img.Pixels[idx + 2u] * a;
                        accA += a;
                        ++count;
                    }
                }
                const size_t dstIdx = (StaticCast<size_t>(dy) * dstW + dx) * 4u;
                if (accA > 0u)
                {
                    out[dstIdx + 0u] = StaticCast<uint8_t>(Min(255u, accR / accA));
                    out[dstIdx + 1u] = StaticCast<uint8_t>(Min(255u, accG / accA));
                    out[dstIdx + 2u] = StaticCast<uint8_t>(Min(255u, accB / accA));
                    out[dstIdx + 3u] = StaticCast<uint8_t>(Min(255u, accA / Max(1u, count)));
                }
            }
        }
        img.Width = StaticCast<int>(dstW);
        img.Height = StaticCast<int>(dstH);
        img.Pixels = TEMove(out);
    };

    for (size_t i = 0; i < pending.size(); ++i)
    {
        const TEString &k = pending[i].Key;
        const bool isNineSlice = k.StartsWith("Graph/Nodes/");
        const bool keepLarger = k.StartsWith("Assets/") || k.Contains("PluginIcon");
        downsampleRGBA(pending[i].Data, isNineSlice ? 256u : (keepLarger ? 64u : 48u));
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
    auto fitsInSize = [&](uint32_t dim) -> bool
    {
        uint32_t cx = padding;
        uint32_t cy = padding;
        uint32_t sh = 0;
        for (const auto &img : pending)
        {
            const uint32_t iw = StaticCast<uint32_t>(img.Data.Width);
            const uint32_t ih = StaticCast<uint32_t>(img.Data.Height);
            if (iw + padding * 2u > dim || ih + padding * 2u > dim)
                return false;
            if (cx + iw + padding > dim)
            {
                cx = padding;
                cy += sh + padding;
                sh = 0;
            }
            if (cy + ih + padding > dim)
                return false;
            cx += iw + padding;
            if (ih > sh)
                sh = ih;
        }
        return true;
    };

    uint32_t chosenDim = 2048u;
    const uint32_t candidates[] = {256u, 512u, 1024u, 2048u};
    for (uint32_t c : candidates)
    {
        if (fitsInSize(c))
        {
            chosenDim = c;
            break;
        }
    }
    m_AtlasWidth = chosenDim;
    m_AtlasHeight = chosenDim;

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

    TE_CORE_INFO("UIIconAtlas: Packed {} UI/icon assets into {}x{} atlas (TexID={}).", m_Entries.size(), m_AtlasWidth,
                 m_AtlasHeight, GetTextureID());
    return m_AtlasTexture != nullptr;
}

void UIIconAtlas::Shutdown()
{
    m_Entries.Clear();
    m_MountedSources.Clear();
    m_AtlasTexture.Reset();
}

TimeGUITextureID UIIconAtlas::GetTextureID() const
{
    return m_AtlasTexture ? TECast<TimeGUITextureID>(m_AtlasTexture->GetRendererID()) : 0;
}

const UIAtlasEntry *UIIconAtlas::Find(const TEString &key) const
{
    if (const UIAtlasEntry *direct = m_Entries.Find(key))
        return direct;
    return m_Entries.Find(NormalizeKey(key));
}

TEString UIIconAtlas::FindKeyByAssetType(const TEString &assetTypeOrPath) const
{
    if (assetTypeOrPath.IsEmpty() || m_Entries.IsEmpty())
        return "";

    const TEString lowerQuery = assetTypeOrPath.ToLower();
    TEString stripped = lowerQuery;
    if (stripped.StartsWith("te") && stripped.Length() > 2)
        stripped = stripped.Substr(2);
    if (stripped.EndsWith("asset") && stripped.Length() > 5)
        stripped = stripped.Substr(0, stripped.Length() - 5);
    if (stripped.EndsWith("clip") && stripped.Length() > 4)
        stripped = stripped.Substr(0, stripped.Length() - 4);

    TEString bestKey;
    int bestScore = 0;

    for (const auto &pair : m_Entries)
    {
        const TEString &key = pair.first;
        if (!key.Contains("Assets/") && !key.EndsWith("Icon", ESearchCase::IgnoreCase))
            continue;

        const TEString stem = key.GetFilename().ToLower();
        TEString baseStem = stem;
        if (baseStem.EndsWith("icon") && baseStem.Length() > 4)
            baseStem = baseStem.Substr(0, baseStem.Length() - 4);
        if (baseStem.IsEmpty())
            continue;

        int score = 0;
        if (baseStem == lowerQuery || stem == lowerQuery)
            score = 100;
        else if (!stripped.IsEmpty() && baseStem == stripped)
            score = 90;
        else if (lowerQuery.Contains(baseStem))
            score = 50 + static_cast<int>(baseStem.Length());

        if (score > bestScore)
        {
            bestScore = score;
            bestKey = key;
        }
    }
    return bestKey;
}

bool UIIconAtlas::DrawIcon(const TimeGUIDrawList &dl, const TEString &key, const TEVector2 &min, const TEVector2 &max,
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

    const TEColor tint = TEColor::FromRGBA8(TECast<uint8_t>(tintColor & 0xFFu), TECast<uint8_t>((tintColor >> 8) & 0xFFu),
                                            TECast<uint8_t>((tintColor >> 16) & 0xFFu),
                                            TECast<uint8_t>((tintColor >> 24) & 0xFFu));
    dl.AddImage(texID, min, max, entry->UVMin, entry->UVMax, tint);
    return true;
}
