#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"

TE_CLASS()
class TE_API SpriteComponent : public TComponent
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

    SpriteComponent() = default;
    SpriteComponent(const TERef<class Texture> &texture, const TEColor &color = TEColor::White())
        : TextureRef(texture), Color(color)
    {
    }

    TE_FUNCTION()
    void SetColor(const TEColor &color) { Color = color; }

    TE_FUNCTION()
    void SetTexturePath(const TEString &path) { TexturePath = path; }

    TERef<class Texture> TextureRef;

    virtual void OnPropertyChanged(const TEString &propertyName) override;
    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(SpriteComponent, "Sprite Component")
TE_REGISTER_PROPERTY(SpriteComponent, TEString, TexturePath, "Texture Path")
TE_REGISTER_PROPERTY(SpriteComponent, AssetHandle, TextureHandle, "Texture Asset")
TE_REGISTER_PROPERTY(SpriteComponent, AssetHandle, MaterialHandle, "Material Asset")
TE_REGISTER_PROPERTY(SpriteComponent, TEColor, Color, "Color")
TE_REGISTER_PRESET(SpriteComponent, "Sprite", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<SpriteComponent>(id); })
#endif
