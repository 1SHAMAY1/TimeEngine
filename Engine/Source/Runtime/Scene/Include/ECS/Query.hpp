#pragma once
#include "ECS/Archetype.hpp"
#include "ECS/ComponentMask.hpp"

class EntityManager;

template <typename... Components> class ComponentQuery
{
public:
    explicit ComponentQuery(EntityManager &manager);

    template <typename Func> void ForEach(Func &&func)
    {
        auto &archetypes = GetMatchingArchetypes();
        for (Archetype *arch : archetypes)
        {
            if (!arch || arch->EntityCount() == 0)
                continue;

            size_t count = arch->EntityCount();
            const EntityID *entityData = arch->GetEntities().GetData();

            auto invokeForArchetype = [&](auto *...cols)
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
            };

            invokeForArchetype(
                arch->GetColumn(ComponentTypeID::Get<Components>())->template GetTypedData<Components>()...);
        }
    }

private:
    EntityManager &m_Manager;
    TEBitSet<MaxComponentTypes> m_RequiredMask;

    TEArray<Archetype *> &GetMatchingArchetypes();
};
