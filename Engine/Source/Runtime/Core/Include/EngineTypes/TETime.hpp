#pragma once

#include <chrono>
#include <cstdint>

// ============================================================================
// TimeEngine Native High-Precision Time Types & Wrappers
// Standalone engine representation of durations and monotonic timepoints
// ============================================================================

struct TETimeSpan
{
    int64_t Nanoseconds = 0;

    constexpr TETimeSpan() = default;
    constexpr explicit TETimeSpan(int64_t nanoseconds) : Nanoseconds(nanoseconds) {}

    [[nodiscard]] static constexpr TETimeSpan FromSeconds(double seconds) noexcept
    {
        return TETimeSpan(static_cast<int64_t>(seconds * 1000000000.0));
    }

    [[nodiscard]] static constexpr TETimeSpan FromMilliseconds(double ms) noexcept
    {
        return TETimeSpan(static_cast<int64_t>(ms * 1000000.0));
    }

    [[nodiscard]] static constexpr TETimeSpan FromMicroseconds(int64_t us) noexcept { return TETimeSpan(us * 1000); }

    [[nodiscard]] static constexpr TETimeSpan FromNanoseconds(int64_t ns) noexcept { return TETimeSpan(ns); }

    [[nodiscard]] constexpr double AsSeconds() const noexcept
    {
        return static_cast<double>(Nanoseconds) / 1000000000.0;
    }
    [[nodiscard]] constexpr float AsSecondsF() const noexcept { return static_cast<float>(AsSeconds()); }
    [[nodiscard]] constexpr double AsMilliseconds() const noexcept
    {
        return static_cast<double>(Nanoseconds) / 1000000.0;
    }
    [[nodiscard]] constexpr float AsMillisecondsF() const noexcept { return static_cast<float>(AsMilliseconds()); }
    [[nodiscard]] constexpr int64_t AsMicroseconds() const noexcept { return Nanoseconds / 1000; }
    [[nodiscard]] constexpr int64_t AsNanoseconds() const noexcept { return Nanoseconds; }

    constexpr TETimeSpan operator+(const TETimeSpan &other) const noexcept
    {
        return TETimeSpan(Nanoseconds + other.Nanoseconds);
    }
    constexpr TETimeSpan operator-(const TETimeSpan &other) const noexcept
    {
        return TETimeSpan(Nanoseconds - other.Nanoseconds);
    }
    constexpr TETimeSpan &operator+=(const TETimeSpan &other) noexcept
    {
        Nanoseconds += other.Nanoseconds;
        return *this;
    }
    constexpr TETimeSpan &operator-=(const TETimeSpan &other) noexcept
    {
        Nanoseconds -= other.Nanoseconds;
        return *this;
    }

    constexpr bool operator==(const TETimeSpan &other) const noexcept { return Nanoseconds == other.Nanoseconds; }
    constexpr bool operator!=(const TETimeSpan &other) const noexcept { return Nanoseconds != other.Nanoseconds; }
    constexpr bool operator<(const TETimeSpan &other) const noexcept { return Nanoseconds < other.Nanoseconds; }
    constexpr bool operator<=(const TETimeSpan &other) const noexcept { return Nanoseconds <= other.Nanoseconds; }
    constexpr bool operator>(const TETimeSpan &other) const noexcept { return Nanoseconds > other.Nanoseconds; }
    constexpr bool operator>=(const TETimeSpan &other) const noexcept { return Nanoseconds >= other.Nanoseconds; }
};

struct TETimePoint
{
    int64_t TicksNanoseconds = 0;

    constexpr TETimePoint() = default;
    constexpr explicit TETimePoint(int64_t ticksNs) : TicksNanoseconds(ticksNs) {}

    [[nodiscard]] static TETimePoint Now() noexcept
    {
        auto now = std::chrono::steady_clock::now().time_since_epoch();
        return TETimePoint(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
    }

    [[nodiscard]] constexpr TETimeSpan operator-(const TETimePoint &other) const noexcept
    {
        return TETimeSpan(TicksNanoseconds - other.TicksNanoseconds);
    }

    constexpr TETimePoint operator+(const TETimeSpan &span) const noexcept
    {
        return TETimePoint(TicksNanoseconds + span.Nanoseconds);
    }

    constexpr TETimePoint operator-(const TETimeSpan &span) const noexcept
    {
        return TETimePoint(TicksNanoseconds - span.Nanoseconds);
    }

    constexpr TETimePoint &operator+=(const TETimeSpan &span) noexcept
    {
        TicksNanoseconds += span.Nanoseconds;
        return *this;
    }

    constexpr TETimePoint &operator-=(const TETimeSpan &span) noexcept
    {
        TicksNanoseconds -= span.Nanoseconds;
        return *this;
    }

    constexpr bool operator==(const TETimePoint &other) const noexcept
    {
        return TicksNanoseconds == other.TicksNanoseconds;
    }
    constexpr bool operator!=(const TETimePoint &other) const noexcept
    {
        return TicksNanoseconds != other.TicksNanoseconds;
    }
    constexpr bool operator<(const TETimePoint &other) const noexcept
    {
        return TicksNanoseconds < other.TicksNanoseconds;
    }
    constexpr bool operator<=(const TETimePoint &other) const noexcept
    {
        return TicksNanoseconds <= other.TicksNanoseconds;
    }
    constexpr bool operator>(const TETimePoint &other) const noexcept
    {
        return TicksNanoseconds > other.TicksNanoseconds;
    }
    constexpr bool operator>=(const TETimePoint &other) const noexcept
    {
        return TicksNanoseconds >= other.TicksNanoseconds;
    }
};
