#include "PreRequisites.h"
#include "Texture.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "RendererContext.hpp"
#include "TextureSerializer.hpp"
#include "Time/Instrumentor.hpp"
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

static const void *ApplyPremultipliedAlphaIfNeeded(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                                                   bool premultiply, TEArray<uint8> &outBuffer)
{
    if (!premultiply || !data || channels != 4 || width == 0 || height == 0)
        return data;

    const auto *src = StaticCast<const uint8 *>(data);
    size_t pixelCount = StaticCast<size_t>(width) * StaticCast<size_t>(height);
    outBuffer.Resize(pixelCount * 4);
    for (size_t i = 0; i < pixelCount; ++i)
    {
        size_t idx = i * 4;
        uint32 a = src[idx + 3];
        outBuffer[idx + 0] = StaticCast<uint8>((src[idx + 0] * a + 127u) / 255u);
        outBuffer[idx + 1] = StaticCast<uint8>((src[idx + 1] * a + 127u) / 255u);
        outBuffer[idx + 2] = StaticCast<uint8>((src[idx + 2] * a + 127u) / 255u);
        outBuffer[idx + 3] = StaticCast<uint8>(a);
    }
    return outBuffer.Data();
}

bool Texture::LoadFromFile(const TEString &path)
{
    TEString ext = path.GetExtension();
    if (ext.Equals(".teasset", ESearchCase::IgnoreCase))
    {
        auto self = TERef<Texture>(this, [](Texture *) {});
        TextureSerializer serializer(self);
        return serializer.Deserialize(path);
    }
    else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga")
    {
        m_FilePath = path;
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
    m_Name = path.GetStem();

    if (path.GetExtension().Equals(".teasset", ESearchCase::IgnoreCase))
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

static int64 CalcTextureByteSize(uint32 width, uint32 height, uint32 channels)
{
    return TECast<int64>(width) * TECast<int64>(height) * TECast<int64>(channels);
}

bool Texture::CreateFromMemory(uint32_t width, uint32_t height, uint32_t channels, const void *data)
{
    if (m_RendererID != 0 || m_NativeSRV != nullptr || m_NativeTexture != nullptr)
    {
        const int64 prevBytes = CalcTextureByteSize(m_Width, m_Height, m_Channels);
        if (prevBytes > 0)
            TE_PROFILE_MEMORY("RHI::Textures", -prevBytes);
    }

    m_Width = width;
    m_Height = height;
    m_Channels = channels;

    TEArray<uint8> premultBuffer;
    const void *uploadData =
        ApplyPremultipliedAlphaIfNeeded(width, height, channels, data, m_PremultipliedAlpha, premultBuffer);

    m_HasMipmapsAllocated = m_GenerateMipmaps;
    GraphicsAPI currentAPI = RendererContext::GetAPI();
    if (currentAPI == GraphicsAPI::DirectX11)
    {
#ifdef TE_SUPPORT_DIRECTX11
        DirectX11CreateTexture2D(width, height, channels, uploadData, m_GenerateMipmaps, StaticCast<int>(m_FilterMode),
                                 StaticCast<int>(m_WrapMode), &m_NativeTexture, &m_NativeSRV, &m_NativeSampler);
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGL)
    {
#ifdef TE_SUPPORT_OPENGL
        m_RendererID = OpenGLCreateTexture2D(width, height, channels, uploadData, m_GenerateMipmaps, (int)m_FilterMode,
                                             (int)m_WrapMode, "InMemoryTexture");
#endif
    }
    else if (currentAPI == GraphicsAPI::OpenGLES)
    {
#ifdef TE_SUPPORT_OPENGLES
        m_RendererID = OpenGLESCreateTexture2D(width, height, channels, uploadData, m_GenerateMipmaps,
                                               (int)m_FilterMode, (int)m_WrapMode, "InMemoryTexture");
#endif
    }
    else if (currentAPI == GraphicsAPI::Vulkan)
    {
#ifdef TE_SUPPORT_VULKAN
        VulkanCreateTexture2D(width, height, channels, uploadData, m_GenerateMipmaps, StaticCast<int>(m_FilterMode),
                              StaticCast<int>(m_WrapMode), &m_NativeTexture, &m_NativeSRV, &m_NativeSampler);
#endif
    }
    else if (currentAPI == GraphicsAPI::Metal)
    {
#ifdef TE_SUPPORT_METAL
        m_NativeTexture = MetalCreateTexture2D(width, height, channels, uploadData, m_GenerateMipmaps);
#endif
    }

    UpdateGPUParameters();
    if (m_RendererID != 0 || m_NativeSRV != nullptr || m_NativeTexture != nullptr)
    {
        const int64 bytes = CalcTextureByteSize(m_Width, m_Height, m_Channels);
        if (bytes > 0)
            TE_PROFILE_MEMORY("RHI::Textures", bytes);
    }
    return true;
}

bool Texture::LoadImageSource(const TEString &path)
{
    TE_PROFILE_CATEGORY("Asset", "Texture::LoadImageSource");
    if (path.empty())
        return false;

    const bool hadGpuAlloc = (m_RendererID != 0 || m_NativeSRV != nullptr || m_NativeTexture != nullptr);
    const int64 prevBytes = hadGpuAlloc ? CalcTextureByteSize(m_Width, m_Height, m_Channels) : 0;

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
    if ((m_NativeTexture || m_NativeSampler) && RendererContext::GetAPI() == GraphicsAPI::Metal)
    {
        if (m_NativeTexture)
        {
            MetalDestroyTexture(m_NativeTexture);
            m_NativeTexture = nullptr;
        }
        if (m_NativeSampler)
        {
            MetalDestroySampler(m_NativeSampler);
            m_NativeSampler = nullptr;
        }
    }
#endif

    if (prevBytes > 0)
        TE_PROFILE_MEMORY("RHI::Textures", -prevBytes);

    m_FilePath = path;

    ImageData img = AssetManager::ImportImage(path, 4);
    if (img.IsValid())
    {
        m_Width = img.Width;
        m_Height = img.Height;
        m_Channels = img.Channels;

        TEArray<uint8> premultBuffer;
        const void *uploadData = ApplyPremultipliedAlphaIfNeeded(img.Width, img.Height, img.Channels, img.Data(),
                                                                 m_PremultipliedAlpha, premultBuffer);

        m_HasMipmapsAllocated = m_GenerateMipmaps;
        GraphicsAPI currentAPI = RendererContext::GetAPI();

        if (currentAPI == GraphicsAPI::DirectX11)
        {
#ifdef TE_SUPPORT_DIRECTX11
            DirectX11CreateTexture2D(img.Width, img.Height, img.Channels, uploadData, m_GenerateMipmaps,
                                     StaticCast<int>(m_FilterMode), StaticCast<int>(m_WrapMode), &m_NativeTexture,
                                     &m_NativeSRV, &m_NativeSampler);
#endif
        }
        else if (currentAPI == GraphicsAPI::OpenGL)
        {
#ifdef TE_SUPPORT_OPENGL
            m_RendererID = OpenGLCreateTexture2D(img.Width, img.Height, img.Channels, uploadData, m_GenerateMipmaps,
                                                 (int)m_FilterMode, (int)m_WrapMode, path.c_str());
#endif
        }
        else if (currentAPI == GraphicsAPI::OpenGLES)
        {
#ifdef TE_SUPPORT_OPENGLES
            m_RendererID = OpenGLESCreateTexture2D(img.Width, img.Height, img.Channels, uploadData, m_GenerateMipmaps,
                                                   (int)m_FilterMode, (int)m_WrapMode, path.c_str());
#endif
        }
        else if (currentAPI == GraphicsAPI::Vulkan)
        {
#ifdef TE_SUPPORT_VULKAN
            VulkanCreateTexture2D(img.Width, img.Height, img.Channels, uploadData, m_GenerateMipmaps,
                                  StaticCast<int>(m_FilterMode), StaticCast<int>(m_WrapMode), &m_NativeTexture,
                                  &m_NativeSRV, &m_NativeSampler);
#endif
        }
        else if (currentAPI == GraphicsAPI::Metal)
        {
#ifdef TE_SUPPORT_METAL
            m_NativeTexture = MetalCreateTexture2D(img.Width, img.Height, img.Channels, uploadData, m_GenerateMipmaps);
#endif
        }

        UpdateGPUParameters();
        if (m_RendererID != 0 || m_NativeSRV != nullptr || m_NativeTexture != nullptr)
        {
            const int64 bytes = CalcTextureByteSize(m_Width, m_Height, m_Channels);
            if (bytes > 0)
                TE_PROFILE_MEMORY("RHI::Textures", bytes);
        }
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
    bool changed = (m_GenerateMipmaps != generate);
    m_GenerateMipmaps = generate;
    if (changed && generate && !m_HasMipmapsAllocated && !m_FilePath.empty() &&
        (m_NativeSRV != nullptr || m_NativeTexture != nullptr))
    {
        LoadImageSource(m_FilePath);
        return;
    }
    UpdateGPUParameters();
}

void Texture::SetPremultipliedAlpha(bool enable)
{
    bool changed = (m_PremultipliedAlpha != enable);
    m_PremultipliedAlpha = enable;
    if (changed && !m_FilePath.empty() && (m_RendererID != 0 || m_NativeSRV != nullptr || m_NativeTexture != nullptr))
    {
        LoadImageSource(m_FilePath);
    }
}

void Texture::UpdateGPUParameters()
{
    if (m_RendererID == 0 && m_NativeSRV == nullptr && m_NativeTexture == nullptr)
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
    else if (currentAPI == GraphicsAPI::DirectX11)
    {
#ifdef TE_SUPPORT_DIRECTX11
        DirectX11UpdateTextureParameters(m_NativeTexture, m_NativeSRV, &m_NativeSampler, StaticCast<int>(m_FilterMode),
                                         StaticCast<int>(m_WrapMode), m_GenerateMipmaps);
#endif
    }
    else if (currentAPI == GraphicsAPI::Vulkan)
    {
#ifdef TE_SUPPORT_VULKAN
        VulkanUpdateTextureParameters(&m_NativeSampler, StaticCast<int>(m_FilterMode), StaticCast<int>(m_WrapMode),
                                      m_GenerateMipmaps);
#endif
    }
    else if (currentAPI == GraphicsAPI::Metal)
    {
#ifdef TE_SUPPORT_METAL
        MetalUpdateTextureParameters(m_NativeTexture, &m_NativeSampler, StaticCast<int>(m_FilterMode),
                                     StaticCast<int>(m_WrapMode), m_GenerateMipmaps);
#endif
    }
}

Texture::~Texture()
{
    if (m_RendererID != 0 || m_NativeSRV != nullptr || m_NativeTexture != nullptr)
    {
        const int64 bytes = CalcTextureByteSize(m_Width, m_Height, m_Channels);
        if (bytes > 0)
            TE_PROFILE_MEMORY("RHI::Textures", -bytes);
    }
#ifdef TE_SUPPORT_DIRECTX11
    if ((m_NativeSRV || m_NativeTexture) && RendererContext::GetAPI() == GraphicsAPI::DirectX11)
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
    if ((m_NativeTexture || m_NativeSampler) && RendererContext::GetAPI() == GraphicsAPI::Metal)
    {
        if (m_NativeTexture)
        {
            MetalDestroyTexture(m_NativeTexture);
            m_NativeTexture = nullptr;
        }
        if (m_NativeSampler)
        {
            MetalDestroySampler(m_NativeSampler);
            m_NativeSampler = nullptr;
        }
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

void Texture::CreateDefaultOnDisk(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewTexture";
    TEString finalPath = path / (baseName + ".teasset");
    int32 counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");
    }

    TEString texName = finalPath.GetStem();
    TEString pngPath = path / (texName + ".png");

    uint32 whitePixel = 0xFFFFFFFF;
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

bool Texture::Reimport(const TEString &assetPath)
{
    auto self = TERef<Texture>(this, [](Texture *) {});
    TextureSerializer serializer(self);
    return serializer.Deserialize(assetPath);
}

static AssetTypeDescriptor MakeTextureAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "Texture2D";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<Texture>>();
    desc.SupportedImportExts = {".png", ".jpg", ".jpeg", ".bmp", ".tga"};
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/2D/TextureIcon.png";
    desc.DefaultHoverDescription = "TimeEngine 2D GPU Texture Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto tex = CreateRef<Texture>();
        if (!tex->LoadFromFile(path))
            return false;
        w.SetPayloadRef<Texture>(h, tex);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto tex = w.GetPayloadRef<Texture>(h);
        if (!tex)
            return false;
        TextureSerializer serializer(tex);
        return serializer.Serialize(path);
    };
    desc.ImportFn = [](AssetWorld &, const TEString &srcPath, const AssetImportConfig &config,
                       const TEString &dstPath) -> bool
    {
        Texture tex;
        return tex.ImportFromSource(srcPath, config, dstPath);
    };
    desc.ReimportFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto tex = w.GetPayloadRef<Texture>(h);
        if (!tex)
        {
            tex = CreateRef<Texture>();
            w.SetPayloadRef<Texture>(h, tex);
        }
        return tex->Reimport(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle, AssetHandle dst) -> bool
    {
        w.SetPayloadRef<Texture>(dst, CreateRef<Texture>());
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto tex = CreateRef<Texture>();
        tex->SetName(name.IsEmpty() ? "NewTexture" : name);
        w.SetPayloadRef<Texture>(h, tex);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    { Texture::CreateDefaultOnDisk(path); };
    return desc;
}

TE_REGISTER_ASSET_TYPE(Texture2D, MakeTextureAssetDescriptor())
