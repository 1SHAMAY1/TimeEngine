#pragma once
#include "EngineTypes/TENumeric.hpp"
#include "EngineTypes/TEPlumbing.hpp"

template <size_t Bits>
struct TEBitSet
{
    static constexpr size_t NumWords = (Bits + 63) / 64;
    uint64 Words[NumWords] = {0};

    constexpr TEBitSet() = default;

    constexpr void Set(size_t pos, bool value = true)
    {
        if (pos < Bits)
        {
            size_t word = pos / 64;
            size_t bit = pos % 64;
            if (value)
                Words[word] |= (1ULL << bit);
            else
                Words[word] &= ~(1ULL << bit);
        }
    }

    constexpr void Reset(size_t pos)
    {
        Set(pos, false);
    }

    constexpr void Reset()
    {
        for (size_t i = 0; i < NumWords; ++i)
            Words[i] = 0;
    }

    constexpr void Clear()
    {
        Reset();
    }

    [[nodiscard]] constexpr bool Test(size_t pos) const
    {
        if (pos >= Bits)
            return false;
        return (Words[pos / 64] & (1ULL << (pos % 64))) != 0;
    }

    [[nodiscard]] constexpr bool Has(size_t pos) const
    {
        return Test(pos);
    }

    [[nodiscard]] constexpr bool operator[](size_t pos) const
    {
        return Test(pos);
    }

    [[nodiscard]] constexpr size_t Count() const
    {
        size_t count = 0;
        for (size_t i = 0; i < NumWords; ++i)
        {
            uint64 w = Words[i];
            while (w)
            {
                w &= (w - 1);
                count++;
            }
        }
        return count;
    }

    [[nodiscard]] constexpr bool Any() const
    {
        for (size_t i = 0; i < NumWords; ++i)
        {
            if (Words[i] != 0)
                return true;
        }
        return false;
    }

    [[nodiscard]] constexpr bool None() const
    {
        return !Any();
    }

    constexpr TEBitSet operator&(const TEBitSet &rhs) const
    {
        TEBitSet res;
        for (size_t i = 0; i < NumWords; ++i)
            res.Words[i] = Words[i] & rhs.Words[i];
        return res;
    }

    constexpr TEBitSet operator|(const TEBitSet &rhs) const
    {
        TEBitSet res;
        for (size_t i = 0; i < NumWords; ++i)
            res.Words[i] = Words[i] | rhs.Words[i];
        return res;
    }

    constexpr TEBitSet operator^(const TEBitSet &rhs) const
    {
        TEBitSet res;
        for (size_t i = 0; i < NumWords; ++i)
            res.Words[i] = Words[i] ^ rhs.Words[i];
        return res;
    }

    constexpr TEBitSet operator~() const
    {
        TEBitSet res;
        for (size_t i = 0; i < NumWords; ++i)
            res.Words[i] = ~Words[i];
        return res;
    }

    constexpr bool operator==(const TEBitSet &rhs) const
    {
        for (size_t i = 0; i < NumWords; ++i)
        {
            if (Words[i] != rhs.Words[i])
                return false;
        }
        return true;
    }

    constexpr bool operator!=(const TEBitSet &rhs) const
    {
        return !(*this == rhs);
    }

    constexpr bool operator<(const TEBitSet &rhs) const
    {
        for (size_t i = 0; i < NumWords; ++i)
        {
            if (Words[i] < rhs.Words[i])
                return true;
            if (Words[i] > rhs.Words[i])
                return false;
        }
        return false;
    }
};

template <size_t Bits>
struct TEHash<TEBitSet<Bits>>
{
    size_t operator()(const TEBitSet<Bits> &mask) const noexcept
    {
        size_t h = 0;
        for (size_t i = 0; i < TEBitSet<Bits>::NumWords; ++i)
        {
            h ^= TEHash<uint64>{}(mask.Words[i]) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        }
        return h;
    }
};
