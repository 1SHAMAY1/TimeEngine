#pragma once

#include "Asset.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS()
class TE_API AudioBusAsset : public Asset
{
public:
    GENERATED_BODY(AudioBusAsset)

    AudioBusAsset() = default;
    virtual ~AudioBusAsset() override = default;

    virtual AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "AudioBus";
        return s_Type;
    }

    virtual const TEString &GetName() const override { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc =
            "AudioBus Asset: Defines mix routing, volume/pitch attenuation, mute/solo, and ducking.";
        return s_Desc;
    }

    virtual TEString GetDefaultExtension() const override { return ".teaudiobus"; }

    virtual TERef<Asset> Clone() const override
    {
        auto clone = CreateRef<AudioBusAsset>();
        clone->m_Name = m_Name;
        clone->BusName = BusName;
        clone->ParentBusName = ParentBusName;
        clone->ParentBusPath = ParentBusPath;
        clone->Volume = Volume;
        clone->Pitch = Pitch;
        clone->bMuted = bMuted;
        clone->bSolo = bSolo;
        clone->MaxConcurrentVoices = MaxConcurrentVoices;
        clone->DuckingTargetBus = DuckingTargetBus;
        clone->DuckingAmount = DuckingAmount;
        return clone;
    }

    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    TEString BusName = "SFX";
    TEString ParentBusName = "Master";
    TEString ParentBusPath = "";
    float Volume = 1.0f;
    float Pitch = 1.0f;
    bool bMuted = false;
    bool bSolo = false;
    int MaxConcurrentVoices = 0;
    TEString DuckingTargetBus = "";
    float DuckingAmount = 0.0f;

private:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewAudioBus";
};
