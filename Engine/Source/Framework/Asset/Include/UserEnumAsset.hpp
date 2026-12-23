#pragma once

#include "Asset.hpp"
#include "Reflection/TEReflection.hpp"

TE_CLASS()
class TE_API UserEnumAsset : public Asset
{
public:
    GENERATED_BODY(UserEnumAsset)

    UserEnumAsset() = default;
    explicit UserEnumAsset(const TEString &name);
    virtual ~UserEnumAsset() = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }
    virtual TEString GetDefaultExtension() const override { return ".teenum"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Data/UserEnumIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    bool SaveToFile(const TEString &path);
    virtual void OnContentBrowserCreate(const TEString &path) override;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }
    const TEString &GetSourcePath() const { return m_SourcePath; }

    TEArray<TEEnumEntry> &GetEntries() { return m_Entries; }
    const TEArray<TEEnumEntry> &GetEntries() const { return m_Entries; }

    void AddEntry(const TEString &name, int64_t value, const TEString &displayName = "");
    void RemoveEntry(size_t index);

    bool IsBitmask() const { return m_IsBitmask; }
    void SetIsBitmask(bool isBitmask) { m_IsBitmask = isBitmask; }

    void RegisterInReflection() const;

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewEnum";
    TEString m_SourcePath;
    TEString m_AssetTypeName = "UserEnum";
    TEString m_Description = "User-defined reflected enum asset";
    bool m_IsBitmask = false;
    TEArray<TEEnumEntry> m_Entries;
};
