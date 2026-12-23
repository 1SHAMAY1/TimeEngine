#pragma once

#include "SoundSynthTypes.hpp"

    class SoundParamContainer
    {
    public:
        void Clear();

        void SetFloat(const TEString &name, float32 value);
        float32 GetFloat(const TEString &name, float32 defaultValue = 0.0f) const;

        void SetInt(const TEString &name, int32 value);
        int32 GetInt(const TEString &name, int32 defaultValue = 0) const;

        void SetBool(const TEString &name, bool value);
        bool GetBool(const TEString &name, bool defaultValue = false) const;

        void SetString(const TEString &name, const TEString &value);
        TEString GetString(const TEString &name, const TEString &defaultValue = "") const;

        void RegisterTrigger(const TEString &name);
        void FireTrigger(const TEString &name);
        bool ConsumeTrigger(const TEString &name);
        uint32 GetTriggerCount(const TEString &name) const;

        void AddBinding(const SoundParamBinding &binding);
        float32 EvaluateBinding(const SoundParamBinding &binding) const;

        const TEArray<SoundParamEntry> &GetEntries() const { return m_Entries; }
        TEArray<SoundParamEntry> &GetEntries() { return m_Entries; }
        const TEArray<SoundParamBinding> &GetBindings() const { return m_Bindings; }
        TEArray<SoundParamBinding> &GetBindings() { return m_Bindings; }

    private:
        SoundParamEntry &FindOrCreate(const TEString &name, ESoundParamType type);
        const SoundParamEntry *Find(const TEString &name) const;

        TEArray<SoundParamEntry> m_Entries;
        TEMap<TEString, uint32> m_IndexMap;
        TEArray<SoundParamBinding> m_Bindings;
    };

    class SoundParamCollection
    {
    public:
        TEString Name = "UntitledSoundParams";
        SoundParamContainer Params;

        bool SaveToFile(const TEString &filePath) const;
        bool LoadFromFile(const TEString &filePath);
    };

    class SoundParamLibrary
    {
    public:
        static SoundParamLibrary &Get();

        SoundParamCollection &GetOrCreateCollection(const TEString &name);
        SoundParamCollection *FindCollection(const TEString &name);
        bool LoadCollectionFromFile(const TEString &filePath);

        void SetGlobalFloat(const TEString &collectionName, const TEString &paramName, float32 value);
        float32 GetGlobalFloat(const TEString &collectionName, const TEString &paramName, float32 defaultValue = 0.0f);
        void FireGlobalTrigger(const TEString &collectionName, const TEString &triggerName);

    private:
        TEMap<TEString, SoundParamCollection> m_Collections;
    };
