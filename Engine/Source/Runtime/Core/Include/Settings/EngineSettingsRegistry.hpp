#pragma once

#include "PreRequisites.h"
#include "Settings/EngineSettings.hpp"
#include "GameplayUtils.hpp"

// ====================================================================================
// EngineSettingsRegistry (Master Registry for all Developer & Engine Settings classes)
// ====================================================================================
class TE_API EngineSettingsRegistry
{
public:
    static EngineSettingsRegistry &Get()
    {
        static EngineSettingsRegistry instance;
        return instance;
    }

    template <typename T> void RegisterSettingsClass()
    {
        size_t typeIdx = typeid(T).hash_code();
        if (m_SettingsInstances.Find(typeIdx) == nullptr)
        {
            TERef<EngineSettings> inst = CreateRef<T>();
            inst->OnInitialized();
            m_SettingsInstances[typeIdx] = inst;

            TEString cat = inst->GetCategoryName();
            if (!m_Categories.Contains(cat))
            {
                m_Categories.Add(cat);
            }
        }
    }

    template <typename T> static TERef<T> GetSettings()
    {
        size_t typeIdx = typeid(T).hash_code();
        auto *found = Get().m_SettingsInstances.Find(typeIdx);
        if (found && *found)
        {
            return StaticCastRef<T>(*found);
        }
        return nullptr;
    }

    template <typename T> static T &GetMutable()
    {
        auto ptr = GetSettings<T>();
        if (!ptr)
        {
            Get().RegisterSettingsClass<T>();
            ptr = GetSettings<T>();
        }
        return *ptr;
    }

    const TEArray<TEString> &GetCategories() const { return m_Categories; }
    const TEMap<size_t, TERef<EngineSettings>> &GetAllSettings() const { return m_SettingsInstances; }

    TEArray<TERef<EngineSettings>> GetSettingsByCategory(const TEString &category) const
    {
        TEArray<TERef<EngineSettings>> result;
        for (const auto &[typeHash, settings] : m_SettingsInstances)
        {
            if (settings && settings->GetCategoryName() == category)
            {
                result.Add(settings);
            }
        }
        return result;
    }

    TERef<EngineSettings> GetSettingsBySection(const TEString &category, const TEString &section) const
    {
        for (const auto &[typeHash, settings] : m_SettingsInstances)
        {
            if (settings && settings->GetCategoryName() == category && settings->GetSectionName() == section)
            {
                return settings;
            }
        }
        return nullptr;
    }

    void SaveAll(const TEString &configDir)
    {
        for (const auto &[typeHash, settings] : m_SettingsInstances)
        {
            if (settings)
            {
                settings->Save(configDir);
            }
        }
    }

    void LoadAll(const TEString &configDir)
    {
        for (const auto &[typeHash, settings] : m_SettingsInstances)
        {
            if (settings)
            {
                settings->Load(configDir);
            }
        }
    }

    void Clear()
    {
        m_SettingsInstances.Clear();
        m_Categories.Clear();
    }

    static void ClearAll() { Get().Clear(); }

private:
    EngineSettingsRegistry() = default;
    ~EngineSettingsRegistry() = default;

    TEMap<size_t, TERef<EngineSettings>> m_SettingsInstances;
    TEArray<TEString> m_Categories;
};

template <typename T> struct TESettingsClassAutoRegistrar
{
    TESettingsClassAutoRegistrar() { EngineSettingsRegistry::Get().RegisterSettingsClass<T>(); }
};

// ====================================================================================
// TE_REGISTER_SETTINGS Macro
// Automatically registers any derived EngineSettings subclass at static initialization.
// ====================================================================================
#define TE_REGISTER_SETTINGS(SettingsClass)                                                                            \
    static TESettingsClassAutoRegistrar<SettingsClass> _reg_settings_class_##SettingsClass;
