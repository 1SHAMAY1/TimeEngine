#pragma once

#include "PreRequisites.h"
#include "EngineTypes/SmartPointers.hpp"
#include "EngineTypes/TEString.hpp"

class TTSAsset
{
public:
    TTSAsset() = default;
    TTSAsset(const TEString &name) : m_Name(name) {}
    ~TTSAsset() = default;

    const TEString &GetType() const { return s_AssetType; }
    const TEString &GetName() const { return m_Name; }
    const TEString &GetHoverDescription() const { return m_Description; }
    TEString GetDefaultIconPath() const { return "Resources/Editor/Icons/Assets/Core/FileIcon.png"; }
    TERef<TTSAsset> Clone() const { return CreateRef<TTSAsset>(*this); }

    // Serialization (.teasset Key: Value format)
    TEString SerializeToText() const;
    bool SaveToFile(const TEString &path);
    bool LoadFromFile(const TEString &path);

    // Data accessors
    TEString Text = "<color=gold>Hello!</color> <pause time=\"300ms\"/> Welcome to TimeEngine speech synthesis.";
    float Volume = 1.0f;
    float Pitch = 1.0f;
    float Rate = 1.0f;
    bool EnableAcoustics = true;

private:
    inline static const TEString s_AssetType = "TTSAsset";
    TEString m_Name = "NewTTSAsset";
    TEString m_Description = "Text-to-Audio Speech Synthesis Asset";
};
