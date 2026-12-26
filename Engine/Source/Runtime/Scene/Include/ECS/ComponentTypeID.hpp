#pragma once

#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

using ComponentID = uint32;
inline constexpr ComponentID NullComponentID = TECast<ComponentID>(-1);

inline constexpr uint64 TEHashComponentTypeNameView(TEStringView sv)
{
    uint64 hash = 14695981039346656037ULL;
    const char *data = sv.data();
    const size_t len = sv.size();
    for (size_t i = 0; i < len; ++i)
    {
        hash ^= static_cast<uint64>(static_cast<unsigned char>(data[i]));
        hash *= 1099511628211ULL;
    }
    return hash;
}

template <typename T> constexpr TEStringView TEExtractCanonicalTypeName()
{
#if defined(__clang__) || defined(__GNUC__)
    TEStringView sig(__PRETTY_FUNCTION__);
    size_t start = sig.find("T = ");
    if (start != TEStringView::npos)
        start += 4;
    else
        start = 0;
    size_t end = sig.find(';', start);
    if (end == TEStringView::npos)
        end = sig.rfind(']');
    if (end == TEStringView::npos || end <= start)
        return sig;
    TEStringView name = sig.substr(start, end - start);
#elif defined(_MSC_VER)
    TEStringView sig(__FUNCSIG__);
    size_t start = sig.find("TEExtractCanonicalTypeName<");
    if (start != TEStringView::npos)
    {
        start += 27;
    }
    else
    {
        start = 0;
    }
    size_t end = sig.rfind(">(void)");
    if (end == TEStringView::npos)
        end = sig.rfind('>');
    if (end == TEStringView::npos || end <= start)
        return sig;
    TEStringView name = sig.substr(start, end - start);
#else
    TEStringView name("UnknownType");
#endif

    // Trim leading/trailing spaces
    while (!name.empty() && name[0] == ' ')
        name = name.substr(1);
    while (!name.empty() && name[name.size() - 1] == ' ')
        name = name.substr(0, name.size() - 1);

    // Strip MSVC class/struct/enum prefixes so class/struct declarations match across TUs and DLLs
    if (name.starts_with("class "))
        name = name.substr(6);
    else if (name.starts_with("struct "))
        name = name.substr(7);
    else if (name.starts_with("enum "))
        name = name.substr(5);

    while (!name.empty() && name[0] == ' ')
        name = name.substr(1);
    return name;
}

class TE_API ComponentTypeRegistry
{
public:
    static ComponentTypeRegistry &Get();

    ComponentID Intern(TEStringView stableName, uint64 nameHash);
    ComponentID Intern(TEStringView stableName);

    [[nodiscard]] ComponentID Find(uint64 nameHash) const;
    [[nodiscard]] ComponentID FindByName(TEStringView stableName) const;
    [[nodiscard]] TEStringView GetName(ComponentID id) const;
    [[nodiscard]] uint64 GetHash(ComponentID id) const;
    [[nodiscard]] size_t GetCount() const;

private:
    ComponentTypeRegistry() = default;

    mutable TEMutex m_Mutex;
    ComponentID m_NextID = 0;
    TEMap<uint64, ComponentID> m_HashToID;
    TEArray<TEString> m_IDToName;
    TEArray<uint64> m_IDToHash;
};

struct ComponentTypeID
{
    static ComponentID Intern(TEStringView stableName, uint64 nameHash)
    {
        return ComponentTypeRegistry::Get().Intern(stableName, nameHash);
    }

    static ComponentID Intern(TEStringView stableName)
    {
        return ComponentTypeRegistry::Get().Intern(stableName);
    }

    template <typename T> static constexpr TEStringView GetTypeName()
    {
        using CleanT = TERemoveConst_t<TERemoveRef_t<T>>;
        return TEExtractCanonicalTypeName<CleanT>();
    }

    template <typename T> static constexpr uint64 GetTypeHash()
    {
        return TEHashComponentTypeNameView(GetTypeName<T>());
    }

    template <typename T> static ComponentID Get()
    {
        using CleanT = TERemoveConst_t<TERemoveRef_t<T>>;
        static const ComponentID s_ID =
            ComponentTypeRegistry::Get().Intern(GetTypeName<CleanT>(), GetTypeHash<CleanT>());
        return s_ID;
    }
};
