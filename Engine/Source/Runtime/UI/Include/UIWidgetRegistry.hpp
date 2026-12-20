#pragma once

#include "PreRequisites.h"
#include "UIWidget.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEFunction.hpp"

struct TE_API UIWidgetTypeInfo
{
    TEString TypeName;
    TEString DisplayName;
    TEString Category; // Common, Layout, Input, Display, Advanced
    TEFunction<TERef<UIWidget>(const TEString &id)> Factory;
};

/**
 * Self-registering UI widget catalog powering both the UE5-style Palette
 * ("+ Add Widget") and UIAsset::InstantiateWidgetTree() with zero hardcoded switches.
 */
class TE_API UIWidgetRegistry
{
public:
    static UIWidgetRegistry &Get()
    {
        static UIWidgetRegistry s_Instance;
        return s_Instance;
    }

    void Register(const TEString &typeName, const TEString &displayName, const TEString &category,
                  TEFunction<TERef<UIWidget>(const TEString &)> factory)
    {
        if (typeName.IsEmpty() || !factory)
            return;
        for (size_t i = 0; i < m_Entries.Num(); ++i)
        {
            if (m_Entries[i].TypeName == typeName)
            {
                m_Entries[i] = {typeName, displayName, category, TEMove(factory)};
                m_NameToIndex[typeName] = i;
                return;
            }
        }
        size_t idx = m_Entries.Num();
        m_Entries.Add({typeName, displayName, category, TEMove(factory)});
        m_NameToIndex[typeName] = idx;
    }

    TERef<UIWidget> Create(const TEString &typeName, const TEString &id = "") const
    {
        if (const size_t *idx = m_NameToIndex.Find(typeName))
        {
            if (*idx < m_Entries.Num() && m_Entries[*idx].Factory)
                return m_Entries[*idx].Factory(id.IsEmpty() ? typeName : id);
        }
        return nullptr;
    }

    const TEArray<UIWidgetTypeInfo> &GetAll() const { return m_Entries; }

    TEArray<TEString> GetCategories() const
    {
        static const char *kOrder[] = {"Common", "Layout", "Input", "Display", "Advanced"};
        TEArray<TEString> result;
        for (const char *cat : kOrder)
        {
            for (size_t i = 0; i < m_Entries.Num(); ++i)
            {
                if (m_Entries[i].Category == cat)
                {
                    result.Add(cat);
                    break;
                }
            }
        }
        for (size_t i = 0; i < m_Entries.Num(); ++i)
        {
            bool exists = false;
            for (size_t j = 0; j < result.Num(); ++j)
            {
                if (result[j] == m_Entries[i].Category)
                {
                    exists = true;
                    break;
                }
            }
            if (!exists)
                result.Add(m_Entries[i].Category);
        }
        return result;
    }

private:
    UIWidgetRegistry() = default;
    TEArray<UIWidgetTypeInfo> m_Entries;
    TEMap<TEString, size_t> m_NameToIndex;
};

#define TE_REGISTER_UI_WIDGET(Type, DisplayName, Category)                                                             \
    inline static bool s_##Type##_WidgetReg = []() {                                                                   \
        UIWidgetRegistry::Get().Register(#Type, DisplayName, Category, [](const TEString &id) -> TERef<UIWidget> {     \
            return CreateRef<Type>(id);                                                                                \
        });                                                                                                            \
        return true;                                                                                                   \
    }();
