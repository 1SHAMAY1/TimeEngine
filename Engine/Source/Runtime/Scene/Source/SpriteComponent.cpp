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
        InvalidateRenderCache();
    }
    else if (propertyName == "MaterialHandle")
    {
        InvalidateRenderCache();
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
        float u0 = UVRect.x;
        float v0 = UVRect.y;
        float u1 = UVRect.z;
        float v1 = UVRect.w;
        if (FlipX)
            Swap(u0, u1);
        // Images load top-down (v=0 is image top), while RenderBatcher maps uvRect.y
        // to the quad bottom (-0.5) and uvRect.w to top (+0.5); invert V by default so sprites sit upright.
        if (!FlipY)
            Swap(v0, v1);

        const bool useSubRect = (u0 != 0.0f || v0 != 0.0f || u1 != 1.0f || v1 != 1.0f);
        const bool hasCustomSize = (Size.x != 1.0f || Size.y != 1.0f);
        if (useSubRect || hasCustomSize)
        {
            TEVector2 pos(worldModel[3][0], worldModel[3][1]);
            float sx = TEVector::Length(TEVector(worldModel[0])) * Size.x;
            float sy = TEVector::Length(TEVector(worldModel[1])) * Size.y;
            float rot = Atan2(worldModel[0].y, worldModel[0].x);
            if (Abs(rot) > 0.0001f)
                renderer->DrawRotatedQuadSubRect(pos, TEVector2(sx, sy), rot, tex, TEVector4(u0, v0, u1, v1), Color);
            else
                renderer->DrawQuadSubRect(pos, TEVector2(sx, sy), tex, TEVector4(u0, v0, u1, v1), Color);
        }
        else
        {
            renderer->DrawQuad(worldModel, tex, 1.0f, Color);
        }
    }
    else
    {
        renderer->DrawQuad(TEMatrix4::Scale(worldModel, TEVector(Size.x, Size.y, 1.0f)), Color);
    }
}
