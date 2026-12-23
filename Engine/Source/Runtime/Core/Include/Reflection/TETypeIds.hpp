#pragma once

#include <cstdint>
#include <cstddef>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#include "EngineTypes/TEArray.hpp"

using TETypeId = uint32_t;
using TEFuncId = uint32_t;
inline constexpr TETypeId TE_INVALID_TYPE_ID = 0;
inline constexpr TEFuncId TE_INVALID_FUNC_ID = 0;

enum class TEContainerKind : uint8_t
{
    Single,
    Array,
    Map,
    Set
};

enum TEPropFlags : uint32_t
{
    TEProp_None = 0,
    TEProp_EditAnywhere = 1u << 0,
    TEProp_ReadOnly = 1u << 1,
    TEProp_ScriptReadWrite = 1u << 2,
    TEProp_ScriptReadOnly = 1u << 3,
    TEProp_Transient = 1u << 4,
    TEProp_EditorOnly = 1u << 5,
    TEProp_Replicated = 1u << 6,
    TEProp_OnRep = 1u << 7,
    TEProp_InitialOnly = 1u << 8,
    TEProp_SkipOwner = 1u << 9,
    TEProp_OwnerOnly = 1u << 10,
    TEProp_Public = 1u << 11,
    TEProp_Protected = 1u << 12,
    TEProp_Private = 1u << 13,
    TEProp_Static = 1u << 14
};

enum TEFuncFlags : uint32_t
{
    TEFunc_None = 0,
    TEFunc_ScriptCallable = 1u << 0,
    TEFunc_Pure = 1u << 1,
    TEFunc_Static = 1u << 2,
    TEFunc_NetServer = 1u << 3,
    TEFunc_NetClient = 1u << 4,
    TEFunc_NetMulticast = 1u << 5,
    TEFunc_NetReliable = 1u << 6,
    TEFunc_Public = 1u << 7,
    TEFunc_Protected = 1u << 8,
    TEFunc_Private = 1u << 9
};

// Compact unbounded bitset:
// - Slots 0..63 live in an inline uint64_t (0 heap allocations, single-instruction bit-scan).
// - Slots 64..N seamlessly promote to packed TEArray<uint64_t> words with zero hard cap.
struct TEInlineBitset
{
    uint64_t InlineWord = 0;
    TEArray<uint64_t> ExtraWords;

    void SetBit(uint32_t bit)
    {
        if (bit < 64)
        {
            InlineWord |= (uint64_t(1) << bit);
            return;
        }
        uint32_t extraIdx = (bit - 64) >> 6;
        uint32_t bitInWord = (bit - 64) & 63u;
        if (extraIdx >= ExtraWords.Num())
            ExtraWords.Resize(extraIdx + 1, 0ULL);
        ExtraWords[extraIdx] |= (uint64_t(1) << bitInWord);
    }

    void ClearBit(uint32_t bit)
    {
        if (bit < 64)
        {
            InlineWord &= ~(uint64_t(1) << bit);
            return;
        }
        uint32_t extraIdx = (bit - 64) >> 6;
        if (extraIdx < ExtraWords.Num())
            ExtraWords[extraIdx] &= ~(uint64_t(1) << ((bit - 64) & 63u));
    }

    bool TestBit(uint32_t bit) const
    {
        if (bit < 64)
            return (InlineWord & (uint64_t(1) << bit)) != 0;
        uint32_t extraIdx = (bit - 64) >> 6;
        if (extraIdx < ExtraWords.Num())
            return (ExtraWords[extraIdx] & (uint64_t(1) << ((bit - 64) & 63u))) != 0;
        return false;
    }

    bool IsAnySet() const
    {
        if (InlineWord != 0)
            return true;
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
        {
            if (ExtraWords[i] != 0)
                return true;
        }
        return false;
    }

    void ClearAll()
    {
        InlineWord = 0;
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
            ExtraWords[i] = 0;
    }

    uint32_t GetWordCount() const { return static_cast<uint32_t>(1 + ExtraWords.Num()); }

    uint64_t GetWord(uint32_t wordIdx) const
    {
        if (wordIdx == 0)
            return InlineWord;
        size_t extraIdx = wordIdx - 1;
        return extraIdx < ExtraWords.Num() ? ExtraWords[extraIdx] : 0ULL;
    }

    void SetWord(uint32_t wordIdx, uint64_t value)
    {
        if (wordIdx == 0)
        {
            InlineWord = value;
            return;
        }
        uint32_t extraIdx = wordIdx - 1;
        if (extraIdx >= ExtraWords.Num())
            ExtraWords.Resize(extraIdx + 1, 0ULL);
        ExtraWords[extraIdx] = value;
    }

    static uint32_t CountTrailingZeros64(uint64_t value)
    {
#if defined(_MSC_VER)
        unsigned long idx = 0;
        _BitScanForward64(&idx, value);
        return static_cast<uint32_t>(idx);
#else
        return static_cast<uint32_t>(__builtin_ctzll(value));
#endif
    }

    template <typename Fn>
    void ForEachSetBit(Fn &&fn) const
    {
        uint64_t w = InlineWord;
        while (w != 0)
        {
            uint32_t bit = CountTrailingZeros64(w);
            fn(bit);
            w &= (w - 1);
        }
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
        {
            w = ExtraWords[i];
            uint32_t base = static_cast<uint32_t>(64 + i * 64);
            while (w != 0)
            {
                uint32_t bit = CountTrailingZeros64(w);
                fn(base + bit);
                w &= (w - 1);
            }
        }
    }

    template <typename Fn>
    void ConsumeSetBits(Fn &&fn)
    {
        uint64_t w = InlineWord;
        InlineWord = 0;
        while (w != 0)
        {
            uint32_t bit = CountTrailingZeros64(w);
            fn(bit);
            w &= (w - 1);
        }
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
        {
            w = ExtraWords[i];
            ExtraWords[i] = 0;
            uint32_t base = static_cast<uint32_t>(64 + i * 64);
            while (w != 0)
            {
                uint32_t bit = CountTrailingZeros64(w);
                fn(base + bit);
                w &= (w - 1);
            }
        }
    }
};
