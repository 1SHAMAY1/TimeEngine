#include "PreRequisites.h"
#include "ECS/ComponentTypeID.hpp"

ComponentTypeRegistry &ComponentTypeRegistry::Get()
{
    static ComponentTypeRegistry s_Instance;
    return s_Instance;
}

ComponentID ComponentTypeRegistry::Intern(TEStringView stableName, uint64 nameHash)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const ComponentID *existing = m_HashToID.Find(nameHash))
    {
        return *existing;
    }

    ComponentID id = m_NextID++;
    m_HashToID[nameHash] = id;
    m_IDToName.Add(TEString(stableName.data(), stableName.size()));
    m_IDToHash.Add(nameHash);
    return id;
}

ComponentID ComponentTypeRegistry::Intern(TEStringView stableName)
{
    return Intern(stableName, TEHashComponentTypeNameView(stableName));
}

ComponentID ComponentTypeRegistry::Find(uint64 nameHash) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const ComponentID *existing = m_HashToID.Find(nameHash))
    {
        return *existing;
    }
    return NullComponentID;
}

ComponentID ComponentTypeRegistry::FindByName(TEStringView stableName) const
{
    return Find(TEHashComponentTypeNameView(stableName));
}

TEStringView ComponentTypeRegistry::GetName(ComponentID id) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (id < m_IDToName.Num())
    {
        return TEStringView(m_IDToName[id].c_str(), m_IDToName[id].Len());
    }
    return TEStringView();
}

uint64 ComponentTypeRegistry::GetHash(ComponentID id) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (id < m_IDToHash.Num())
    {
        return m_IDToHash[id];
    }
    return 0;
}

size_t ComponentTypeRegistry::GetCount() const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_IDToName.Num();
}
