#include "PreRequisites.h"
#include "UUID.hpp"
#include <random>

static std::random_device s_RandomDevice;
static std::mt19937_64 s_Engine(s_RandomDevice());
static std::uniform_int_distribution<uint64_t> s_UniformDistribution;

UUID::UUID()
    : m_UUID(s_UniformDistribution(s_Engine))
{
}

UUID::UUID(uint64_t uuid)
    : m_UUID(uuid)
{
}

TEString UUID::ToString() const
{
    return TEString::FromInt((int64_t)m_UUID);
}

UUID UUID::FromString(const TEString &str)
{
    if (str.IsEmpty())
        return UUID(0);
    return UUID(static_cast<uint64_t>(str.ToInt64()));
}

