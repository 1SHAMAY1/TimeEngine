#include "PreRequisites.h"
#include "SpriteComponent.hpp"
#include "AssetManager.hpp"
#include "Material.hpp"
#include "Renderer2D.hpp"
#include "Texture.hpp"

void SpriteComponent::OnPropertyChanged(const TEString &propertyName)
{
    if (propertyName == "TexturePath" || propertyName == "TextureHandle")
    {
        TextureRef = nullptr;
    }
}

void SpriteComponent::OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel, const TERef<Material> &material) const
{
    if (!renderer)
        return;

    TERef<Texture> tex = TextureRef;
    if (!tex && TextureHandle != 0)
    {
        tex = AssetManager::GetAsset<Texture>(TextureHandle);
    }
    if (!tex && !TexturePath.empty())
    {
        AssetHandle h = AssetManager::LoadAsset(TexturePath);
        if (h != 0)
        {
            tex = AssetManager::GetAsset<Texture>(h);
        }
        if (!tex)
        {
            tex = CreateRef<Texture>(TexturePath);
        }
    }

    if (tex)
    {
        renderer->DrawQuad(worldModel, tex, 1.0f, Color);
    }
    else
    {
        renderer->DrawQuad(worldModel, Color);
    }
}
