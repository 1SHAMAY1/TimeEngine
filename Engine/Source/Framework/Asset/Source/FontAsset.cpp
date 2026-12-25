#include "PreRequisites.h"
#include "FontAsset.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Texture.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(FontAsset);

FontAsset::FontAsset() { m_Styles["Regular"] = FontStyleEntry{"Regular", "", m_PixelSize}; }

FontAsset::FontAsset(const TEString &name, float pixelSize) : m_Name(name), m_PixelSize(pixelSize)
{
    m_Styles["Regular"] = FontStyleEntry{"Regular", "", m_PixelSize};
}

TERef<Asset> FontAsset::Clone() const
{
    auto copy = CreateRef<FontAsset>(m_Name);
    copy->m_SourcePath = m_SourcePath;
    copy->m_AtlasTexturePath = m_AtlasTexturePath;
    copy->m_PixelSize = m_PixelSize;
    copy->m_AtlasWidth = m_AtlasWidth;
    copy->m_AtlasHeight = m_AtlasHeight;
    copy->m_LineHeight = m_LineHeight;
    copy->m_Ascent = m_Ascent;
    copy->m_Descent = m_Descent;
    copy->m_Glyphs = m_Glyphs;
    copy->m_Kerning = m_Kerning;
    copy->m_Styles = m_Styles;
    copy->m_ActiveStyle = m_ActiveStyle;
    copy->m_AtlasTexture = m_AtlasTexture;
    return copy;
}

bool FontAsset::BakeFromTTF(const TEString &ttfPath, float pixelSize, uint32_t atlasWidth, uint32_t atlasHeight)
{
    TEArray<uint8_t> ttfBuffer = TEFileSystem::ReadAllBytes(ttfPath);
    if (ttfBuffer.IsEmpty())
    {
        TE_CORE_ERROR("FontAsset::BakeFromTTF - Failed to read TTF file: {0}", ttfPath);
        return false;
    }

    m_SourcePath = ttfPath;
    m_PixelSize = pixelSize;
    m_AtlasWidth = atlasWidth;
    m_AtlasHeight = atlasHeight;
    m_Styles[m_ActiveStyle] = FontStyleEntry{m_ActiveStyle, ttfPath, pixelSize};

    TEArray<uint8_t> rgbaBitmap;
    if (!AssetManager::BakeFontAtlas(ttfBuffer, pixelSize, atlasWidth, atlasHeight, m_Ascent, m_Descent, m_LineHeight,
                                     m_Glyphs, rgbaBitmap))
    {
        TE_CORE_ERROR("FontAsset::BakeFromTTF - BakeFontAtlas failed for: {0}", ttfPath);
        return false;
    }

    TEString atlasPath = ttfPath.GetParentPath() / (ttfPath.GetStem() + "_Atlas.png");
    m_AtlasTexturePath = atlasPath;

    AssetManager::ExportImagePNG(atlasPath, atlasWidth, atlasHeight, 4, rgbaBitmap.data());
    TE_CORE_INFO("FontAsset::BakeFromTTF - Generated atlas at {0}", m_AtlasTexturePath);

    // Create / reload atlas texture
    m_AtlasTexture = CreateRef<Texture>(m_AtlasTexturePath);
    return true;
}

TERef<Texture> FontAsset::GetAtlasTexture()
{
    if (!m_AtlasTexture && !m_AtlasTexturePath.IsEmpty())
    {
        m_AtlasTexture = CreateRef<Texture>(m_AtlasTexturePath);
    }
    return m_AtlasTexture;
}

bool FontAsset::GetGlyph(const TEString &character, FontGlyph &outGlyph) const
{
    if (character.IsEmpty())
        return false;

    auto it = m_Glyphs.find(character);
    if (it != m_Glyphs.end())
    {
        outGlyph = it->second;
        return true;
    }

    auto spaceIt = m_Glyphs.find(" ");
    if (spaceIt != m_Glyphs.end())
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

bool FontAsset::HasGlyph(const TEString &character) const { return m_Glyphs.find(character) != m_Glyphs.end(); }

float FontAsset::GetKerning(const TEString &first, const TEString &second) const
{
    if (first.IsEmpty() || second.IsEmpty())
        return 0.0f;

    TEString key = first + "_" + second;
    auto it = m_Kerning.find(key);
    return (it != m_Kerning.end()) ? it->second : 0.0f;
}

void FontAsset::SetKerning(const TEString &first, const TEString &second, float kern)
{
    if (!first.IsEmpty() && !second.IsEmpty())
    {
        TEString key = first + "_" + second;
        m_Kerning[key] = kern;
    }
}

TEVector2 FontAsset::MeasureString(const TEString &text, float scale) const
{
    float x = 0.0f;
    float maxWidth = 0.0f;
    float totalHeight = m_LineHeight * scale;

    for (size_t i = 0; i < text.Len(); ++i)
    {
        char c = text.c_str()[i];
        if (c == '\n')
        {
            maxWidth = Max(maxWidth, x);
            x = 0.0f;
            totalHeight += m_LineHeight * scale;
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

bool FontAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("FontAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    m_Handle = AssetRegistry::RegisterPath(path);
    m_Glyphs.Clear();
    m_Kerning.clear();
    m_Styles.Clear();
    m_ActiveStyle = "Regular";

    bool success = TEFileSystem::ForEachLine(path,
                                             [this](const TEString &line)
                                             {
                                                 if (line.StartsWith("FontAsset: "))
                                                 {
                                                     m_Name = line.Mid(11).Trim();
                                                 }
                                                 else if (line.StartsWith("SourcePath: "))
                                                 {
                                                     m_SourcePath = line.Mid(12).Trim();
                                                 }
                                                 else if (line.StartsWith("AtlasTexturePath: "))
                                                 {
                                                     m_AtlasTexturePath = line.Mid(18).Trim();
                                                 }
                                                 else if (line.StartsWith("PixelSize: "))
                                                 {
                                                     m_PixelSize = line.Mid(11).ToFloat();
                                                 }
                                                 else if (line.StartsWith("AtlasWidth: "))
                                                 {
                                                     m_AtlasWidth = static_cast<uint32_t>(line.Mid(12).ToUInt64());
                                                 }
                                                 else if (line.StartsWith("AtlasHeight: "))
                                                 {
                                                     m_AtlasHeight = static_cast<uint32_t>(line.Mid(13).ToUInt64());
                                                 }
                                                 else if (line.StartsWith("LineHeight: "))
                                                 {
                                                     m_LineHeight = line.Mid(12).ToFloat();
                                                 }
                                                 else if (line.StartsWith("Ascent: "))
                                                 {
                                                     m_Ascent = line.Mid(8).ToFloat();
                                                 }
                                                 else if (line.StartsWith("Descent: "))
                                                 {
                                                     m_Descent = line.Mid(9).ToFloat();
                                                 }
                                                 else if (line.StartsWith("ActiveStyle: "))
                                                 {
                                                     m_ActiveStyle = line.Mid(13).Trim();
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
                                                             m_Styles[entry.StyleName] = entry;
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

                                                         m_Glyphs[g.Character] = g;
                                                     }
                                                 }
                                                 else if (line.StartsWith("Kerning: "))
                                                 {
                                                     auto parts = line.Mid(9).Split("|");
                                                     if (parts.Num() >= 3)
                                                     {
                                                         TEString key = parts[0] + "_" + parts[1];
                                                         m_Kerning[key] = parts[2].ToFloat();
                                                     }
                                                 }
                                                 return true;
                                             });

    if (m_Styles.IsEmpty())
    {
        m_Styles[m_ActiveStyle] = FontStyleEntry{m_ActiveStyle, m_SourcePath, m_PixelSize};
    }

    // Load texture atlas
    if (!m_AtlasTexturePath.IsEmpty())
    {
        m_AtlasTexture = CreateRef<Texture>(m_AtlasTexturePath);
    }

    return success;
}

bool FontAsset::SaveToFile(const TEString &path)
{
    TEString out;
    out += TEString("FontAsset: ") + m_Name + "\n";
    out += TEString("SourcePath: ") + m_SourcePath + "\n";
    out += TEString("AtlasTexturePath: ") + m_AtlasTexturePath + "\n";
    out += TEString("PixelSize: ") + TEString::FromFloat(m_PixelSize) + "\n";
    out += TEString("AtlasWidth: ") + TEString::FromInt(m_AtlasWidth) + "\n";
    out += TEString("AtlasHeight: ") + TEString::FromInt(m_AtlasHeight) + "\n";
    out += TEString("LineHeight: ") + TEString::FromFloat(m_LineHeight) + "\n";
    out += TEString("Ascent: ") + TEString::FromFloat(m_Ascent) + "\n";
    out += TEString("Descent: ") + TEString::FromFloat(m_Descent) + "\n";
    out += TEString("ActiveStyle: ") + m_ActiveStyle + "\n";
    for (const auto &[sName, sEntry] : m_Styles)
    {
        out += TEString("Style: ") + sEntry.StyleName + "|" + TEString::FromFloat(sEntry.PixelSize) + "|" +
               sEntry.SourcePath + "\n";
    }
    out += TEString("GlyphCount: ") + TEString::FromInt(static_cast<int>(m_Glyphs.size())) + "\n";

    for (const auto &[ch, g] : m_Glyphs)
    {
        out += TEString("Glyph: ") + g.Character + "|" + TEString::FromFloat(g.AdvanceX) + "|" +
               TEString::FromFloat(g.BearingX) + "|" + TEString::FromFloat(g.BearingY) + "|" +
               TEString::FromFloat(g.Width) + "|" + TEString::FromFloat(g.Height) + "|" + TEString::FromFloat(g.UV.x) +
               " " + TEString::FromFloat(g.UV.y) + " " + TEString::FromFloat(g.UV.z) + " " +
               TEString::FromFloat(g.UV.w) + "\n";
    }

    out += TEString("KerningCount: ") + TEString::FromInt(static_cast<int>(m_Kerning.size())) + "\n";
    for (const auto &[key, kern] : m_Kerning)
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

void FontAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = path.GetStem();
    SaveToFile(path);
}

float FontAsset::MeasureStringWidth(const TEString &text, float scale) const { return MeasureString(text, scale).x; }

bool FontAsset::ImportFromSource(const TEString &sourceFilePath, const AssetImportConfig &config,
                                 const TEString &destinationAssetPath)
{
    m_Name = destinationAssetPath.GetStem();
    float fontSize = (config.FontSize > 0.0f) ? config.FontSize : 32.0f;
    uint32_t atlasW = (config.AtlasWidth > 0) ? config.AtlasWidth : 1024;
    uint32_t atlasH = (config.AtlasHeight > 0) ? config.AtlasHeight : 1024;

    if (!BakeFromTTF(sourceFilePath, fontSize, atlasW, atlasH))
    {
        return false;
    }

    return SaveToFile(destinationAssetPath);
}

bool FontAsset::Reimport(const TEString &assetPath)
{
    if (!LoadFromFile(assetPath))
        return false;

    TEString src = GetSourcePath();
    if (!src.IsEmpty() && TEFileSystem::Exists(src))
    {
        if (!BakeFromTTF(src, GetPixelSize(), GetAtlasWidth(), GetAtlasHeight()))
            return false;
        return SaveToFile(assetPath);
    }
    return true;
}

bool FontAsset::AddStyle(const TEString &styleName, const TEString &ttfPath, float pixelSize)
{
    TEString trimmed = styleName.Trim();
    if (trimmed.IsEmpty() || m_Styles.Find(trimmed) != nullptr)
        return false;

    FontStyleEntry entry;
    entry.StyleName = trimmed;
    entry.SourcePath = ttfPath;
    entry.PixelSize = (pixelSize > 0.0f) ? pixelSize : m_PixelSize;
    m_Styles[trimmed] = entry;
    m_ActiveStyle = trimmed;
    m_SourcePath = entry.SourcePath;
    m_PixelSize = entry.PixelSize;

    if (!entry.SourcePath.IsEmpty() && TEFileSystem::Exists(entry.SourcePath))
    {
        BakeFromTTF(entry.SourcePath, entry.PixelSize, m_AtlasWidth, m_AtlasHeight);
    }
    else
    {
        m_AtlasTexture = nullptr;
        m_AtlasTexturePath = "";
        m_Glyphs.Clear();
        m_Kerning.clear();
    }
    return true;
}

bool FontAsset::RemoveStyle(const TEString &styleName)
{
    if (m_Styles.Num() <= 1 || !m_Styles.Find(styleName))
        return false;

    m_Styles.Remove(styleName);
    if (m_ActiveStyle == styleName)
    {
        for (const auto &[k, v] : m_Styles)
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
    if (trimmed.IsEmpty() || oldName == trimmed || m_Styles.Find(trimmed) != nullptr)
        return false;

    auto *existing = m_Styles.Find(oldName);
    if (!existing)
        return false;

    FontStyleEntry updated = *existing;
    updated.StyleName = trimmed;
    m_Styles.Remove(oldName);
    m_Styles[trimmed] = updated;
    if (m_ActiveStyle == oldName)
        m_ActiveStyle = trimmed;
    return true;
}

bool FontAsset::SetActiveStyle(const TEString &styleName)
{
    auto *entry = m_Styles.Find(styleName);
    if (!entry)
        return false;

    m_ActiveStyle = styleName;
    m_SourcePath = entry->SourcePath;
    m_PixelSize = entry->PixelSize;
    if (!entry->SourcePath.IsEmpty() && TEFileSystem::Exists(entry->SourcePath))
    {
        BakeFromTTF(entry->SourcePath, entry->PixelSize, m_AtlasWidth, m_AtlasHeight);
    }
    else
    {
        m_AtlasTexture = nullptr;
        m_AtlasTexturePath = "";
        m_Glyphs.Clear();
        m_Kerning.clear();
    }
    return true;
}

TEArray<TEString> FontAsset::GetStyleNames() const
{
    TEArray<TEString> names;
    for (const auto &[k, v] : m_Styles)
    {
        names.Add(k);
    }
    return names;
}

const FontStyleEntry *FontAsset::GetStyle(const TEString &styleName) const { return m_Styles.Find(styleName); }
