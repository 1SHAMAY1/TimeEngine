#include "PreRequisites.h"
#include "Texture.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "RendererContext.hpp"
#include "TextureSerializer.hpp"
#include "Utils/TEFileSystem.hpp"

#ifdef TE_SUPPORT_DIRECTX11
#include "Renderer/DirectX11/DirectX11Texture.hpp"
#endif

#ifdef TE_SUPPORT_OPENGL
#include "Renderer/OpenGL/OpenGLTexture.hpp"
#endif

#ifdef TE_SUPPORT_OPENGLES
#include "Renderer/OpenGLES/OpenGLESTexture.hpp"
#endif

#ifdef TE_SUPPORT_VULKAN
#include "Renderer/Vulkan/VulkanTexture.hpp"
#endif

#ifdef TE_SUPPORT_METAL
#include "Renderer/Metal/MetalTexture.hpp"
#endif

TE_REGISTER_ASSET(Texture)

bool Texture::LoadFromFile(const TEString &path)
{
    TEString ext = path.GetExtension();
    if (ext == ".tetexture")
    {
        auto self = TERef<Texture>(this, [](Texture *) {});
        TextureSerializer serializer(self);
        return serializer.Deserialize(path);
    }
    else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga")
    {
        m_FilePath = path;
        m_Handle = AssetRegistry::RegisterPath(path);
        m_Name = path.GetStem();
        return LoadImageSource(path);
    }
    return false;
}

TERef<Texture> Texture::Create(uint32_t width, uint32_t height, const void *data)
{
    auto tex = CreateRef<Texture>();
    tex->CreateFromMemory(width, height, 4, data);
    return tex;
}

Texture::Texture(uint32_t width, uint32_t height, const void *data)
    : m_RendererID(0), m_NativeSRV(nullptr), m_NativeTexture(nullptr)
{
    CreateFromMemory(width, height, 4, data);
}

Texture::Texture(const TEString &path)
    : m_FilePath(path), m_RendererID(0), m_NativeSRV(nullptr), m_NativeTexture(nullptr)
{
    m_Handle = AssetRegistry::RegisterPath(path);
    m_Name = path.GetStem();

    if (path.GetExtension() == ".tetexture")
    {
        auto self = TERef<Texture>(this, [](Texture *) {});
        TextureSerializer serializer(self);
        serializer.Deserialize(path);
    }
    else
    {
        LoadImageSource(path);
    }
}

bool Texture::CreateFromMemory(uint32_t width, uint32_t height, uint32_t channels, const void *data)
{
    m_Width = width;
    m_Height = height;
    m_Channels = channels;

    GraphicsAPI currentAPI = RendererContext::GetAPI();
    if (currentAPI == GraphicsAPI::DirectX11)
    {
#ifdef TE_SUPPORT_DIRECTX11
        DirectX11CreateTexture2D(width, height, channels, (const uint8_t *)data,
                                 &m_NativeTexture, &m_NativeSRV);
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGL)
    {
#ifdef TE_SUPPORT_OPENGL
        m_RendererID = OpenGLCreateTexture2D(width, height, channels, (const uint8_t *)data,
                                            m_GenerateMipmaps, (int)m_FilterMode, (int)m_WrapMode, "InMemoryTexture");
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGLES)
    {
#ifdef TE_SUPPORT_OPENGLES
        m_RendererID = OpenGLESCreateTexture2D(width, height, channels, (const uint8_t *)data,
                                              m_GenerateMipmaps, (int)m_FilterMode, (int)m_WrapMode, "InMemoryTexture");
#endif
    }
    else if (currentAPI == GraphicsAPI::Vulkan)
    {
#ifdef TE_SUPPORT_VULKAN
        VulkanCreateTexture2D(width, height, channels, (const uint8_t *)data,
                              m_GenerateMipmaps, StaticCast<int>(m_FilterMode), StaticCast<int>(m_WrapMode),
                              &m_NativeTexture, &m_NativeSRV, &m_NativeSampler);
#endif
    }
    else if (currentAPI == GraphicsAPI::Metal)
    {
#ifdef TE_SUPPORT_METAL
        m_NativeTexture = MetalCreateTexture2D(width, height, channels, (const uint8_t *)data, m_GenerateMipmaps);
#endif
    }

    UpdateGPUParameters();
    return true;
}

bool Texture::LoadImageSource(const TEString &path)
{
    if (path.empty())
        return false;

    // Destroy prior GPU resources
    if (m_NativeSRV || m_NativeTexture)
    {
#ifdef TE_SUPPORT_DIRECTX11
        if (RendererContext::GetAPI() == GraphicsAPI::DirectX11)
            DirectX11DestroyTexture(m_NativeTexture, m_NativeSRV);
#endif
#ifdef TE_SUPPORT_VULKAN
        if (RendererContext::GetAPI() == GraphicsAPI::Vulkan)
            VulkanDestroyTexture(m_NativeTexture, m_NativeSRV, m_NativeSampler);
#endif
        m_NativeTexture = nullptr;
        m_NativeSRV = nullptr;
        m_NativeSampler = nullptr;
    }

#ifdef TE_SUPPORT_OPENGL
    if (m_RendererID != 0 && RendererContext::GetAPI() == GraphicsAPI::OpenGL)
    {
        OpenGLDestroyTexture(m_RendererID);
        m_RendererID = 0;
    }
#endif

#ifdef TE_SUPPORT_OPENGLES
    if (m_RendererID != 0 && RendererContext::GetAPI() == GraphicsAPI::OpenGLES)
    {
        OpenGLESDestroyTexture(m_RendererID);
        m_RendererID = 0;
    }
#endif

#ifdef TE_SUPPORT_METAL
    if (m_NativeTexture && RendererContext::GetAPI() == GraphicsAPI::Metal)
    {
        MetalDestroyTexture(m_NativeTexture);
        m_NativeTexture = nullptr;
    }
#endif

    m_FilePath = path;

    ImageData img = AssetManager::ImportImage(path, 4);
    if (img.IsValid())
    {
        m_Width = img.Width;
        m_Height = img.Height;
        m_Channels = img.Channels;

        GraphicsAPI currentAPI = RendererContext::GetAPI();

        if (currentAPI == GraphicsAPI::DirectX11)
        {
#ifdef TE_SUPPORT_DIRECTX11
            DirectX11CreateTexture2D(img.Width, img.Height, img.Channels, img.Data(),
                                     &m_NativeTexture, &m_NativeSRV);
#endif
        }
        else if (currentAPI == GraphicsAPI::OpenGL)
        {
#ifdef TE_SUPPORT_OPENGL
            m_RendererID = OpenGLCreateTexture2D(img.Width, img.Height, img.Channels, img.Data(),
                                                m_GenerateMipmaps, (int)m_FilterMode, (int)m_WrapMode, path.c_str());
#endif
        }
        else if (currentAPI == GraphicsAPI::OpenGLES)
        {
#ifdef TE_SUPPORT_OPENGLES
            m_RendererID = OpenGLESCreateTexture2D(img.Width, img.Height, img.Channels, img.Data(),
                                                  m_GenerateMipmaps, (int)m_FilterMode, (int)m_WrapMode, path.c_str());
#endif
        }
        else if (currentAPI == GraphicsAPI::Vulkan)
        {
#ifdef TE_SUPPORT_VULKAN
            VulkanCreateTexture2D(img.Width, img.Height, img.Channels, img.Data(),
                                  m_GenerateMipmaps, StaticCast<int>(m_FilterMode), StaticCast<int>(m_WrapMode),
                                  &m_NativeTexture, &m_NativeSRV, &m_NativeSampler);
#endif
        }
        else if (currentAPI == GraphicsAPI::Metal)
        {
#ifdef TE_SUPPORT_METAL
            m_NativeTexture = MetalCreateTexture2D(img.Width, img.Height, img.Channels, img.Data(), m_GenerateMipmaps);
#endif
        }

        UpdateGPUParameters();
        return true;
    }
    else
    {
        TE_CORE_ERROR("Texture: Failed to import image data for '{0}'", path.c_str());
        return false;
    }
}

void Texture::SetFilterMode(TextureFilterMode mode)
{
    m_FilterMode = mode;
    UpdateGPUParameters();
}

void Texture::SetWrapMode(TextureWrapMode mode)
{
    m_WrapMode = mode;
    UpdateGPUParameters();
}

void Texture::SetGenerateMipmaps(bool generate)
{
    m_GenerateMipmaps = generate;
    UpdateGPUParameters();
}

void Texture::UpdateGPUParameters()
{
    if (m_RendererID == 0)
        return;

    GraphicsAPI currentAPI = RendererContext::GetAPI();
    if (currentAPI == GraphicsAPI::OpenGL)
    {
#ifdef TE_SUPPORT_OPENGL
        OpenGLUpdateTextureParameters(m_RendererID, (int)m_FilterMode, (int)m_WrapMode, m_GenerateMipmaps);
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGLES)
    {
#ifdef TE_SUPPORT_OPENGLES
        OpenGLESUpdateTextureParameters(m_RendererID, (int)m_FilterMode, (int)m_WrapMode, m_GenerateMipmaps);
#endif
    }
}

Texture::~Texture()
{
#ifdef TE_SUPPORT_DIRECTX11
    if (m_NativeSRV || m_NativeTexture)
    {
        DirectX11DestroyTexture(m_NativeTexture, m_NativeSRV);
        m_NativeTexture = nullptr;
        m_NativeSRV = nullptr;
    }
#endif

#ifdef TE_SUPPORT_OPENGL
    if (m_RendererID && RendererContext::GetAPI() == GraphicsAPI::OpenGL)
    {
        OpenGLDestroyTexture(m_RendererID);
        m_RendererID = 0;
    }
#endif

#ifdef TE_SUPPORT_OPENGLES
    if (m_RendererID && RendererContext::GetAPI() == GraphicsAPI::OpenGLES)
    {
        OpenGLESDestroyTexture(m_RendererID);
        m_RendererID = 0;
    }
#endif

#ifdef TE_SUPPORT_VULKAN
    if (m_NativeTexture && RendererContext::GetAPI() == GraphicsAPI::Vulkan)
    {
        VulkanDestroyTexture(m_NativeTexture, m_NativeSRV, m_NativeSampler);
        m_NativeTexture = nullptr;
        m_NativeSRV = nullptr;
        m_NativeSampler = nullptr;
    }
#endif

#ifdef TE_SUPPORT_METAL
    if (m_NativeTexture && RendererContext::GetAPI() == GraphicsAPI::Metal)
    {
        MetalDestroyTexture(m_NativeTexture);
        m_NativeTexture = nullptr;
    }
#endif
}

void Texture::Bind(uint32_t slot) const
{
    GraphicsAPI currentAPI = RendererContext::GetAPI();
    if (currentAPI == GraphicsAPI::DirectX11)
    {
#ifdef TE_SUPPORT_DIRECTX11
        DirectX11BindTexture(m_NativeSRV, slot);
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGL)
    {
#ifdef TE_SUPPORT_OPENGL
        OpenGLBindTexture(m_RendererID, slot);
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGLES)
    {
#ifdef TE_SUPPORT_OPENGLES
        OpenGLESBindTexture(m_RendererID, slot);
#endif
    }
    else if (currentAPI == GraphicsAPI::Vulkan)
    {
#ifdef TE_SUPPORT_VULKAN
        VulkanBindTexture(m_NativeSRV, m_NativeSampler, slot);
#endif
    }
}

void Texture::Unbind() const
{
    GraphicsAPI currentAPI = RendererContext::GetAPI();
    if (currentAPI == GraphicsAPI::DirectX11)
    {
#ifdef TE_SUPPORT_DIRECTX11
        DirectX11UnbindTexture(0);
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGL)
    {
#ifdef TE_SUPPORT_OPENGL
        OpenGLUnbindTexture(0);
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGLES)
    {
#ifdef TE_SUPPORT_OPENGLES
        OpenGLESUnbindTexture(0);
#endif
    }
    else if (currentAPI == GraphicsAPI::Vulkan)
    {
#ifdef TE_SUPPORT_VULKAN
        VulkanUnbindTexture(0);
#endif
    }
}

void Texture::OnContentBrowserCreate(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewTexture";
    TEString finalPath = path / (baseName + ".tetexture");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".tetexture");
    }

    TEString texName = finalPath.GetStem();
    TEString pngPath = path / (texName + ".png");

    uint32_t whitePixel = 0xFFFFFFFF;
    if (!AssetManager::ExportImagePNG(pngPath, 1, 1, 4, &whitePixel))
    {
        TE_CORE_ERROR("Failed to write blank PNG for Texture at {0}", pngPath.c_str());
    }

    auto newTexture = CreateRef<Texture>(pngPath);
    newTexture->m_Name = texName;
    TextureSerializer serializer(newTexture);
    if (serializer.Serialize(finalPath))
    {
        TE_CORE_INFO("Created New Texture at {0}", finalPath.c_str());
    }
    else
    {
        TE_CORE_ERROR("Failed to serialize and create Texture metadata at {0}", finalPath.c_str());
    }
}

bool Texture::ImportFromSource(const TEString &sourceFilePath, const AssetImportConfig &config,
                              const TEString &destinationAssetPath)
{
    SetName(destinationAssetPath.GetStem());
    SetFilePath(sourceFilePath.GetFilename());
    SetFilterMode((config.TextureFilterMode == 1) ? TextureFilterMode::Nearest : TextureFilterMode::Linear);

    TextureWrapMode wrap = TextureWrapMode::Repeat;
    if (config.TextureWrapMode == 1)
        wrap = TextureWrapMode::ClampToEdge;
    else if (config.TextureWrapMode == 2)
        wrap = TextureWrapMode::MirroredRepeat;
    SetWrapMode(wrap);

    SetGenerateMipmaps(config.GenerateMipmaps);
    SetPremultipliedAlpha(config.PremultipliedAlpha);

    auto self = TERef<Texture>(this, [](Texture *) {});
    TextureSerializer serializer(self);
    return serializer.Serialize(destinationAssetPath);
}
