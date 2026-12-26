#pragma once

#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"

// Pure-data SaveGame asset stored in AssetWorld ECS chunks or transient runtime slots.
TE_STRUCT()
struct TE_API SaveGame
{
    GENERATED_BODY(SaveGame)

    TE_PROPERTY(DisplayName = "Version")
    uint32 Version = 1;
    TE_PROPERTY(DisplayName = "Slot Name")
    TEString SlotName = "Slot0";
    TE_PROPERTY(DisplayName = "Timestamp")
    uint64 Timestamp = 0;
    TE_PROPERTY(DisplayName = "Playtime Seconds")
    float32 PlaytimeSeconds = 0.0f;
    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewSaveGame";

    TEString SerializedWorldState;
    TEString SourceText = "// TimeEngine SaveGame Script\n"
                          "class GameSaveData\n\n"
                          "    on_save() {\n"
                          "        SaveGame.CaptureWorldState()\n"
                          "        TE_CORE_INFO(\"Saved game state.\")\n"
                          "    }\n\n"
                          "    on_load() {\n"
                          "        SaveGame.RestoreWorldState()\n"
                          "        TE_CORE_INFO(\"Loaded game state.\")\n"
                          "    }\n";

    TEMap<TEString, int64> IntData;
    TEMap<TEString, float64> FloatData;
    TEMap<TEString, TEString> StringData;
    TEMap<TEString, bool> BoolData;

    SaveGame();
    explicit SaveGame(const TEString &name);

    // Fast Key-Value Data Stores
    void SetInt(const TEString &key, int64 value) { IntData[key] = value; }
    int64 GetInt(const TEString &key, int64 defaultValue = 0) const
    {
        const int64 *val = IntData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasInt(const TEString &key) const { return IntData.Contains(key); }
    void RemoveInt(const TEString &key) { IntData.Remove(key); }

    void SetFloat(const TEString &key, float64 value) { FloatData[key] = value; }
    float64 GetFloat(const TEString &key, float64 defaultValue = 0.0) const
    {
        const float64 *val = FloatData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasFloat(const TEString &key) const { return FloatData.Contains(key); }
    void RemoveFloat(const TEString &key) { FloatData.Remove(key); }

    void SetString(const TEString &key, const TEString &value) { StringData[key] = value; }
    TEString GetString(const TEString &key, const TEString &defaultValue = "") const
    {
        const TEString *val = StringData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasString(const TEString &key) const { return StringData.Contains(key); }
    void RemoveString(const TEString &key) { StringData.Remove(key); }

    void SetBool(const TEString &key, bool value) { BoolData[key] = value; }
    bool GetBool(const TEString &key, bool defaultValue = false) const
    {
        const bool *val = BoolData.Find(key);
        return val ? *val : defaultValue;
    }
    bool HasBool(const TEString &key) const { return BoolData.Contains(key); }
    void RemoveBool(const TEString &key) { BoolData.Remove(key); }

    // Serialized ECS Scene Snapshot payload
    void SetSerializedWorldState(const TEString &worldState) { SerializedWorldState = worldState; }
    const TEString &GetSerializedWorldState() const { return SerializedWorldState; }

    // Embedded TScript logic for save/load hooks
    const TEString &GetSourceText() const { return SourceText; }
    void SetSourceText(const TEString &sourceText) { SourceText = sourceText; }

    const TEMap<TEString, int64> &GetAllInts() const { return IntData; }
    TEMap<TEString, int64> &GetAllInts() { return IntData; }

    const TEMap<TEString, float64> &GetAllFloats() const { return FloatData; }
    TEMap<TEString, float64> &GetAllFloats() { return FloatData; }

    const TEMap<TEString, TEString> &GetAllStrings() const { return StringData; }
    TEMap<TEString, TEString> &GetAllStrings() { return StringData; }

    const TEMap<TEString, bool> &GetAllBools() const { return BoolData; }
    TEMap<TEString, bool> &GetAllBools() { return BoolData; }

    void Clear()
    {
        IntData.Clear();
        FloatData.Clear();
        StringData.Clear();
        BoolData.Clear();
        SerializedWorldState = "";
        PlaytimeSeconds = 0.0f;
        Timestamp = 0;
    }

    bool LoadFromFile(const TEString &path) { return LoadFromFile(*this, path); }
    bool SaveToFile(const TEString &path) { return SaveToFile(*this, path); }

    static bool LoadFromFile(SaveGame &outAsset, const TEString &path);
    static bool SaveToFile(SaveGame &asset, const TEString &path);
    static bool SaveToFile(const SaveGame &asset, const TEString &path);
};
