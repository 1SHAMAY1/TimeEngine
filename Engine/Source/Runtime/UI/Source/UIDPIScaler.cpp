#include "PreRequisites.h"
#include "UIDPIScaler.hpp"

float32 UIDPIScaler::ComputeScale(float32 viewportW, float32 viewportH, const UIDPIScaleSettings &settings)
{
    if (viewportW <= 0.0f || viewportH <= 0.0f)
        return 1.0f;

    float32 refW = settings.ReferenceResolution.x > 1.0f ? settings.ReferenceResolution.x : 1920.0f;
    float32 refH = settings.ReferenceResolution.y > 1.0f ? settings.ReferenceResolution.y : 1080.0f;

    float32 scale = 1.0f;
    switch (settings.ScaleRule)
    {
    case EUIDPIScaleRule::ShortestSide:
    {
        float32 vpShort = viewportW < viewportH ? viewportW : viewportH;
        float32 refShort = refW < refH ? refW : refH;
        scale = vpShort / refShort;
        break;
    }
    case EUIDPIScaleRule::LongestSide:
    {
        float32 vpLong = viewportW > viewportH ? viewportW : viewportH;
        float32 refLong = refW > refH ? refW : refH;
        scale = vpLong / refLong;
        break;
    }
    case EUIDPIScaleRule::Horizontal:
        scale = viewportW / refW;
        break;
    case EUIDPIScaleRule::Vertical:
        scale = viewportH / refH;
        break;
    case EUIDPIScaleRule::Custom:
        scale = settings.CustomScale;
        break;
    default:
        scale = 1.0f;
        break;
    }

    if (scale < settings.MinScale)
        scale = settings.MinScale;
    if (scale > settings.MaxScale)
        scale = settings.MaxScale;
    return scale;
}

TEVector2 UIDPIScaler::ToVirtualSpace(const TEVector2 &screenPos, float32 dpiScale)
{
    float32 inv = dpiScale > 0.0001f ? (1.0f / dpiScale) : 1.0f;
    return TEVector2(screenPos.x * inv, screenPos.y * inv);
}

TEVector2 UIDPIScaler::ToScreenSpace(const TEVector2 &virtualPos, float32 dpiScale)
{
    return TEVector2(virtualPos.x * dpiScale, virtualPos.y * dpiScale);
}
