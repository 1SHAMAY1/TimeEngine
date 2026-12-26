#include "PreRequisites.h"
#include "Sprite.hpp"
#include "Log.h"
#include "SpriteSerializer.hpp"
#include "Texture.hpp"
#include "AssetRegistry.hpp"
#include "AssetManager.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"

#include "Project/Project.hpp"

bool Sprite::LoadFromFile(const TEString &path)
{
    auto self = TERef<Sprite>(this, [](Sprite *) {});
    SpriteSerializer serializer(self);
    return serializer.Deserialize(path);
}

bool Sprite::SaveToFile(const TEString &path)
{
    auto self = TERef<Sprite>(this, [](Sprite *) {});
    SpriteSerializer serializer(self);
    return serializer.Serialize(path);
}

void Sprite::SetTextureHandle(AssetHandle handle)
{
    m_TextureHandle = handle;
    if (m_TextureHandle == 0)
    {
        m_TexturePath = "";
        m_Texture.reset();
        return;
    }

    TEString path = AssetRegistry::GetPath(m_TextureHandle);
    if (!path.empty())
    {
        m_TexturePath = path;
    }

    m_Texture = AssetManager::GetAsset<Texture>(m_TextureHandle);
    if (!m_Texture && !m_TexturePath.empty() && TEFileSystem::Exists(m_TexturePath))
    {
        m_Texture = CreateRef<Texture>(m_TexturePath);
    }
}

void Sprite::SetTexturePath(const TEString &path)
{
    m_TexturePath = path.LexicallyNormal();
    if (m_TexturePath.empty())
    {
        m_TextureHandle = 0;
        m_Texture.reset();
        return;
    }

    TEString resolved = m_TexturePath;
    if (!TEFileSystem::Exists(resolved))
    {
        if (Project::GetActive())
        {
            TEString assetRel = (Project::GetAssetDirectory() / m_TexturePath).LexicallyNormal();
            if (TEFileSystem::Exists(assetRel))
                resolved = assetRel;
            else
            {
                TEString projRel = (Project::GetProjectDirectory() / m_TexturePath).LexicallyNormal();
                if (TEFileSystem::Exists(projRel))
                    resolved = projRel;
            }
        }
    }

    if (TEFileSystem::Exists(resolved))
    {
        m_TextureHandle = AssetRegistry::RegisterPath(resolved);
        m_Texture = AssetManager::GetAsset<Texture>(m_TextureHandle);
        if (!m_Texture)
        {
            m_Texture = CreateRef<Texture>(resolved);
        }
    }
}

void Sprite::GenerateAutoContourCollider(float alphaThreshold)
{
    // Generate default box contour points if no custom outline algorithm provided
    m_CustomColliderPoints.Empty();
    m_CustomColliderPoints.Add({-0.5f, -0.5f});
    m_CustomColliderPoints.Add({0.5f, -0.5f});
    m_CustomColliderPoints.Add({0.5f, 0.5f});
    m_CustomColliderPoints.Add({-0.5f, 0.5f});
}

void Sprite::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewSprite";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    auto newSprite = CreateRef<Sprite>();
    SpriteSerializer serializer(newSprite);
    if (serializer.Serialize(finalPath))
    {
        TE_CORE_INFO("Created New Sprite at {0}", finalPath.c_str());
    }
    else
    {
        TE_CORE_ERROR("Failed to serialize and create Sprite at {0}", finalPath.c_str());
    }
}

static AssetTypeDescriptor MakeSpriteAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "Sprite";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<Sprite>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/2D/SpriteIcon.png";
    desc.DefaultHoverDescription = "TimeEngine 2D Sprite Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto sprite = CreateRef<Sprite>();
        if (!sprite->LoadFromFile(path))
            return false;
        w.SetPayloadRef<Sprite>(h, sprite);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto sprite = w.GetPayloadRef<Sprite>(h);
        return sprite && sprite->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle, AssetHandle dst) -> bool
    {
        w.SetPayloadRef<Sprite>(dst, CreateRef<Sprite>());
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto sprite = CreateRef<Sprite>();
        sprite->SetName(name.IsEmpty() ? "New Sprite" : name);
        w.SetPayloadRef<Sprite>(h, sprite);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        Sprite::CreateDefaultOnDisk(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(Sprite, MakeSpriteAssetDescriptor())
