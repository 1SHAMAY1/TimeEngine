#pragma once
#include "Asset.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS()
class TE_API MarkdownAsset : public Asset
{
public:
    GENERATED_BODY(MarkdownAsset)

    MarkdownAsset();
    MarkdownAsset(const TEString &name);
    virtual ~MarkdownAsset() override = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".md"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Core/MarkdownIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    const TEString &GetContent() const { return m_Content; }
    void SetContent(const TEString &content) { m_Content = content; }

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewDocument";
    TEString m_AssetTypeName = "MarkdownAsset";
    TEString m_Description = "Markdown & Flowchart Documentation";
    TEString m_Content = "";
};
