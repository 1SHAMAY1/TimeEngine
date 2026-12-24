#pragma once

#include "PreRequisites.h"
#include "Asset.hpp"
#include "EngineTypes/TEString.hpp"

class TTSAsset : public Asset
{
public:
    TTSAsset() = default;
    TTSAsset(const TEString &name) : m_Name(name) {}
    virtual ~TTSAsset() override = default;

    // Asset Interface
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    virtual const TEString &GetType() const override { return s_AssetType; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }
    virtual TEString GetDefaultIconPath() const override { return "Resources/Editor/Icons/Assets/Core/FileIcon.png"; }
    virtual TERef<Asset> Clone() const override { return CreateRef<TTSAsset>(*this); }

    // Serialization (.teasset Key: Value format)
    TEString SerializeToText() const;
    virtual bool SaveToFile(const TEString &path) override;
    virtual bool LoadFromFile(const TEString &path) override;

    // Data accessors
    TEString Text = "<color=gold>Hello!</color> <pause time=\"300ms\"/> Welcome to TimeEngine speech synthesis.";
    float Volume = 1.0f;
    float Pitch = 1.0f;
    float Rate = 1.0f;
    bool EnableAcoustics = true;

private:
    inline static const TEString s_AssetType = "TTSAsset";
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewTTSAsset";
    TEString m_Description = "Text-to-Audio Speech Synthesis Asset";
};
