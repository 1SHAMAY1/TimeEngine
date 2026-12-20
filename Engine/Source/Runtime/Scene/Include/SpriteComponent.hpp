#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"

class TE_API SpriteComponent : public TComponent
{
public:
    GENERATED_BODY(SpriteComponent)

    T_PROPERTY(TEString, TexturePath, "Texture Path", "")
    T_PROPERTY(AssetHandle, TextureHandle, "Texture Asset", 0)
    T_PROPERTY(AssetHandle, NormalMapHandle, "Normal Map Asset", 0)
    T_PROPERTY(AssetHandle, EmissionMapHandle, "Emission Map Asset", 0)
    T_PROPERTY(float, EmissionIntensity, "Emission Intensity", 0.0f)
    T_PROPERTY(TEColor, Color, "Color", TEColor::White())

    SpriteComponent() = default;
    SpriteComponent(const TERef<class Texture> &texture, const TEColor &color = TEColor::White())
        : TextureRef(texture), Color(color)
    {
    }

    TERef<class Texture> TextureRef;

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(SpriteComponent, "Sprite Component")
T_REGISTER_PROPERTY(SpriteComponent, TEString, TexturePath, "Texture Path")
T_REGISTER_PROPERTY(SpriteComponent, AssetHandle, TextureHandle, "Texture Asset")
T_REGISTER_PROPERTY(SpriteComponent, AssetHandle, NormalMapHandle, "Normal Map Asset")
T_REGISTER_PROPERTY(SpriteComponent, AssetHandle, EmissionMapHandle, "Emission Map Asset")
T_REGISTER_PROPERTY(SpriteComponent, float, EmissionIntensity, "Emission Intensity")
T_REGISTER_PROPERTY(SpriteComponent, TEColor, Color, "Color")
T_REGISTER_PRESET(SpriteComponent, "Sprite", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<SpriteComponent>(id); })
#endif
