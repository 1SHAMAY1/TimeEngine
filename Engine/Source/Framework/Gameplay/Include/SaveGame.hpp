#pragma once

#include "PreRequisites.h"
#include "Asset.hpp"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include <cstdint>

TE_CLASS()
class TE_API SaveGame : public Asset
{
public:
    GENERATED_BODY(SaveGame)

    SaveGame();
    SaveGame(const TEString &name);
    virtual ~SaveGame() override = default;

    // Asset Overrides
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".tesave"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Gameplay/SaveGameIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path);
    virtual void OnContentBrowserCreate(const TEString &path) override;

    // Save Game Header & Metadata
    uint32_t Version = 1;
    TEString SlotName = "Slot0";
    uint64_t Timestamp = 0;
    float PlaytimeSeconds = 0.0f;

    // Fast Key-Value Data Stores
    void SetInt(const TEString &key, int64_t value) { m_IntData[key] = value; }
    int64_t GetInt(const TEString &key, int64_t defaultValue = 0) const
    {
        const int64_t *val = m_IntData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasInt(const TEString &key) const { return m_IntData.Contains(key); }
    void RemoveInt(const TEString &key) { m_IntData.Remove(key); }

    void SetFloat(const TEString &key, double value) { m_FloatData[key] = value; }
    double GetFloat(const TEString &key, double defaultValue = 0.0) const
    {
        const double *val = m_FloatData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasFloat(const TEString &key) const { return m_FloatData.Contains(key); }
    void RemoveFloat(const TEString &key) { m_FloatData.Remove(key); }

    void SetString(const TEString &key, const TEString &value) { m_StringData[key] = value; }
    TEString GetString(const TEString &key, const TEString &defaultValue = "") const
    {
        const TEString *val = m_StringData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasString(const TEString &key) const { return m_StringData.Contains(key); }
    void RemoveString(const TEString &key) { m_StringData.Remove(key); }

    void SetBool(const TEString &key, bool value) { m_BoolData[key] = value; }
    bool GetBool(const TEString &key, bool defaultValue = false) const
    {
        const bool *val = m_BoolData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasBool(const TEString &key) const { return m_BoolData.Contains(key); }
    void RemoveBool(const TEString &key) { m_BoolData.Remove(key); }

    // Serialized ECS Scene Snapshot payload
    void SetSerializedWorldState(const TEString &worldState) { m_SerializedWorldState = worldState; }
    const TEString &GetSerializedWorldState() const { return m_SerializedWorldState; }

    // Embedded TScript logic for save/load hooks
    const TEString &GetSourceText() const { return m_SourceText; }
    void SetSourceText(const TEString &sourceText) { m_SourceText = sourceText; }

    const TEMap<TEString, int64_t> &GetAllInts() const { return m_IntData; }
    TEMap<TEString, int64_t> &GetAllInts() { return m_IntData; }

    const TEMap<TEString, double> &GetAllFloats() const { return m_FloatData; }
    TEMap<TEString, double> &GetAllFloats() { return m_FloatData; }

    const TEMap<TEString, TEString> &GetAllStrings() const { return m_StringData; }
    TEMap<TEString, TEString> &GetAllStrings() { return m_StringData; }

    const TEMap<TEString, bool> &GetAllBools() const { return m_BoolData; }
    TEMap<TEString, bool> &GetAllBools() { return m_BoolData; }

    void Clear()
    {
        m_IntData.Clear();
        m_FloatData.Clear();
        m_StringData.Clear();
        m_BoolData.Clear();
        m_SerializedWorldState = "";
        PlaytimeSeconds = 0.0f;
        Timestamp = 0;
    }

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

protected:
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewSaveGame";
    TEString m_AssetTypeName = "SaveGame";
    TEString m_Description = "TimeEngine runtime game state save asset";

    TEMap<TEString, int64_t> m_IntData;
    TEMap<TEString, double> m_FloatData;
    TEMap<TEString, TEString> m_StringData;
    TEMap<TEString, bool> m_BoolData;

    TEString m_SerializedWorldState;
    TEString m_SourceText = "// TimeEngine SaveGame Script\n"
                            "class GameSaveData : SaveGame\n\n"
                            "    on_save() {\n"
                            "        SaveGame.CaptureWorldState()\n"
                            "        TE_CORE_INFO(\"Saved game state.\")\n"
                            "    }\n\n"
                            "    on_load() {\n"
                            "        SaveGame.RestoreWorldState()\n"
                            "        TE_CORE_INFO(\"Loaded game state.\")\n"
                            "    }\n";
};
