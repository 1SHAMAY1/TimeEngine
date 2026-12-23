#pragma once

#include "Asset.hpp"
#include "DataAsset.hpp"
#include "Reflection/TEReflection.hpp"

struct TE_API UserStructField
{
    TEString Name;
    TEString TypeName = "Float";
    TEContainerKind Container = TEContainerKind::Single;
    DataPropertyValue DefaultValue;
};

TE_CLASS()
class TE_API UserStructAsset : public Asset
{
public:
    GENERATED_BODY(UserStructAsset)

    UserStructAsset() = default;
    explicit UserStructAsset(const TEString &name);
    virtual ~UserStructAsset() = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }
    virtual TEString GetDefaultExtension() const override { return ".testruct"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Data/UserStructIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    bool SaveToFile(const TEString &path);
    virtual void OnContentBrowserCreate(const TEString &path) override;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }
    const TEString &GetSourcePath() const { return m_SourcePath; }

    TEArray<UserStructField> &GetFields() { return m_Fields; }
    const TEArray<UserStructField> &GetFields() const { return m_Fields; }

    void AddField(const UserStructField &field) { m_Fields.Add(field); }
    void RemoveField(size_t index);

    void RegisterInReflection() const;

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewStruct";
    TEString m_SourcePath;
    TEString m_AssetTypeName = "UserStruct";
    TEString m_Description = "User-defined reflected struct asset";
    TEArray<UserStructField> m_Fields;
};
