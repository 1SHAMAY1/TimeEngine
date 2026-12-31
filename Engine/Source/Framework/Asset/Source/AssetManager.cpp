#include "PreRequisites.h"
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif

#include "AssetManager.hpp"
#include "FontAsset.hpp"
#include "Reflection/TEReflection.hpp"
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include "AssetRegistry.hpp"
#include "Log.h"
#include "Texture.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TextureSerializer.hpp"
#include "Time/Instrumentor.hpp"
#include "PropertyDrawers.hpp"
#include "EngineTypes/TEThreading.hpp"

namespace
{
struct AssetPathCacheState
{
    TEMutex Mutex;
    TEMap<TEString, AssetHandle> ResolvedPaths;
    TESet<TEString> FailedPaths;
    TEAtomic<uint64_t> Epoch{1u};
};

static AssetPathCacheState &GetAssetPathCache()
{
    static AssetPathCacheState s_Cache;
    return s_Cache;
}
} // namespace

uint64_t AssetManager::GetCacheEpoch() { return GetAssetPathCache().Epoch.load(); }

void AssetManager::InvalidatePathCache()
{
    auto &cache = GetAssetPathCache();
    TELockGuard<TEMutex> lock(cache.Mutex);
    cache.ResolvedPaths.Clear();
    cache.FailedPaths.Clear();
    cache.Epoch.fetch_add(1u);
}

void AssetManager::Init()
{
    TE_CORE_INFO("AssetManager initializing...");
    InvalidatePathCache();
}

void AssetManager::Shutdown()
{
    TE_CORE_INFO("AssetManager shutting down...");
    InvalidatePathCache();
    AssetWorld::Get().Clear();
}

static TEString GetRootPath()
{
    static TEString s_RootPath = "";
    if (!s_RootPath.empty())
        return s_RootPath;

    TEString current = TEFileSystem::GetCurrentWorkingDirectory();
    while (current.HasParentPath())
    {
        if (TEFileSystem::Exists(current / "Resources"))
        {
            s_RootPath = current;
            return s_RootPath;
        }
        current = current.GetParentPath();
    }
    return "";
}

bool AssetManager::HasAsset(AssetHandle handle)
{
    return AssetWorld::Get().HasAssetEntity(handle);
}

void AssetManager::UnloadAsset(AssetHandle handle)
{
    if (AssetWorld::Get().HasAssetEntity(handle))
    {
        TE_CORE_INFO("AssetManager: Unloading asset handle {0}", handle);
        AssetWorld::Get().DestroyAssetEntity(handle);
    }
    InvalidatePathCache();
}

bool AssetManager::DeleteAsset(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_WARN("AssetManager::DeleteAsset - path does not exist: {0}", path);
        return false;
    }

    // If deleting an auto-imported Texture2D .teasset, also check for a same-stem companion source file
    // so the Content Browser auto-importer does not immediately resurrect it on the next refresh.
    TEString companionSource;
    if (path.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase))
    {
        TEString line1 = ParseTeAssetLine1Type(path);
        if (line1 == "Texture2D")
        {
            TEFileSystem::ForEachLine(path,
                                      [&](const TEString &line)
                                      {
                                          int colon = line.Find(":");
                                          if (colon > 0 && line.Left(colon).Trim() == "ImagePath")
                                          {
                                              TEString imgRel = line.Mid(colon + 1).Trim();
                                              if (!imgRel.IsEmpty())
                                              {
                                                  TEString candidate =
                                                      imgRel.IsAbsolute() ? imgRel : (path.GetParentPath() / imgRel);
                                                  if (TEFileSystem::Exists(candidate) &&
                                                      candidate.GetStem().Equals(path.GetStem(),
                                                                                 ESearchCase::IgnoreCase))
                                                  {
                                                      companionSource = candidate;
                                                  }
                                              }
                                              return false;
                                          }
                                          return true;
                                      });
        }
    }

    // Resolve handle if registered
    if (AssetRegistry::Exists(path))
    {
        AssetHandle handle = AssetRegistry::RegisterPath(path); // returns existing handle
        UnloadAsset(handle);
        AssetRegistry::Unregister(handle);
    }

    if (!TEFileSystem::Remove(path))
    {
        TE_CORE_ERROR("AssetManager::DeleteAsset - failed to remove file: {0}", path);
        return false;
    }

    if (!companionSource.IsEmpty() && TEFileSystem::Exists(companionSource))
    {
        TEFileSystem::Remove(companionSource);
    }

    TE_CORE_INFO("AssetManager: Deleted asset at {0}", path);
    return true;
}

AssetHandle AssetManager::ReloadAsset(AssetHandle handle)
{
    TEString path = AssetRegistry::GetPath(handle);
    if (path.empty())
    {
        TE_CORE_WARN("AssetManager::ReloadAsset - no path registered for handle {0}", handle);
        return 0;
    }

    UnloadAsset(handle);
    return LoadAsset(path);
}

AssetHandle AssetManager::LoadAsset(const TEString &path)
{
    if (path.IsEmpty())
        return 0;

    // Fast O(1) in-memory path cache BEFORE any OS filesystem Exists() syscalls.
    {
        auto &cache = GetAssetPathCache();
        TELockGuard<TEMutex> lock(cache.Mutex);
        if (const AssetHandle *cached = cache.ResolvedPaths.Find(path))
        {
            if (*cached != 0 && HasAsset(*cached))
                return *cached;
            cache.ResolvedPaths.Remove(path);
        }
        if (cache.FailedPaths.Contains(path))
            return 0;
    }

    TE_PROFILE_CATEGORY("Asset", "AssetManager::LoadAsset");
    TEString finalPath = path;

    // Resolve relative paths starting with Resources/ or relative to active Project Assets directory
    if (!TEFileSystem::Exists(finalPath))
    {
        if (path.StartsWith("Resources/") || path.StartsWith("Resources\\"))
        {
            TEString root = GetRootPath();
            if (!root.empty())
            {
                finalPath = root / path;
            }
        }
        else
        {
            TEString assetDir = Project::GetAssetDirectory();
            if (!assetDir.IsEmpty())
            {
                TEString rel = path.Replace("\\", "/");
                if (rel.StartsWith("./"))
                    rel = rel.Substr(2);
                if (rel.StartsWith("Assets/", ESearchCase::IgnoreCase))
                    rel = rel.Substr(7);
                TEString cand = assetDir / rel;
                if (TEFileSystem::Exists(cand))
                    finalPath = cand;
            }
        }
    }

    // --- CACHE CHECK FIRST ---
    AssetHandle handle = AssetRegistry::RegisterPath(finalPath);
    if (HasAsset(handle))
    {
        auto &cache = GetAssetPathCache();
        TELockGuard<TEMutex> lock(cache.Mutex);
        cache.ResolvedPaths[path] = handle;
        if (finalPath != path)
            cache.ResolvedPaths[finalPath] = handle;
        return handle;
    }

    // Keep track of failed loads to avoid repeatedly hitting disk and logging every frame
    {
        auto &cache = GetAssetPathCache();
        TELockGuard<TEMutex> lock(cache.Mutex);
        if (cache.FailedPaths.Contains(finalPath))
        {
            cache.FailedPaths.Add(path);
            return 0;
        }
    }

    if (!TEFileSystem::Exists(finalPath))
    {
        TE_CORE_ERROR("AssetManager: Failed to find asset at path: {0}", finalPath);
        auto &cache = GetAssetPathCache();
        TELockGuard<TEMutex> lock(cache.Mutex);
        cache.FailedPaths.Add(finalPath);
        cache.FailedPaths.Add(path);
        return 0;
    }

    TE_CORE_INFO("AssetManager: Loading asset from path {0}", finalPath.c_str());

    // Dynamic registered asset type dispatch (Fully modular asset loader)
    TEString ext = finalPath.GetExtension();
    AssetHandle loadedHandle = NullAssetHandle;

    // Pure-ECS .teasset Line-1 Identity dispatch (e.g., "Material: MyMat", "PCGAsset: WorldGen")
    if (ext.Equals(".teasset", ESearchCase::IgnoreCase))
    {
        TEString line1Type = ParseTeAssetLine1Type(finalPath);
        if (!line1Type.IsEmpty() && AssetTypeRegistry::Get().FindByName(line1Type) != nullptr)
        {
            loadedHandle = AssetLoadSystem::Load(AssetWorld::Get(), handle, finalPath, line1Type);
        }
    }
    else if (ext.Equals(".png", ESearchCase::IgnoreCase) || ext.Equals(".jpg", ESearchCase::IgnoreCase) ||
             ext.Equals(".jpeg", ESearchCase::IgnoreCase) || ext.Equals(".tga", ESearchCase::IgnoreCase))
    {
        if (AssetTypeRegistry::Get().FindByName("Texture2D") != nullptr)
        {
            loadedHandle = AssetLoadSystem::Load(AssetWorld::Get(), handle, finalPath, "Texture2D");
        }
    }
    else if (const AssetTypeDescriptor *desc = AssetTypeRegistry::Get().FindByImportExtension(ext))
    {
        loadedHandle = AssetLoadSystem::Load(AssetWorld::Get(), handle, finalPath, desc->TypeName);
    }

    if (loadedHandle != NullAssetHandle)
    {
        auto &cache = GetAssetPathCache();
        TELockGuard<TEMutex> lock(cache.Mutex);
        cache.ResolvedPaths[path] = loadedHandle;
        if (finalPath != path)
            cache.ResolvedPaths[finalPath] = loadedHandle;
        cache.FailedPaths.Remove(path);
        cache.FailedPaths.Remove(finalPath);
        return loadedHandle;
    }

    // If all load attempts failed, cache this path as a failed load to prevent retries
    {
        auto &cache = GetAssetPathCache();
        TELockGuard<TEMutex> lock(cache.Mutex);
        cache.FailedPaths.Add(finalPath);
        cache.FailedPaths.Add(path);
    }
    return 0;
}

TEString AssetManager::ParseTeAssetLine1Type(const TEString &filePath)
{
    if (filePath.IsEmpty() || !TEFileSystem::Exists(filePath))
        return "";

    TEString detectedType;
    TEFileSystem::ForEachLine(filePath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty())
                                      return true;
                                  if (line.StartsWith("//"))
                                  {
                                      line = line.Substr(2).Trim();
                                      if (line.StartsWith("@"))
                                          line = line.Substr(1).Trim();
                                  }
                                  size_t colon = line.Find(":");
                                  if (colon != TEString::npos && colon > 0)
                                  {
                                      TEString key = line.Substr(0, colon).Trim();
                                      TEString val = line.Substr(colon + 1).Trim();
                                      if (key.Equals("AssetType", ESearchCase::IgnoreCase) && !val.IsEmpty())
                                          detectedType = val;
                                      else if (!key.IsEmpty() && !key.StartsWith("{") && !key.StartsWith("\"") &&
                                               !key.StartsWith("#"))
                                          detectedType = key;
                                  }
                                  return false; // Stop after first non-empty line
                              });
    return detectedType;
}

TERef<class Texture> AssetManager::GetDefaultIcon(const TEString &type)
{
#if !defined(TE_DIST)
    if (const auto *desc = AssetTypeRegistry::Get().FindByName(type))
    {
        if (!desc->DefaultIconPath.IsEmpty())
        {
            AssetHandle handle = LoadAsset(desc->DefaultIconPath);
            return GetAsset<Texture>(handle);
        }
    }
#else
    (void)type;
#endif
    return nullptr;
}

TERef<class Texture> AssetManager::GetIconForExtension(const TEString &extension)
{
    if (const auto *desc = AssetTypeRegistry::Get().FindByImportExtension(extension))
    {
        return GetDefaultIcon(desc->TypeName);
    }
    return nullptr;
}

TEVector2 AssetManager::GetDefaultIconSize(const TEString &type)
{
#if !defined(TE_DIST)
    if (const auto *desc = AssetTypeRegistry::Get().FindByName(type))
        return desc->DefaultIconSize;
#else
    (void)type;
#endif
    return {64.0f, 64.0f};
}

ImageData AssetManager::ImportImage(const TEString &filepath, int desiredChannels)
{
    TE_PROFILE_CATEGORY("Asset", "AssetManager::ImportImage");
    ImageData img;
    stbi_set_flip_vertically_on_load(0);
    int w = 0, h = 0, c = 0;
    auto rawPixels = stbi_load(filepath.c_str(), &w, &h, &c, desiredChannels);
    if (rawPixels)
    {
        img.Width = w;
        img.Height = h;
        img.Channels = (desiredChannels > 0) ? desiredChannels : c;
        if (img.Width <= 0 || img.Height <= 0 || img.Channels <= 0)
        {
            stbi_image_free(rawPixels);
            return img;
        }
        uint64_t totalBytes64 =
            static_cast<uint64_t>(img.Width) * static_cast<uint64_t>(img.Height) * static_cast<uint64_t>(img.Channels);
        if (totalBytes64 > 0x7FFFFFFFULL)
        {
            stbi_image_free(rawPixels);
            return img;
        }
        size_t totalBytes = static_cast<size_t>(totalBytes64);
        img.Pixels.Reserve(totalBytes);
        for (size_t i = 0; i < totalBytes; ++i)
        {
            img.Pixels.Add(rawPixels[i]);
        }
        stbi_image_free(rawPixels);
        TE_CORE_INFO("AssetManager::ImportImage: Imported '", filepath, "' (", w, "x", h, ", ", img.Channels,
                     " channels, ", (totalBytes / 1024), " KB)");
    }
    else
    {
        TE_CORE_WARN("AssetManager::ImportImage: Failed to import image '", filepath,
                     "' (Reason: ", (stbi_failure_reason() ? stbi_failure_reason() : "Unknown"), ")");
    }
    return img;
}

bool AssetManager::ExportImagePNG(const TEString &path, int width, int height, int channels, const void *data)
{
    // Create directory if not exists
    if (path.HasParentPath())
    {
        TEFileSystem::CreateDirectories(path.GetParentPath());
    }

    int result = stbi_write_png(path.c_str(), width, height, channels, data, width * channels);
    if (result == 0)
    {
        TE_CORE_ERROR("Failed to save PNG: {0}", path);
        return false;
    }
    TE_CORE_INFO("Successfully saved PNG to {0}", path);
    return true;
}

DDSHeaderInfo AssetManager::ParseDDSHeader(const TEArray<uint8_t> &ddsBytes)
{
    DDSHeaderInfo info;
    info.IsValid = false;

    // Minimum DDS header is 128 bytes (4 magic + 124 header)
    if (ddsBytes.Num() < 128)
        return info;

    const auto pBytes = ddsBytes.GetData();

    // Verify magic 'DDS ' (0x20534444)
    uint32_t magic = *reinterpret_cast<const uint32_t *>(pBytes);
    if (magic != 0x20534444)
        return info;

    uint32_t headerSize = *reinterpret_cast<const uint32_t *>(pBytes + 4);
    if (headerSize != 124)
        return info;

    info.Height = *reinterpret_cast<const uint32_t *>(pBytes + 12);
    info.Width = *reinterpret_cast<const uint32_t *>(pBytes + 16);
    info.LinearSize = *reinterpret_cast<const uint32_t *>(pBytes + 20);
    info.MipMapCount = *reinterpret_cast<const uint32_t *>(pBytes + 28);
    if (info.MipMapCount == 0)
        info.MipMapCount = 1;

    // Pixel format flags and FourCC
    uint32_t pfFlags = *reinterpret_cast<const uint32_t *>(pBytes + 80);
    uint32_t fourCC = *reinterpret_cast<const uint32_t *>(pBytes + 84);

    info.DataOffset = 128;
    info.Format = DDSCompressionFormat::Unknown;

    if (pfFlags & 0x4) // DDPF_FOURCC
    {
        if (fourCC == 0x31545844) // "DXT1"
            info.Format = DDSCompressionFormat::BC1_DXT1;
        else if (fourCC == 0x33545844) // "DXT3"
            info.Format = DDSCompressionFormat::BC2_DXT3;
        else if (fourCC == 0x35545844) // "DXT5"
            info.Format = DDSCompressionFormat::BC3_DXT5;
        else if (fourCC == 0x31495441 || fourCC == 0x55344342) // "ATI1" or "BC4U"
            info.Format = DDSCompressionFormat::BC4_UNORM;
        else if (fourCC == 0x32495441 || fourCC == 0x55354342) // "ATI2" or "BC5U"
            info.Format = DDSCompressionFormat::BC5_UNORM;
        else if (fourCC == 0x30315844) // "DX10"
        {
            if (ddsBytes.Num() >= 148)
            {
                info.DataOffset = 148;
                uint32_t dxgiFormat = *reinterpret_cast<const uint32_t *>(pBytes + 128);
                if (dxgiFormat == 71 || dxgiFormat == 72)
                    info.Format = DDSCompressionFormat::BC1_DXT1;
                else if (dxgiFormat == 74 || dxgiFormat == 75)
                    info.Format = DDSCompressionFormat::BC2_DXT3;
                else if (dxgiFormat == 77 || dxgiFormat == 78)
                    info.Format = DDSCompressionFormat::BC3_DXT5;
                else if (dxgiFormat == 80)
                    info.Format = DDSCompressionFormat::BC4_UNORM;
                else if (dxgiFormat == 83)
                    info.Format = DDSCompressionFormat::BC5_UNORM;
                else if (dxgiFormat == 98 || dxgiFormat == 99)
                    info.Format = DDSCompressionFormat::BC7_UNORM;
                else if (dxgiFormat == 28)
                    info.Format = DDSCompressionFormat::RGBA8_UNORM;
            }
        }
    }
    else if (pfFlags & 0x40) // DDPF_RGB uncompressed
    {
        uint32_t rgbBitCount = *reinterpret_cast<const uint32_t *>(pBytes + 88);
        if (rgbBitCount == 32)
            info.Format = DDSCompressionFormat::RGBA8_UNORM;
    }

    info.IsValid = (info.Width > 0 && info.Height > 0 && info.Format != DDSCompressionFormat::Unknown);
    return info;
}

DDSHeaderInfo AssetManager::ParseDDSFile(const TEString &filepath)
{
    if (!TEFileSystem::Exists(filepath))
    {
        DDSHeaderInfo info;
        info.IsValid = false;
        return info;
    }
    TEArray<uint8_t> bytes = TEFileSystem::ReadAllBytes(filepath);
    return ParseDDSHeader(bytes);
}

bool AssetManager::BakeFontAtlas(const TEArray<uint8_t> &ttfData, float pixelSize, uint32_t atlasWidth,
                                 uint32_t atlasHeight, float &outAscent, float &outDescent, float &outLineHeight,
                                 TEMap<TEString, FontGlyph> &outGlyphs, TEArray<uint8_t> &outRgbaBitmap)
{
    TE_PROFILE_CATEGORY("Asset", "AssetManager::BakeFontAtlas");
    if (ttfData.IsEmpty())
        return false;

    stbtt_fontinfo fontInfo;
    if (!stbtt_InitFont(&fontInfo, ttfData.GetData(), stbtt_GetFontOffsetForIndex(ttfData.GetData(), 0)))
    {
        return false;
    }

    float scale = stbtt_ScaleForPixelHeight(&fontInfo, pixelSize);
    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(&fontInfo, &ascent, &descent, &lineGap);

    outAscent = ascent * scale;
    outDescent = descent * scale;
    outLineHeight = (ascent - descent + lineGap) * scale;

    const int firstChar = 32;
    const int numChars = 96;
    TEArray<stbtt_bakedchar> bakedChars;
    bakedChars.Resize(numChars);
    if (atlasWidth == 0 || atlasHeight == 0 || atlasWidth > 8192 || atlasHeight > 8192)
    {
        return false;
    }
    uint64_t monoSize = static_cast<uint64_t>(atlasWidth) * static_cast<uint64_t>(atlasHeight);
    TEArray<uint8_t> monoBitmap;
    monoBitmap.Resize(static_cast<size_t>(monoSize), 0);

    int result = stbtt_BakeFontBitmap(ttfData.GetData(), 0, pixelSize, monoBitmap.GetData(), atlasWidth, atlasHeight,
                                      firstChar, numChars, bakedChars.GetData());
    if (result <= 0)
    {
        TE_CORE_WARN("AssetManager::BakeFontAtlas - Atlas might be too small for font size!");
    }

    outGlyphs.clear();
    for (int i = 0; i < numChars; ++i)
    {
        char ch = static_cast<char>(firstChar + i);
        TEString chStr(&ch, 1);
        const auto &bc = bakedChars[i];

        FontGlyph glyph;
        glyph.Character = chStr;
        glyph.AdvanceX = bc.xadvance;
        glyph.BearingX = bc.xoff;
        glyph.BearingY = bc.yoff;
        glyph.Width = static_cast<float>(bc.x1 - bc.x0);
        glyph.Height = static_cast<float>(bc.y1 - bc.y0);

        glyph.UV.x = static_cast<float>(bc.x0) / atlasWidth;
        glyph.UV.y = static_cast<float>(bc.y0) / atlasHeight;
        glyph.UV.z = static_cast<float>(bc.x1) / atlasWidth;
        glyph.UV.w = static_cast<float>(bc.y1) / atlasHeight;

        outGlyphs[chStr] = glyph;
    }

    outRgbaBitmap.Resize(static_cast<size_t>(monoSize) * 4);
    for (size_t i = 0; i < monoBitmap.Num(); ++i)
    {
        outRgbaBitmap[i * 4 + 0] = 255;
        outRgbaBitmap[i * 4 + 1] = 255;
        outRgbaBitmap[i * 4 + 2] = 255;
        outRgbaBitmap[i * 4 + 3] = monoBitmap[i];
    }

    return true;
}

bool AssetManager::ImportAsset(const AssetImportConfig &config, TEString &outCreatedAssetPath)
{
    if (config.SourceFilePath.IsEmpty() || !TEFileSystem::Exists(config.SourceFilePath))
    {
        TE_CORE_ERROR("AssetManager::ImportAsset: Source file '{0}' does not exist", config.SourceFilePath.c_str());
        return false;
    }

    if (!TEFileSystem::Exists(config.TargetDirectory))
    {
        TEFileSystem::CreateDirectories(config.TargetDirectory);
    }

    TEString sourceExt = config.SourceFilePath.GetExtension();
    TEString targetName = config.TargetAssetName.empty() ? config.SourceFilePath.GetStem() : config.TargetAssetName;
    TEString targetExt = config.TargetExtension;

    // 1. Copy & rename source file to match target asset name in the target directory
    TEString copiedSourceName = targetName + sourceExt;
    TEString targetSourcePath = config.TargetDirectory / copiedSourceName;

    TEString normSource = TEFileSystem::GetAbsolutePath(config.SourceFilePath);
    TEString normTargetSource = TEFileSystem::GetAbsolutePath(targetSourcePath);

    if (normSource != normTargetSource)
    {
        if (!TEFileSystem::CopyFile(config.SourceFilePath, targetSourcePath, true))
        {
            TE_CORE_ERROR("AssetManager::ImportAsset: Failed to copy source file from '{0}' to '{1}'",
                          config.SourceFilePath.c_str(), targetSourcePath.c_str());
            return false;
        }
    }

    outCreatedAssetPath = config.TargetDirectory / (targetName + targetExt);

    // 2. Pure-ECS AssetTypeRegistry dispatch (explicit AssetType or registered source extension)
    const AssetTypeDescriptor *desc =
        !config.AssetType.IsEmpty() ? AssetTypeRegistry::Get().FindByName(config.AssetType) : nullptr;
    if (!desc)
        desc = AssetTypeRegistry::Get().FindByImportExtension(sourceExt);
    if (desc && desc->ImportFn)
    {
        if (desc->ImportFn(AssetWorld::Get(), targetSourcePath, config, outCreatedAssetPath))
        {
            AssetRegistry::InvalidateAssetType(outCreatedAssetPath);
            InvalidatePathCache();
            TE_CORE_INFO("AssetManager::ImportAsset: Successfully imported '{0}' as '{1}'",
                         config.SourceFilePath.c_str(), outCreatedAssetPath.c_str());
            return true;
        }
    }

    TE_CORE_WARN("AssetManager::ImportAsset: No AssetTypeRegistry importer for '{0}' from '{1}'", targetExt.c_str(),
                 config.SourceFilePath.c_str());
    return false;
}

bool AssetManager::ReimportAsset(const TEString &assetPath)
{
    if (!TEFileSystem::Exists(assetPath))
        return false;

    AssetRegistry::InvalidateAssetType(assetPath);
    TEString line1Type = ParseTeAssetLine1Type(assetPath);
    if (const AssetTypeDescriptor *desc =
            !line1Type.IsEmpty() ? AssetTypeRegistry::Get().FindByName(line1Type) : nullptr)
    {
        AssetHandle handle = AssetRegistry::RegisterPath(assetPath);
        if (!AssetWorld::Get().HasAssetEntity(handle))
            AssetLoadSystem::Load(AssetWorld::Get(), handle, assetPath, line1Type);
        bool ok = AssetReloadSystem::Reimport(AssetWorld::Get(), handle, assetPath);
        if (ok)
        {
            InvalidatePathCache();
            TE_CORE_INFO("AssetManager: Successfully reimported '{0}' ({1})", assetPath.c_str(), line1Type.c_str());
        }
        return ok;
    }

    return true;
}

bool AssetManager::ReimportAssetWithNewSource(const TEString &assetPath, const TEString &newSourcePath)
{
    if (!TEFileSystem::Exists(assetPath) || !TEFileSystem::Exists(newSourcePath))
        return false;

    TEString assetDir = assetPath.GetParentPath();
    TEString assetStem = assetPath.GetStem();
    TEString newSourceExt = newSourcePath.GetExtension();

    // Overwrite local source file with the new source
    TEString targetSourcePath = assetDir / (assetStem + newSourceExt);
    if (!TEFileSystem::CopyFile(newSourcePath, targetSourcePath, true))
    {
        TE_CORE_ERROR("AssetManager::ReimportAssetWithNewSource: Failed to copy '{0}' to '{1}'", newSourcePath.c_str(),
                      targetSourcePath.c_str());
        return false;
    }

    return ReimportAsset(assetPath);
}

// ====================================================================================
// Type-Safe Property Drawer Helper Implementations
// ====================================================================================

bool TEPropertyDrawerAssetHelpers::DrawClassPicker(const TEString &displayName, const TEString &ext, TEString &outPath,
                                                   uint64 &outHandle, const TEString &assetTypeFilter)
{
    bool edited = false;
    TEString assetDir = Project::GetAssetDirectory();
    TEString preview = outPath.empty() ? "[None - Select Class]" : outPath.GetFilename();

    TEPropertyDrawerLayout::BeginRow(displayName);
    if (TimeGUI::BeginCombo("##ClassPickerCombo", preview.c_str()))
    {
        if (TimeGUI::Selectable("[None]", outPath.empty()))
        {
            outPath = "";
            outHandle = 0;
            edited = true;
        }

        if (!assetDir.empty() && TEFileSystem::Exists(assetDir))
        {
            auto files = TEFileSystem::GetFiles(assetDir, ext, true);
            for (const auto &filePath : files)
            {
                if (!assetTypeFilter.IsEmpty() && !AssetRegistry::MatchesAssetType(filePath, assetTypeFilter))
                    continue;
                TEString filename = filePath.GetFilename();
                bool isSelected = (outPath == filePath || outPath == filename);
                if (TimeGUI::Selectable(filename.c_str(), isSelected))
                {
                    outPath = filePath;
                    outHandle = AssetManager::LoadAsset(filePath);
                    edited = true;
                }
            }
        }
        TimeGUI::EndCombo();
    }

    if (TimeGUI::BeginDragDropTarget())
    {
        TimeGUIDragDropPayload payload = TimeGUI::AcceptDragDropPayload("TE_DND_ASSET_PATH");
        if (payload.Active && payload.Data && payload.DataSize > 0)
        {
            TEString droppedPath(TECast<const char *>(payload.Data), payload.DataSize);
            if (droppedPath.EndsWith(ext) &&
                (assetTypeFilter.IsEmpty() || AssetRegistry::MatchesAssetType(droppedPath, assetTypeFilter)))
            {
                outPath = droppedPath;
                outHandle = AssetManager::LoadAsset(droppedPath);
                edited = true;
            }
        }
        TimeGUI::EndDragDropTarget();
    }
    TEPropertyDrawerLayout::EndRow();
    return edited;
}

bool TEPropertyDrawerAssetHelpers::DrawAssetPicker(const TEString &displayName, const TEString &ext, TEString &outPath,
                                                   uint64 &outHandle, const TEString &assetTypeFilter)
{
    bool edited = false;
    TEString assetDir = Project::GetAssetDirectory();
    TEString preview = outPath.empty() ? "[None - Select Asset]" : outPath.GetFilename();

    TEPropertyDrawerLayout::BeginRow(displayName);
    if (TimeGUI::BeginCombo("##AssetPickerCombo", preview.c_str()))
    {
        if (TimeGUI::Selectable("[None]", outPath.empty()))
        {
            outPath = "";
            outHandle = 0;
            edited = true;
        }

        if (!assetDir.empty() && TEFileSystem::Exists(assetDir))
        {
            auto files = TEFileSystem::GetFiles(assetDir, ext, true);
            for (const auto &filePath : files)
            {
                if (!assetTypeFilter.IsEmpty() && !AssetRegistry::MatchesAssetType(filePath, assetTypeFilter))
                    continue;
                TEString filename = filePath.GetFilename();
                bool isSelected = (outPath == filePath || outPath == filename);
                if (TimeGUI::Selectable(filename.c_str(), isSelected))
                {
                    outPath = filePath;
                    outHandle = AssetManager::LoadAsset(filePath);
                    edited = true;
                }
            }
        }
        TimeGUI::EndCombo();
    }

    if (TimeGUI::BeginDragDropTarget())
    {
        TimeGUIDragDropPayload payload = TimeGUI::AcceptDragDropPayload("TE_DND_ASSET_PATH");
        if (payload.Active && payload.Data && payload.DataSize > 0)
        {
            TEString droppedPath(TECast<const char *>(payload.Data), payload.DataSize);
            if (droppedPath.EndsWith(ext) &&
                (assetTypeFilter.IsEmpty() || AssetRegistry::MatchesAssetType(droppedPath, assetTypeFilter)))
            {
                outPath = droppedPath;
                outHandle = AssetManager::LoadAsset(droppedPath);
                edited = true;
            }
        }
        TimeGUI::EndDragDropTarget();
    }
    TEPropertyDrawerLayout::EndRow();
    return edited;
}

uint64 TEPropertyDrawerAssetHelpers::ResolveAssetHandle(const TEString &path) { return AssetManager::LoadAsset(path); }

TEString TEPropertyDrawerAssetHelpers::GetAssetPath(uint64 handle) { return AssetRegistry::GetPath(handle); }
