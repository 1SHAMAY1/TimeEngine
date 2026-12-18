#pragma once

#include <functional>

// ============================================================================
// TimeEngine Function & Callback Wrapper
// Provides TEFunction<Signature> alias globally
// ============================================================================

template <typename Signature>
using TEFunction = std::function<Signature>;

using TEAction = TEFunction<void()>;
