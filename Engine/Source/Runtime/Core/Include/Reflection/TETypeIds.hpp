#pragma once

#include <cstdint>

using TETypeId = uint32_t;
inline constexpr TETypeId TE_INVALID_TYPE_ID = 0;

enum class TEContainerKind : uint8_t
{
    Single,
    Array
};
