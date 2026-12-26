#include "PreRequisites.h"
#include "FontAsset.hpp"
#include "AssetManager.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Texture.hpp"
#include "Utils/TEFileSystem.hpp"

FontAsset::FontAsset() { Styles["Regular"] = FontStyleEntry{"Regular", "", PixelSize}; }

FontAsset::FontAsset(const TEString &name, float32 pixelSize) : Name(name), PixelSize(pixelSize)
{
    Styles["Regular"] = FontStyleEntry{"Regular", "", PixelSize};
}

bool FontAsset::BakeFromTTF(const TEString &ttfPath, float32 pixelSize, uint32 atlasWidth, uint32 atlasHeight)
{
    TEArray<uint8> ttfBuffer = TEFileSystem::ReadAllBytes(ttfPath);
    if (ttfBuffer.IsEmpty())
    {
        TE_CORE_ERROR("FontAsset::BakeFromTTF - Failed to read TTF file: {0}", ttfPath);
        return false;
    }

    SourcePath = ttfPath;
    PixelSize = pixelSize;
    AtlasWidth = atlasWidth;
    AtlasHeight = atlasHeight;
    Styles[ActiveStyle] = FontStyleEntry{ActiveStyle, ttfPath, pixelSize};

    TEArray<uint8> rgbaBitmap;
    if (!AssetManager::BakeFontAtlas(ttfBuffer, pixelSize, atlasWidth, atlasHeight, Ascent, Descent, LineHeight,
                                     Glyphs, rgbaBitmap))
    {
        TE_CORE_ERROR("FontAsset::BakeFromTTF - BakeFontAtlas failed for: {0}", ttfPath);
        return false;
    }

    TEString atlasPath = ttfPath.GetParentPath() / (ttfPath.GetStem() + "_Atlas.png");
    AtlasTexturePath = atlasPath;

    AssetManager::ExportImagePNG(atlasPath, TECast<int32>(atlasWidth), TECast<int32>(atlasHeight), 4,
                                 rgbaBitmap.data());
    TE_CORE_INFO("FontAsset::BakeFromTTF - Generated atlas at {0}", AtlasTexturePath);

    AtlasTexture = CreateRef<Texture>(AtlasTexturePath);
    return true;
}

TERef<Texture> FontAsset::GetAtlasTexture()
{
    if (!AtlasTexture && !AtlasTexturePath.IsEmpty())
    {
        AtlasTexture = CreateRef<Texture>(AtlasTexturePath);
    }
    return AtlasTexture;
}

bool FontAsset::GetGlyph(const TEString &character, FontGlyph &outGlyph) const
{
    if (character.IsEmpty())
        return false;

    auto it = Glyphs.find(character);
    if (it != Glyphs.end())
    {
        outGlyph = it->second;
        return true;
    }

    auto spaceIt = Glyphs.find(" ");
    if (spaceIt != Glyphs.end())
    {
        outGlyph = spaceIt->second;
        return true;
    }
    return false;
}

FontGlyph FontAsset::GetGlyph(const TEString &character) const
{
    FontGlyph g;
    GetGlyph(character, g);
    return g;
}

bool FontAsset::HasGlyph(const TEString &character) const { return Glyphs.find(character) != Glyphs.end(); }

float32 FontAsset::GetKerning(const TEString &first, const TEString &second) const
{
    if (first.IsEmpty() || second.IsEmpty())
        return 0.0f;

    TEString key = first + "_" + second;
    auto it = Kerning.find(key);
    return (it != Kerning.end()) ? it->second : 0.0f;
}

void FontAsset::SetKerning(const TEString &first, const TEString &second, float32 kern)
{
    if (!first.IsEmpty() && !second.IsEmpty())
    {
        TEString key = first + "_" + second;
        Kerning[key] = kern;
    }
}

TEVector2 FontAsset::MeasureString(const TEString &text, float32 scale) const
{
    float32 x = 0.0f;
    float32 maxWidth = 0.0f;
    float32 totalHeight = LineHeight * scale;

    for (size_t i = 0; i < text.Len(); ++i)
    {
        char c = text.c_str()[i];
        if (c == '\n')
        {
            maxWidth = Max(maxWidth, x);
            x = 0.0f;
            totalHeight += LineHeight * scale;
            continue;
        }

        TEString charStr(&c, 1);
        FontGlyph g;
        if (GetGlyph(charStr, g))
        {
            x += g.AdvanceX * scale;
        }
    }
    maxWidth = Max(maxWidth, x);
    return TEVector2(maxWidth, totalHeight);
}

float32 FontAsset::MeasureStringWidth(const TEString &text, float32 scale) const
{
    return MeasureString(text, scale).x;
}

bool FontAsset::LoadFromFile(FontAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("FontAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    outAsset.Glyphs.Clear();
    outAsset.Kerning.clear();
    outAsset.Styles.Clear();
    outAsset.ActiveStyle = "Regular";

    bool success = TEFileSystem::ForEachLine(path,
                                             [&](const TEString &line)
                                             {
                                                 if (line.StartsWith("FontAsset: "))
                                                 {
                                                     outAsset.Name = line.Mid(11).Trim();
                                                 }
                                                 else if (line.StartsWith("SourcePath: "))
                                                 {
                                                     outAsset.SourcePath = line.Mid(12).Trim();
                                                 }
                                                 else if (line.StartsWith("AtlasTexturePath: "))
                                                 {
                                                     outAsset.AtlasTexturePath = line.Mid(18).Trim();
                                                 }
                                                 else if (line.StartsWith("PixelSize: "))
                                                 {
                                                     outAsset.PixelSize = line.Mid(11).ToFloat();
                                                 }
                                                 else if (line.StartsWith("AtlasWidth: "))
                                                 {
                                                     outAsset.AtlasWidth = TECast<uint32>(line.Mid(12).ToUInt64());
                                                 }
                                                 else if (line.StartsWith("AtlasHeight: "))
                                                 {
                                                     outAsset.AtlasHeight = TECast<uint32>(line.Mid(13).ToUInt64());
                                                 }
                                                 else if (line.StartsWith("LineHeight: "))
                                                 {
                                                     outAsset.LineHeight = line.Mid(12).ToFloat();
                                                 }
                                                 else if (line.StartsWith("Ascent: "))
                                                 {
                                                     outAsset.Ascent = line.Mid(8).ToFloat();
                                                 }
                                                 else if (line.StartsWith("Descent: "))
                                                 {
                                                     outAsset.Descent = line.Mid(9).ToFloat();
                                                 }
                                                 else if (line.StartsWith("ActiveStyle: "))
                                                 {
                                                     outAsset.ActiveStyle = line.Mid(13).Trim();
                                                 }
                                                 else if (line.StartsWith("Style: "))
                                                 {
                                                     auto parts = line.Mid(7).Split("|");
                                                     if (parts.Num() >= 2)
                                                     {
                                                         FontStyleEntry entry;
                                                         entry.StyleName = parts[0].Trim();
                                                         entry.PixelSize = parts[1].ToFloat();
                                                         if (parts.Num() >= 3)
                                                             entry.SourcePath = parts[2].Trim();
                                                         if (!entry.StyleName.IsEmpty())
                                                             outAsset.Styles[entry.StyleName] = entry;
                                                     }
                                                 }
                                                 else if (line.StartsWith("Glyph: "))
                                                 {
                                                     auto parts = line.Mid(7).Split("|");
                                                     if (parts.Num() >= 7)
                                                     {
                                                         FontGlyph g;
                                                         g.Character = parts[0];
                                                         g.AdvanceX = parts[1].ToFloat();
                                                         g.BearingX = parts[2].ToFloat();
                                                         g.BearingY = parts[3].ToFloat();
                                                         g.Width = parts[4].ToFloat();
                                                         g.Height = parts[5].ToFloat();

                                                         auto uvParts = parts[6].Split(" ");
                                                         if (uvParts.Num() >= 4)
                                                         {
                                                             g.UV.x = uvParts[0].ToFloat();
                                                             g.UV.y = uvParts[1].ToFloat();
                                                             g.UV.z = uvParts[2].ToFloat();
                                                             g.UV.w = uvParts[3].ToFloat();
                                                         }

                                                         outAsset.Glyphs[g.Character] = g;
                                                     }
                                                 }
                                                 else if (line.StartsWith("Kerning: "))
                                                 {
                                                     auto parts = line.Mid(9).Split("|");
                                                     if (parts.Num() >= 3)
                                                     {
                                                         TEString key = parts[0] + "_" + parts[1];
                                                         outAsset.Kerning[key] = parts[2].ToFloat();
                                                     }
                                                 }
                                                 return true;
                                             });

    if (outAsset.Styles.IsEmpty())
    {
        outAsset.Styles[outAsset.ActiveStyle] =
            FontStyleEntry{outAsset.ActiveStyle, outAsset.SourcePath, outAsset.PixelSize};
    }

    if (!outAsset.AtlasTexturePath.IsEmpty())
    {
        outAsset.AtlasTexture = CreateRef<Texture>(outAsset.AtlasTexturePath);
    }

    return success;
}

bool FontAsset::SaveToFile(const FontAsset &asset, const TEString &path)
{
    TEString out;
    out += TEString("FontAsset: ") + asset.Name + "\n";
    out += TEString("SourcePath: ") + asset.SourcePath + "\n";
    out += TEString("AtlasTexturePath: ") + asset.AtlasTexturePath + "\n";
    out += TEString("PixelSize: ") + TEString::FromFloat(asset.PixelSize) + "\n";
    out += TEString("AtlasWidth: ") + TEString::FromInt(TECast<int32>(asset.AtlasWidth)) + "\n";
    out += TEString("AtlasHeight: ") + TEString::FromInt(TECast<int32>(asset.AtlasHeight)) + "\n";
    out += TEString("LineHeight: ") + TEString::FromFloat(asset.LineHeight) + "\n";
    out += TEString("Ascent: ") + TEString::FromFloat(asset.Ascent) + "\n";
    out += TEString("Descent: ") + TEString::FromFloat(asset.Descent) + "\n";
    out += TEString("ActiveStyle: ") + asset.ActiveStyle + "\n";
    for (const auto &[sName, sEntry] : asset.Styles)
    {
        out += TEString("Style: ") + sEntry.StyleName + "|" + TEString::FromFloat(sEntry.PixelSize) + "|" +
               sEntry.SourcePath + "\n";
    }
    out += TEString("GlyphCount: ") + TEString::FromInt(TECast<int32>(asset.Glyphs.size())) + "\n";

    for (const auto &[ch, g] : asset.Glyphs)
    {
        out += TEString("Glyph: ") + g.Character + "|" + TEString::FromFloat(g.AdvanceX) + "|" +
               TEString::FromFloat(g.BearingX) + "|" + TEString::FromFloat(g.BearingY) + "|" +
               TEString::FromFloat(g.Width) + "|" + TEString::FromFloat(g.Height) + "|" + TEString::FromFloat(g.UV.x) +
               " " + TEString::FromFloat(g.UV.y) + " " + TEString::FromFloat(g.UV.z) + " " +
               TEString::FromFloat(g.UV.w) + "\n";
    }

    out += TEString("KerningCount: ") + TEString::FromInt(TECast<int32>(asset.Kerning.size())) + "\n";
    for (const auto &[key, kern] : asset.Kerning)
    {
        auto keyParts = key.Split("_");
        if (keyParts.Num() >= 2)
        {
            out += TEString("Kerning: ") + keyParts[0] + "|" + keyParts[1] + "|" + TEString::FromFloat(kern) + "\n";
        }
    }

    if (!TEFileSystem::WriteAllText(path, out))
    {
        TE_CORE_ERROR("FontAsset: Failed to open file for writing: {0}", path);
        return false;
    }
    return true;
}

bool FontAsset::AddStyle(const TEString &styleName, const TEString &ttfPath, float32 pixelSize)
{
    TEString trimmed = styleName.Trim();
    if (trimmed.IsEmpty() || Styles.Find(trimmed) != nullptr)
        return false;

    FontStyleEntry entry;
    entry.StyleName = trimmed;
    entry.SourcePath = ttfPath;
    entry.PixelSize = (pixelSize > 0.0f) ? pixelSize : PixelSize;
    Styles[trimmed] = entry;
    ActiveStyle = trimmed;
    SourcePath = entry.SourcePath;
    PixelSize = entry.PixelSize;

    if (!entry.SourcePath.IsEmpty() && TEFileSystem::Exists(entry.SourcePath))
    {
        BakeFromTTF(entry.SourcePath, entry.PixelSize, AtlasWidth, AtlasHeight);
    }
    else
    {
        AtlasTexture = nullptr;
        AtlasTexturePath = "";
        Glyphs.Clear();
        Kerning.clear();
    }
    return true;
}

bool FontAsset::RemoveStyle(const TEString &styleName)
{
    if (Styles.Num() <= 1 || !Styles.Find(styleName))
        return false;

    Styles.Remove(styleName);
    if (ActiveStyle == styleName)
    {
        for (const auto &[k, v] : Styles)
        {
            SetActiveStyle(k);
            break;
        }
    }
    return true;
}

bool FontAsset::RenameStyle(const TEString &oldName, const TEString &newName)
{
    TEString trimmed = newName.Trim();
    if (trimmed.IsEmpty() || oldName == trimmed || Styles.Find(trimmed) != nullptr)
        return false;

    auto *existing = Styles.Find(oldName);
    if (!existing)
        return false;

    FontStyleEntry updated = *existing;
    updated.StyleName = trimmed;
    Styles.Remove(oldName);
    Styles[trimmed] = updated;
    if (ActiveStyle == oldName)
        ActiveStyle = trimmed;
    return true;
}

bool FontAsset::SetActiveStyle(const TEString &styleName)
{
    auto *entry = Styles.Find(styleName);
    if (!entry)
        return false;

    ActiveStyle = styleName;
    SourcePath = entry->SourcePath;
    PixelSize = entry->PixelSize;
    if (!entry->SourcePath.IsEmpty() && TEFileSystem::Exists(entry->SourcePath))
    {
        BakeFromTTF(entry->SourcePath, entry->PixelSize, AtlasWidth, AtlasHeight);
    }
    else
    {
        AtlasTexture = nullptr;
        AtlasTexturePath = "";
        Glyphs.Clear();
        Kerning.clear();
    }
    return true;
}

TEArray<TEString> FontAsset::GetStyleNames() const
{
    TEArray<TEString> names;
    for (const auto &[k, v] : Styles)
    {
        names.Add(k);
    }
    return names;
}

const FontStyleEntry *FontAsset::GetStyle(const TEString &styleName) const { return Styles.Find(styleName); }

static AssetTypeDescriptor MakeFontAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "Font";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<FontAsset>();
    desc.SupportedImportExts.Add(".ttf");
    desc.SupportedImportExts.Add(".otf");
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/2D/FontIcon.png";
    desc.DefaultHoverDescription = "TimeEngine vector TrueType/OpenType font asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<FontAsset>(h);
        if (!data)
            data = w.AddData<FontAsset>(h);
        return data && FontAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<FontAsset>(h);
        return data && FontAsset::SaveToFile(*data, path);
    };
    desc.ImportFn = [](AssetWorld &, const TEString &srcPath, const AssetImportConfig &config,
                       const TEString &dstPath) -> bool
    {
        FontAsset font;
        font.Name = dstPath.GetStem();
        float32 fontSize = (config.FontSize > 0.0f) ? config.FontSize : 32.0f;
        uint32 atlasW = (config.AtlasWidth > 0) ? config.AtlasWidth : 1024;
        uint32 atlasH = (config.AtlasHeight > 0) ? config.AtlasHeight : 1024;
        if (!font.BakeFromTTF(srcPath, fontSize, atlasW, atlasH))
            return false;
        return FontAsset::SaveToFile(font, dstPath);
    };
    desc.ReimportFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<FontAsset>(h);
        if (!data)
            data = w.AddData<FontAsset>(h);
        if (!data || !FontAsset::LoadFromFile(*data, path))
            return false;
        if (!data->SourcePath.IsEmpty() && TEFileSystem::Exists(data->SourcePath))
        {
            if (!data->BakeFromTTF(data->SourcePath, data->PixelSize, data->AtlasWidth, data->AtlasHeight))
                return false;
            return FontAsset::SaveToFile(*data, path);
        }
        return true;
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<FontAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<FontAsset>(dst);
        if (!dstData)
            dstData = w.AddData<FontAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<FontAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewFont" : name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        FontAsset font(path.GetStem());
        FontAsset::SaveToFile(font, path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(Font, MakeFontAssetDescriptor())
