#pragma once

#include "PreRequisites.h"
#include "AssetManager.hpp"

enum class TextureFilterMode
{
    Linear = 0,
    Nearest = 1
};

enum class TextureWrapMode
{
    Repeat = 0,
    ClampToEdge = 1,
    MirroredRepeat = 2
};

// Handle-backed GPU Texture object (decoupled from OOP Asset base).
// Tracked in AssetWorld ECS chunks via AssetPayloadRef<Texture>.
TE_CLASS()
class TE_API Texture
{
public:
    GENERATED_BODY(Texture)

    static TERef<Texture> Create(uint32 width, uint32 height, const void *data = nullptr);
    Texture() = default;
    explicit Texture(const TEString &path);
    Texture(uint32 width, uint32 height, const void *data = nullptr);
    virtual ~Texture();

    bool CreateFromMemory(uint32 width, uint32 height, uint32 channels, const void *data);

    void Bind(uint32 slot = 0) const;
    void Unbind() const;

    uintptr_t GetRendererID() const
    {
        if (m_NativeSRV)
            return ReinterpretCast<uintptr_t>(m_NativeSRV);
        return StaticCast<uintptr_t>(m_RendererID);
    }
    void *GetNativeTexture() const
    {
        if (m_NativeSRV)
            return m_NativeSRV;
        return ReinterpretCast<void *>(StaticCast<uintptr_t>(m_RendererID));
    }

    uint32 GetWidth() const { return m_Width; }
    uint32 GetHeight() const { return m_Height; }
    uint32 GetChannels() const { return m_Channels; }
    const TEString &GetFilePath() const { return m_FilePath; }

    TextureFilterMode GetFilterMode() const { return m_FilterMode; }
    void SetFilterMode(TextureFilterMode mode);

    TextureWrapMode GetWrapMode() const { return m_WrapMode; }
    void SetWrapMode(TextureWrapMode mode);

    bool GetGenerateMipmaps() const { return m_GenerateMipmaps; }
    void SetGenerateMipmaps(bool generate);

    bool GetPremultipliedAlpha() const { return m_PremultipliedAlpha; }
    void SetPremultipliedAlpha(bool enable);

    bool LoadImageSource(const TEString &path);
    void UpdateGPUParameters();

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }
    void SetFilePath(const TEString &path) { m_FilePath = path; }

    bool LoadFromFile(const TEString &path);
    bool ImportFromSource(const TEString &sourceFilePath, const struct AssetImportConfig &config,
                          const TEString &destinationAssetPath);
    bool Reimport(const TEString &assetPath);

    static void CreateDefaultOnDisk(const TEString &path);

private:
    uint32 m_RendererID = 0;
    uint32 m_Width = 0;
    uint32 m_Height = 0;
    uint32 m_Channels = 0;
    TextureFilterMode m_FilterMode = TextureFilterMode::Linear;
    TextureWrapMode m_WrapMode = TextureWrapMode::Repeat;
    bool m_GenerateMipmaps = false;
    bool m_PremultipliedAlpha = false;
    bool m_HasMipmapsAllocated = false;

    TEString m_FilePath;
    TEString m_Name;
    void *m_NativeSRV = nullptr;
    void *m_NativeTexture = nullptr;
    void *m_NativeSampler = nullptr;
};

using Texture2D = Texture;
