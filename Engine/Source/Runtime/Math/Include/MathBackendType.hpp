#pragma once
#include "PreRequisites.h"

/// Enumeration of supported math computation backends.
enum class MathBackendType
{
    GLM = 0,   ///< GLM-based math operations
    Custom = 1 ///< High-performance custom math library (SIMD/NEON/AVX2)
};

/// Returns a human-readable string representation of the MathBackendType.
inline const char *MathBackendTypeToString(MathBackendType type)
{
    switch (type)
    {
    case MathBackendType::GLM:
        return "GLM";
    case MathBackendType::Custom:
        return "Custom";
    default:
        return "Unknown";
    }
}
