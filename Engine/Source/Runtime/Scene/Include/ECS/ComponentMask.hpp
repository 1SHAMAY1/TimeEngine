#pragma once

#include "PreRequisites.h"
#include "ECS/ComponentTypeID.hpp"

inline constexpr size_t MaxComponentTypes = 1024;

enum class EComponentFlags : uint32
{
    None = 0,
    Simulation = 1u << 0,
    Transient = 1u << 1,
    RenderData = 1u << 2,
    TriviallyCopyable = 1u << 3,
    TriviallyRelocatable = 1u << 4,
    Internal = 1u << 5,
    DynamicSchema = 1u << 6
};

inline constexpr EComponentFlags operator|(EComponentFlags a, EComponentFlags b)
{
    return static_cast<EComponentFlags>(static_cast<uint32>(a) | static_cast<uint32>(b));
}

inline constexpr EComponentFlags operator&(EComponentFlags a, EComponentFlags b)
{
    return static_cast<EComponentFlags>(static_cast<uint32>(a) & static_cast<uint32>(b));
}

inline constexpr EComponentFlags &operator|=(EComponentFlags &a, EComponentFlags b)
{
    a = a | b;
    return a;
}

inline constexpr bool HasComponentFlag(EComponentFlags flags, EComponentFlags flag)
{
    return (static_cast<uint32>(flags) & static_cast<uint32>(flag)) != 0;
}

// Inline 1,024-bit fast-path component mask that automatically spills into heap words beyond 1,024 types.
class ComponentMask
{
public:
    static constexpr size_t InlineWords = MaxComponentTypes / 64;

    ComponentMask() { m_InlineWords.Fill(0); }

    void Set(ComponentID id)
    {
        if (id == NullComponentID)
            return;
        const size_t wordIdx = static_cast<size_t>(id) >> 6;
        const uint64 bit = 1ULL << (static_cast<size_t>(id) & 63u);
        if (wordIdx < InlineWords)
        {
            m_InlineWords[wordIdx] |= bit;
        }
        else
        {
            const size_t overflowIdx = wordIdx - InlineWords;
            if (overflowIdx >= m_OverflowWords.Num())
            {
                const size_t oldNum = m_OverflowWords.Num();
                m_OverflowWords.Resize(overflowIdx + 1);
                for (size_t i = oldNum; i < m_OverflowWords.Num(); ++i)
                    m_OverflowWords[i] = 0;
            }
            m_OverflowWords[overflowIdx] |= bit;
        }
    }

    void Reset(ComponentID id)
    {
        if (id == NullComponentID)
            return;
        const size_t wordIdx = static_cast<size_t>(id) >> 6;
        const uint64 bit = 1ULL << (static_cast<size_t>(id) & 63u);
        if (wordIdx < InlineWords)
        {
            m_InlineWords[wordIdx] &= ~bit;
        }
        else
        {
            const size_t overflowIdx = wordIdx - InlineWords;
            if (overflowIdx < m_OverflowWords.Num())
            {
                m_OverflowWords[overflowIdx] &= ~bit;
                TrimOverflow();
            }
        }
    }

    [[nodiscard]] bool Test(ComponentID id) const
    {
        if (id == NullComponentID)
            return false;
        const size_t wordIdx = static_cast<size_t>(id) >> 6;
        const uint64 bit = 1ULL << (static_cast<size_t>(id) & 63u);
        if (wordIdx < InlineWords)
        {
            return (m_InlineWords[wordIdx] & bit) != 0;
        }
        const size_t overflowIdx = wordIdx - InlineWords;
        if (overflowIdx < m_OverflowWords.Num())
        {
            return (m_OverflowWords[overflowIdx] & bit) != 0;
        }
        return false;
    }

    void Clear()
    {
        m_InlineWords.Fill(0);
        m_OverflowWords.Clear();
    }

    [[nodiscard]] bool Any() const
    {
        for (size_t i = 0; i < InlineWords; ++i)
        {
            if (m_InlineWords[i] != 0)
                return true;
        }
        for (size_t i = 0; i < m_OverflowWords.Num(); ++i)
        {
            if (m_OverflowWords[i] != 0)
                return true;
        }
        return false;
    }

    [[nodiscard]] bool None() const { return !Any(); }

    [[nodiscard]] size_t Count() const
    {
        auto popcount64 = [](uint64 v) -> size_t
        {
            size_t c = 0;
            while (v)
            {
                v &= (v - 1);
                ++c;
            }
            return c;
        };
        size_t total = 0;
        for (size_t i = 0; i < InlineWords; ++i)
            total += popcount64(m_InlineWords[i]);
        for (size_t i = 0; i < m_OverflowWords.Num(); ++i)
            total += popcount64(m_OverflowWords[i]);
        return total;
    }

    [[nodiscard]] bool ContainsAll(const ComponentMask &required) const
    {
        for (size_t i = 0; i < InlineWords; ++i)
        {
            if ((m_InlineWords[i] & required.m_InlineWords[i]) != required.m_InlineWords[i])
                return false;
        }
        for (size_t i = 0; i < required.m_OverflowWords.Num(); ++i)
        {
            const uint64 req = required.m_OverflowWords[i];
            if (req == 0)
                continue;
            const uint64 mine = (i < m_OverflowWords.Num()) ? m_OverflowWords[i] : 0ULL;
            if ((mine & req) != req)
                return false;
        }
        return true;
    }

    [[nodiscard]] bool Intersects(const ComponentMask &other) const
    {
        for (size_t i = 0; i < InlineWords; ++i)
        {
            if ((m_InlineWords[i] & other.m_InlineWords[i]) != 0)
                return true;
        }
        const size_t minOverflow =
            m_OverflowWords.Num() < other.m_OverflowWords.Num() ? m_OverflowWords.Num() : other.m_OverflowWords.Num();
        for (size_t i = 0; i < minOverflow; ++i)
        {
            if ((m_OverflowWords[i] & other.m_OverflowWords[i]) != 0)
                return true;
        }
        return false;
    }

    [[nodiscard]] ComponentMask operator&(const ComponentMask &other) const
    {
        ComponentMask res;
        for (size_t i = 0; i < InlineWords; ++i)
        {
            res.m_InlineWords[i] = m_InlineWords[i] & other.m_InlineWords[i];
        }
        const size_t minOverflow =
            m_OverflowWords.Num() < other.m_OverflowWords.Num() ? m_OverflowWords.Num() : other.m_OverflowWords.Num();
        if (minOverflow > 0)
        {
            res.m_OverflowWords.Resize(minOverflow);
            for (size_t i = 0; i < minOverflow; ++i)
            {
                res.m_OverflowWords[i] = m_OverflowWords[i] & other.m_OverflowWords[i];
            }
            res.TrimOverflow();
        }
        return res;
    }

    [[nodiscard]] ComponentMask operator|(const ComponentMask &other) const
    {
        ComponentMask res;
        for (size_t i = 0; i < InlineWords; ++i)
        {
            res.m_InlineWords[i] = m_InlineWords[i] | other.m_InlineWords[i];
        }
        const size_t maxOverflow =
            m_OverflowWords.Num() > other.m_OverflowWords.Num() ? m_OverflowWords.Num() : other.m_OverflowWords.Num();
        if (maxOverflow > 0)
        {
            res.m_OverflowWords.Resize(maxOverflow);
            for (size_t i = 0; i < maxOverflow; ++i)
            {
                const uint64 a = i < m_OverflowWords.Num() ? m_OverflowWords[i] : 0ULL;
                const uint64 b = i < other.m_OverflowWords.Num() ? other.m_OverflowWords[i] : 0ULL;
                res.m_OverflowWords[i] = a | b;
            }
            res.TrimOverflow();
        }
        return res;
    }

    [[nodiscard]] bool operator==(const ComponentMask &other) const
    {
        for (size_t i = 0; i < InlineWords; ++i)
        {
            if (m_InlineWords[i] != other.m_InlineWords[i])
                return false;
        }
        const size_t maxOverflow =
            m_OverflowWords.Num() > other.m_OverflowWords.Num() ? m_OverflowWords.Num() : other.m_OverflowWords.Num();
        for (size_t i = 0; i < maxOverflow; ++i)
        {
            const uint64 a = i < m_OverflowWords.Num() ? m_OverflowWords[i] : 0ULL;
            const uint64 b = i < other.m_OverflowWords.Num() ? other.m_OverflowWords[i] : 0ULL;
            if (a != b)
                return false;
        }
        return true;
    }

    [[nodiscard]] bool operator!=(const ComponentMask &other) const { return !(*this == other); }

    [[nodiscard]] size_t GetHash() const noexcept
    {
        uint64 hash = 14695981039346656037ULL;
        for (size_t i = 0; i < InlineWords; ++i)
        {
            hash ^= m_InlineWords[i];
            hash *= 1099511628211ULL;
        }
        for (size_t i = 0; i < m_OverflowWords.Num(); ++i)
        {
            if (m_OverflowWords[i] != 0)
            {
                hash ^= m_OverflowWords[i] ^ (static_cast<uint64>(i) + 1ULL);
                hash *= 1099511628211ULL;
            }
        }
        return static_cast<size_t>(hash);
    }

private:
    void TrimOverflow()
    {
        while (!m_OverflowWords.IsEmpty() && m_OverflowWords[m_OverflowWords.Num() - 1] == 0)
        {
            m_OverflowWords.PopBack();
        }
    }

    TEFixedArray<uint64, InlineWords> m_InlineWords;
    TEArray<uint64> m_OverflowWords;
};

template <> struct TEHash<ComponentMask>
{
    size_t operator()(const ComponentMask &mask) const noexcept { return mask.GetHash(); }
};

template <typename... Components> inline ComponentMask MakeComponentMask()
{
    ComponentMask mask;
    if constexpr (sizeof...(Components) > 0)
    {
        ((mask.Set(ComponentTypeID::Get<Components>())), ...);
    }
    return mask;
}

template <typename... Components> inline ComponentMask MakeComponentBitSet()
{
    return MakeComponentMask<Components...>();
}
