#pragma once
#include "AssetWorld.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetSystems.hpp"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"
#include "Project/Project.hpp"
#include "Utils/TEFileSystem.hpp"

enum class DDSCompressionFormat
{
    Unknown = 0,
    BC1_DXT1,
    BC2_DXT3,
    BC3_DXT5,
    BC4_UNORM,
    BC5_UNORM,
    BC7_UNORM,
    RGBA8_UNORM
};

struct TE_API DDSHeaderInfo
{
    bool IsValid = false;
    uint32_t Width = 0;
    uint32_t Height = 0;
    uint32_t MipMapCount = 0;
    DDSCompressionFormat Format = DDSCompressionFormat::Unknown;
    size_t DataOffset = 0;
    size_t LinearSize = 0;
};

struct TE_API ImageData
{
    TEArray<uint8_t> Pixels;
    int Width = 0;
    int Height = 0;
    int Channels = 0;

    bool IsValid() const { return !Pixels.IsEmpty() && Width > 0 && Height > 0; }
    void *Data() { return Pixels.GetData(); }
    const void *Data() const { return Pixels.GetData(); }
    const void *GetData() const { return Pixels.GetData(); }
};

struct AssetImportConfig
{
    TEString SourceFilePath;
    TEString TargetDirectory;
    TEString TargetAssetName;
    TEString TargetExtension;
    TEString AssetType;

    // Texture Specific Options
    int TextureFilterMode = 0; // 0: Linear, 1: Nearest
    int TextureWrapMode = 0;   // 0: Repeat, 1: ClampToEdge, 2: MirroredRepeat
    bool GenerateMipmaps = false;
    bool PremultipliedAlpha = false;

    // Font Specific Options
    float FontSize = 32.0f;
    uint32_t AtlasWidth = 1024;
    uint32_t AtlasHeight = 1024;

    // Table Options
    bool IsDataTable = true;

    // Decentralized key/value import options owned by each asset/plugin descriptor
    TEMap<TEString, TEString> CustomSettings;
};

class TE_API AssetManager
{
public:
    static void Init();
    static void Shutdown();

    template <typename T> static TERef<T> GetAsset(AssetHandle handle)
    {
        return AssetWorld::Get().GetPayloadRef<T>(handle);
    }

    template <typename T> static T *GetAssetData(AssetHandle handle)
    {
        return AssetWorld::Get().GetData<T>(handle);
    }

    template <typename T>
    static void AddAssetPayload(AssetHandle handle, const TERef<T> &payload, const TEString &typeName,
                                const TEString &name = "", const TEString &path = "")
    {
        if (handle == NullAssetHandle || !payload)
            return;
        AssetTypeID typeID = AssetTypeRegistry::ComputeTypeID(typeName);
        AssetWorld::Get().CreateAssetEntity(handle, typeID, typeName, name, path);
        AssetWorld::Get().SetPayloadRef<T>(handle, payload);
        if (auto *meta = AssetWorld::Get().GetMeta(handle))
        {
            meta->LoadState = EAssetLoadState::Loaded;
        }
    }

    static AssetHandle LoadAsset(const TEString &path);
    static AssetHandle ReloadAsset(AssetHandle handle);
    static void UnloadAsset(AssetHandle handle);
    static bool DeleteAsset(const TEString &path);

    static bool HasAsset(AssetHandle handle);
    static uint64_t GetCacheEpoch();
    static void InvalidatePathCache();

    static TEString ParseTeAssetLine1Type(const TEString &filePath);

    static TERef<class Texture> GetDefaultIcon(const TEString &type);
    static TERef<class Texture> GetIconForExtension(const TEString &extension);
    static TEVector2 GetDefaultIconSize(const TEString &type);

    // Image & Font utilities (stb encapsulation)
    static ImageData ImportImage(const TEString &filepath, int desiredChannels = 0);
    static bool ExportImagePNG(const TEString &path, int width, int height, int channels, const void *data);
    static DDSHeaderInfo ParseDDSHeader(const TEArray<uint8_t> &ddsBytes);
    static DDSHeaderInfo ParseDDSFile(const TEString &filepath);
    static bool BakeFontAtlas(const TEArray<uint8_t> &ttfData, float pixelSize, uint32_t atlasWidth,
                              uint32_t atlasHeight, float &outAscent, float &outDescent, float &outLineHeight,
                              TEMap<TEString, struct FontGlyph> &outGlyphs, TEArray<uint8_t> &outRgbaBitmap);

    // High-Level Import & Reimport Engine Operations
    static bool ImportAsset(const AssetImportConfig &config, TEString &outCreatedAssetPath);
    static bool ReimportAsset(const TEString &assetPath);
    static bool ReimportAssetWithNewSource(const TEString &assetPath, const TEString &newSourcePath);
};
