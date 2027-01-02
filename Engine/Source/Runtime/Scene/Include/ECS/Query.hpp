#pragma once

#include "PreRequisites.h"
#include "ECS/Archetype.hpp"
#include "ECS/ComponentMask.hpp"

class EntityManager;

template <typename... Components> class ComponentQuery
{
public:
    explicit ComponentQuery(EntityManager &manager);

    template <typename... Excluded> ComponentQuery &Without()
    {
        if constexpr (sizeof...(Excluded) > 0)
        {
            ((m_ExcludedMask.Set(ComponentTypeID::Get<Excluded>())), ...);
        }
        InvalidateCache();
        return *this;
    }

    void InvalidateCache()
    {
        m_CachedArchetypes.Clear();
        m_LastScannedCount = 0;
        m_CachedVersion = 0;
    }

    template <typename Func> void ForEachChunk(Func &&func)
    {
        RefreshCache();
        TEArray<Archetype> &allArchs = GetAllArchetypes();
        for (size_t i = 0; i < m_CachedArchetypes.Num(); ++i)
        {
            Archetype &arch = allArchs[m_CachedArchetypes[i]];
            const size_t chunkCount = arch.GetChunkCount();
            for (size_t c = 0; c < chunkCount; ++c)
            {
                ArchetypeChunk &chunk = arch.GetChunk(c);
                if (chunk.Count == 0)
                    continue;
                func(static_cast<size_t>(chunk.Count), chunk.GetEntityArray(),
                     arch.template GetChunkColumnData<TERemoveConst_t<Components>>(c)...);
            }
        }
    }

    template <typename Func> void ForEach(Func &&func)
    {
        ForEachChunk(
            [&](size_t count, const EntityID *entityData, auto *...cols)
            {
                for (size_t row = 0; row < count; ++row)
                {
                    if constexpr (requires { func(entityData[row], cols[row]...); })
                    {
                        func(entityData[row], cols[row]...);
                    }
                    else if constexpr (requires { func(cols[row]...); })
                    {
                        func(cols[row]...);
                    }
                }
            });
    }

    [[nodiscard]] const ComponentMask &GetRequiredMask() const { return m_RequiredMask; }
    [[nodiscard]] const ComponentMask &GetExcludedMask() const { return m_ExcludedMask; }

private:
    void RefreshCache();
    TEArray<Archetype> &GetAllArchetypes();

    EntityManager &m_Manager;
    ComponentMask m_RequiredMask;
    ComponentMask m_ExcludedMask;
    TEArray<size_t> m_CachedArchetypes;
    size_t m_LastScannedCount = 0;
    uint64 m_CachedVersion = 0;
};
