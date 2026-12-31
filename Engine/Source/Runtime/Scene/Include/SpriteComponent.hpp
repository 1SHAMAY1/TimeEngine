#pragma once
#include "ComponentRegistry.hpp"
#include "Material.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"

TE_CLASS(Component, DisplayName = "Sprite Component", Category = "2D Rendering", IconKey = "Assets/2D/SpriteIcon")
class TE_API SpriteComponent
{
public:
    GENERATED_BODY(SpriteComponent)

    TE_PROPERTY(DisplayName = "Texture Path", Category = "Asset:Texture")
    TEString TexturePath = "";

    TE_PROPERTY(DisplayName = "Texture Asset", Category = "Rendering")
    AssetHandle TextureHandle = 0;

    TE_PROPERTY(DisplayName = "Material Asset", Category = "Rendering")
    AssetHandle MaterialHandle = 0;

    TE_PROPERTY(DisplayName = "Color", Category = "Rendering")
    TEColor Color = TEColor::White();

    TE_PROPERTY(DisplayName = "Size", Category = "Rendering")
    TEVector2 Size = TEVector2(1.0f, 1.0f);

    TE_PROPERTY(DisplayName = "UV Rect", Category = "Rendering")
    TEVector4 UVRect = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);

    TE_PROPERTY(DisplayName = "Flip X", Category = "Rendering")
    bool FlipX = false;

    TE_PROPERTY(DisplayName = "Flip Y", Category = "Rendering")
    bool FlipY = false;

    SpriteComponent() = default;
    SpriteComponent(const TERef<class Texture> &texture, const TEColor &color = TEColor::White())
        : TextureRef(texture), Color(color)
    {
    }

    TE_FUNCTION()
    void SetColor(const TEColor &color) { Color = color; }

    TE_FUNCTION()
    void SetTexturePath(const TEString &path) { TexturePath = path; }

    TE_FUNCTION()
    void SetMaterialHandle(uint64_t handle)
    {
        MaterialHandle = handle;
        InvalidateRenderCache();
    }

    TE_FUNCTION()
    void SetSize(float32 width, float32 height) { Size = TEVector2(width, height); }

    TE_FUNCTION()
    void SetUVRect(float32 u0, float32 v0, float32 u1, float32 v1) { UVRect = TEVector4(u0, v0, u1, v1); }

    TE_FUNCTION()
    void SetFlip(bool flipX, bool flipY)
    {
        FlipX = flipX;
        FlipY = flipY;
    }

    TERef<class Texture> TextureRef;

    // Transient runtime extraction cache (non-reflected; auto-invalidated by handle/path/AssetManager epoch)
    mutable AssetHandle CachedTextureHandle = 0;
    mutable TEString CachedTexturePath;
    mutable TERef<class Texture> CachedResolvedTexture;
    mutable bool CachedTextureFailed = false;
    mutable AssetHandle CachedMaterialHandle = 0;
    mutable TERef<Material> CachedMaterialRef;
    mutable uint64_t CachedMaterialSortKey = 0;
    mutable uint64_t CachedAssetEpoch = 0;

    void InvalidateRenderCache() const
    {
        CachedTextureHandle = 0;
        CachedTexturePath.Clear();
        CachedResolvedTexture.Reset();
        CachedTextureFailed = false;
        CachedMaterialHandle = 0;
        CachedMaterialRef.Reset();
        CachedMaterialSortKey = 0;
        CachedAssetEpoch = 0;
    }

    void OnPropertyChanged(const TEString &propertyName);
    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const;
};

