#pragma once

#include "PreRequisites.h"
#include "TEViewportContext.hpp"
#include "EngineTypes/TEMap.hpp"

class TE_API TENestedViewportManager
{
public:
    static TENestedViewportManager &Get()
    {
        static TENestedViewportManager s_Instance;
        return s_Instance;
    }

    TERef<TEViewportContext> CreateViewport(const TEString &id, uint32_t width, uint32_t height)
    {
        auto ctx = CreateRef<TEViewportContext>(id, width, height);
        m_Viewports[id] = ctx;
        return ctx;
    }

    TERef<TEViewportContext> GetViewport(const TEString &id)
    {
        if (m_Viewports.Contains(id))
            return m_Viewports[id];
        return nullptr;
    }

    void DestroyViewport(const TEString &id)
    {
        m_Viewports.Remove(id);
    }

    TEMap<TEString, TERef<TEViewportContext>> &GetAllViewports()
    {
        return m_Viewports;
    }

    const TEMap<TEString, TERef<TEViewportContext>> &GetAllViewports() const
    {
        return m_Viewports;
    }

private:
    TEMap<TEString, TERef<TEViewportContext>> m_Viewports;
};
