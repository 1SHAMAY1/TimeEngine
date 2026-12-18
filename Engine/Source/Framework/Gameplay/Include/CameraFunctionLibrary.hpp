#pragma once
#include "PreRequisites.h"
#include "TFunctionLibrary.hpp"
#include "MathUtils.hpp"

class TE_API CameraFunctionLibrary : public TFunctionLibrary
{
public:
    inline static const TEString StaticClassName = "CameraFunctionLibrary";

    // Reflection APIs
    static void AddTrauma(uint32_t entityID, float amount);
    static float GetTrauma(uint32_t entityID);
    static void TriggerShake(uint32_t entityID, float intensity, float duration, float frequency);
    static void Deflect(uint32_t entityID, float deflectX, float deflectY, float recoverySpeed);
    static void SetPixelPerfect(uint32_t entityID, bool enabled, float ppu);
    static void SetDeadzone(uint32_t entityID, bool enabled, float width, float height);
    static void SetBounds(uint32_t entityID, bool enabled, float minX, float minY, float maxX, float maxY);
    static void SetParallaxScroll(uint32_t entityID, float factorX, float factorY, float autoX, float autoY);
};
