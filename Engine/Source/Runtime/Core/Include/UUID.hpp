#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class TE_API UUID
{
public:
    UUID();
    UUID(uint64_t uuid);
    UUID(const UUID &other) = default;

    operator uint64_t() const { return m_UUID; }

    uint64_t Get() const { return m_UUID; }
    TEString ToString() const;

    bool operator==(const UUID &other) const { return m_UUID == other.m_UUID; }
    bool operator!=(const UUID &other) const { return m_UUID != other.m_UUID; }
    bool operator<(const UUID &other) const { return m_UUID < other.m_UUID; }
    bool operator<=(const UUID &other) const { return m_UUID <= other.m_UUID; }
    bool operator>(const UUID &other) const { return m_UUID > other.m_UUID; }
    bool operator>=(const UUID &other) const { return m_UUID >= other.m_UUID; }

    static UUID FromString(const TEString &str);

private:
    uint64_t m_UUID;
};

template <>
struct TEHash<UUID>
{
    TEUSize operator()(const UUID &uuid) const noexcept
    {
        return TECast<TEUSize>(TECast<uint64_t>(uuid));
    }
};

