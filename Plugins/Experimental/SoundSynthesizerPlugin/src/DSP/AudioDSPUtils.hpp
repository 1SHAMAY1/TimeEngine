#pragma once

#include "PreRequisites.h"
#include "MathUtils.hpp"

class AudioDSPUtils
{
public:
    static constexpr float PI = 3.14159265358979323846f;
    static constexpr float TWO_PI = 6.28318530717958647692f;

    // Direct forwarding to TimeEngine core math functions
    static inline float Clamp(float val, float minVal, float maxVal) { return ::Clamp(val, minVal, maxVal); }
    static inline float Lerp(float a, float b, float t)              { return ::Lerp(a, b, t); }
    static inline float WhiteNoise()                                 { return ::RandomFloat(-1.0f, 1.0f); }

    // Musical & Decibel conversions using engine Pow / Log10
    static inline float MidiToFrequency(int midiNote) { return 440.0f * Pow(2.0f, (midiNote - 69) / 12.0f); }
    static inline float DbToLinear(float db)          { return Pow(10.0f, db * 0.05f); }
    static inline float LinearToDb(float linear)      { return linear > 0.00001f ? 20.0f * Log10(linear) : -100.0f; }
};
