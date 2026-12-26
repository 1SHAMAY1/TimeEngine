#pragma once

#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"

struct TE_API FontGlyph
{
    TEString Character = " ";
    float32 AdvanceX = 0.0f;
    float32 BearingX = 0.0f;
    float32 BearingY = 0.0f;
    float32 Width = 0.0f;
    float32 Height = 0.0f;
    TEVector4 UV{0.0f, 0.0f, 0.0f, 0.0f}; // u0, v0, u1, v1
};

struct TE_API FontStyleEntry
{
    TEString StyleName = "Regular";
    TEString SourcePath;
    float32 PixelSize = 32.0f;
};

// Pure-data Font asset stored directly in AssetWorld ECS chunks.
// Heavy GPU atlas texture stays in the handle-backed Texture/RHI pool.
TE_STRUCT()
struct TE_API FontAsset
{
    GENERATED_BODY(FontAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewFont";
    TE_PROPERTY(DisplayName = "Source Path")
    TEString SourcePath = "";
    TE_PROPERTY(DisplayName = "Atlas Texture Path")
    TEString AtlasTexturePath = "";
    TE_PROPERTY(DisplayName = "Pixel Size")
    float32 PixelSize = 32.0f;
    TE_PROPERTY(DisplayName = "Atlas Width")
    uint32 AtlasWidth = 512;
    TE_PROPERTY(DisplayName = "Atlas Height")
    uint32 AtlasHeight = 512;
    TE_PROPERTY(DisplayName = "Line Height")
    float32 LineHeight = 36.0f;
    TE_PROPERTY(DisplayName = "Ascent")
    float32 Ascent = 28.0f;
    TE_PROPERTY(DisplayName = "Descent")
    float32 Descent = -8.0f;
    TE_PROPERTY(DisplayName = "Active Style")
    TEString ActiveStyle = "Regular";

    TEMap<TEString, FontGlyph> Glyphs;
    TEMap<TEString, float32> Kerning;
    TEMap<TEString, FontStyleEntry> Styles;
    TERef<Texture> AtlasTexture;

    FontAsset();
    explicit FontAsset(const TEString &name, float32 pixelSize = 32.0f);

    bool BakeFromTTF(const TEString &ttfPath, float32 pixelSize = 32.0f, uint32 atlasWidth = 512,
                     uint32 atlasHeight = 512);

    bool GetGlyph(const TEString &character, FontGlyph &outGlyph) const;
    FontGlyph GetGlyph(const TEString &character) const;
    bool HasGlyph(const TEString &character) const;
    float32 GetKerning(const TEString &first, const TEString &second) const;
    void SetKerning(const TEString &first, const TEString &second, float32 kern);
    TERef<Texture> GetAtlasTexture();

    float32 MeasureStringWidth(const TEString &text, float32 scale = 1.0f) const;
    TEVector2 MeasureString(const TEString &text, float32 scale = 1.0f) const;

    bool AddStyle(const TEString &styleName, const TEString &ttfPath = "", float32 pixelSize = 32.0f);
    bool RemoveStyle(const TEString &styleName);
    bool RenameStyle(const TEString &oldName, const TEString &newName);
    bool SetActiveStyle(const TEString &styleName);
    TEArray<TEString> GetStyleNames() const;
    const FontStyleEntry *GetStyle(const TEString &styleName) const;

    static bool LoadFromFile(FontAsset &outAsset, const TEString &path);
    static bool SaveToFile(const FontAsset &asset, const TEString &path);
};
