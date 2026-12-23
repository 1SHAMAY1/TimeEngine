#pragma once

#include "Asset.hpp"
#include "GameplayUtils.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"

struct TE_API FontGlyph
{
    TEString Character = " ";
    float AdvanceX = 0.0f;
    float BearingX = 0.0f;
    float BearingY = 0.0f;
    float Width = 0.0f;
    float Height = 0.0f;
    TEVector4 UV{0.0f, 0.0f, 0.0f, 0.0f}; // u0, v0, u1, v1
};

struct TE_API FontStyleEntry
{
    TEString StyleName = "Regular";
    TEString SourcePath;
    float PixelSize = 32.0f;
};

TE_CLASS()
class TE_API FontAsset : public Asset
{
public:
    GENERATED_BODY(FontAsset)

    FontAsset();
    FontAsset(const TEString &name, float pixelSize = 32.0f);
    virtual ~FontAsset() = default;

    // Asset Overrides
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".tefont"; }
    virtual TEString GetDefaultIconPath() const override { return "Resources/Editor/Icons/Assets/2D/FontIcon.png"; }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path);
    virtual void OnContentBrowserCreate(const TEString &path) override;

    virtual TEArray<TEString> GetSupportedImportExtensions() const override { return {".ttf", ".otf"}; }
    virtual bool ImportFromSource(const TEString &sourceFilePath, const struct AssetImportConfig &config,
                                  const TEString &destinationAssetPath) override;

    // Font Atlas Baking
    bool BakeFromTTF(const TEString &ttfPath, float pixelSize = 32.0f, uint32_t atlasWidth = 512,
                     uint32_t atlasHeight = 512);

    // Typography Metrics & Query
    bool GetGlyph(const TEString &character, FontGlyph &outGlyph) const;
    FontGlyph GetGlyph(const TEString &character) const;
    bool HasGlyph(const TEString &character) const;
    float GetKerning(const TEString &first, const TEString &second) const;
    void SetKerning(const TEString &first, const TEString &second, float kern);
    float GetLineHeight() const { return m_LineHeight; }
    float GetAscent() const { return m_Ascent; }
    float GetDescent() const { return m_Descent; }
    float GetPixelSize() const { return m_PixelSize; }
    uint32_t GetAtlasWidth() const { return m_AtlasWidth; }
    uint32_t GetAtlasHeight() const { return m_AtlasHeight; }

    const TEString &GetSourcePath() const { return m_SourcePath; }
    const TEString &GetAtlasTexturePath() const { return m_AtlasTexturePath; }
    TERef<Texture> GetAtlasTexture();

    const TEMap<TEString, FontGlyph> &GetGlyphs() const { return m_Glyphs; }

    float MeasureStringWidth(const TEString &text, float scale = 1.0f) const;
    TEVector2 MeasureString(const TEString &text, float scale = 1.0f) const;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    // Style Variants (Regular, Bold, Italic, etc.)
    bool AddStyle(const TEString &styleName, const TEString &ttfPath = "", float pixelSize = 32.0f);
    bool RemoveStyle(const TEString &styleName);
    bool RenameStyle(const TEString &oldName, const TEString &newName);
    bool SetActiveStyle(const TEString &styleName);
    const TEString &GetActiveStyle() const { return m_ActiveStyle; }
    TEArray<TEString> GetStyleNames() const;
    const FontStyleEntry *GetStyle(const TEString &styleName) const;

protected:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewFont";
    TEString m_AssetTypeName = "Font";
    TEString m_Description = "TimeEngine vector TrueType/OpenType font asset";

    TEString m_SourcePath;
    TEString m_AtlasTexturePath;
    float m_PixelSize = 32.0f;
    uint32_t m_AtlasWidth = 512;
    uint32_t m_AtlasHeight = 512;
    float m_LineHeight = 36.0f;
    float m_Ascent = 28.0f;
    float m_Descent = -8.0f;

    TEMap<TEString, FontGlyph> m_Glyphs;
    TEMap<TEString, float> m_Kerning;
    TEMap<TEString, FontStyleEntry> m_Styles;
    TEString m_ActiveStyle = "Regular";

    TERef<Texture> m_AtlasTexture;
};
