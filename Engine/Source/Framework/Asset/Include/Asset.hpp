#pragma once
#include "KeyCodes.hpp"
#include "PreRequisites.h"
#include "ISavable.hpp"
#include "MathUtils.hpp"

using AssetHandle = uint64_t;

TE_CLASS()
class TE_API Asset : public ISavable
{
public:
    GENERATED_BODY(Asset)

    virtual ~Asset() = default;

    virtual AssetHandle GetHandle() const = 0;
    virtual void SetHandle(AssetHandle handle) {}
    virtual const TEString &GetType() const = 0;
    virtual const TEString &GetName() const = 0;
    virtual const TEString &GetHoverDescription() const = 0;

    virtual TERef<class Texture> GetIcon() const { return nullptr; }
    virtual TERef<class Texture> GetThumbnail() const { return GetIcon(); }

    // Metadata Overrides for Modular Registration
    TEString GetDefaultExtension() const { return ".teasset"; }
    virtual TEString GetDefaultIconPath() const { return "Resources/Editor/Icons/Assets/Core/FileIcon.png"; }
    virtual TEVector2 GetDefaultIconSize() const { return {64.0f, 64.0f}; }

    virtual void SetIcon(const TEString &path, const TEVector2 &size = {64.0f, 64.0f}, const TEString &extension = "")
    {
        // This now just acts as an interface helper if needed,
        // but the metadata is primarily retrieved via virtual overrides.
    }

    // Modular Factory & Loading Interface
    virtual TERef<Asset> Clone() const { return nullptr; }
    virtual bool LoadFromFile(const TEString &path) { return false; }
    virtual bool SaveToFile(const TEString &path) { return false; }

    // Modular Import Interface Overrides
    virtual TEArray<TEString> GetSupportedImportExtensions() const { return {}; }
    virtual bool CanImportExtension(const TEString &sourceExt) const
    {
        for (const auto &ext : GetSupportedImportExtensions())
        {
            if (sourceExt.Equals(ext, ESearchCase::IgnoreCase))
                return true;
        }
        return false;
    }
    virtual bool ImportFromSource(const TEString &sourceFilePath, const struct AssetImportConfig &config,
                                  const TEString &destinationAssetPath)
    {
        return false;
    }
    virtual bool Reimport(const TEString &assetPath)
    {
        (void)assetPath;
        return true;
    }

    virtual void OnContentBrowserCreate(const TEString &path) {}

    virtual const TEString &GetAssetPath() const { return m_AssetPath; }
    virtual void SetAssetPath(const TEString &path) { m_AssetPath = path; }

    // ISavable Interface Overrides
    TEString GetSavableID() const override { return !m_AssetPath.empty() ? m_AssetPath : GetName(); }
    TEString GetSavableDisplayName() const override
    {
        return (!m_AssetPath.empty() ? m_AssetPath : GetName()).GetFilename();
    }
    TEString GetSavableType() const override { return GetType(); }
    TEString GetSavablePath() const override { return m_AssetPath; }
    bool Save() override
    {
        TEString targetPath = !m_AssetPath.empty() ? m_AssetPath : GetName();
        bool success = SaveToFile(targetPath);
        if (success)
            MarkDirty(false);
        return success;
    }

protected:
    TEString m_AssetPath;
};

// ====================================================================================
// Type-Safe Asset & Class Reflection Wrappers (ECS-Friendly POD Handles)
// ====================================================================================

template <typename TClass> struct TEClassPtr
{
    AssetHandle ClassHandle = 0;
    TEString AssetPath = "";

    TEClassPtr() = default;
    TEClassPtr(const TEString &path) : AssetPath(path) {}

    bool IsValid() const { return ClassHandle != 0 || !AssetPath.empty(); }

    static TEString GetStaticExtension()
    {
        TClass sample;
        return sample.GetDefaultExtension();
    }
};

template <typename TClass> using TESubclassOf = TEClassPtr<TClass>;

template <typename TClass> using TSubclassOf = TEClassPtr<TClass>;

template <typename TAsset> struct TEAssetPtr
{
    AssetHandle Handle = 0;
    TEString Path = "";

    TEAssetPtr() = default;
    TEAssetPtr(const TEString &path) : Path(path) {}

    bool IsValid() const { return Handle != 0 || !Path.empty(); }

    static TEString GetStaticExtension()
    {
        TAsset sample;
        return sample.GetDefaultExtension();
    }
};

template <typename TAsset> using TAssetPtr = TEAssetPtr<TAsset>;
