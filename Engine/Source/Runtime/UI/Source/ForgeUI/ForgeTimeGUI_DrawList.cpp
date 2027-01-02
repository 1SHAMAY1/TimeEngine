#include "PreRequisites.h"
#include "ForgeUIContextAccess.hpp"
#include "MathUtils.hpp"

struct ForgeDrawCallbackBridge
{
    UIDrawCallbackFn Fn = nullptr;
    void *UserData = nullptr;
};

static void ForgeDrawCallbackTrampoline(const forge::ForgeDrawList *, const forge::ForgeDrawCmd *, void *raw)
{
    auto *bridge = static_cast<ForgeDrawCallbackBridge *>(raw);
    if (bridge && bridge->Fn)
        bridge->Fn(bridge->UserData);
}

void UIDrawList::AddRectFilled(const TEVector2 &pMin, const TEVector2 &pMax, const TEColor &color, float rounding) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl)
        return;
    const uint32_t col = ForgeToColorU32(color);
    if (rounding > 0.0f)
        dl->AddRoundedRect(ForgeToVec2(pMin), ForgeToVec2(pMax), rounding, col);
    else
        dl->AddRect(ForgeToVec2(pMin), ForgeToVec2(pMax), col);
}

void UIDrawList::AddRect(const TEVector2 &pMin, const TEVector2 &pMax, const TEColor &color, float rounding,
                         float thickness) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddBorder(ForgeToVec2(pMin), ForgeToVec2(pMax), rounding, thickness, ForgeToColorU32(color));
}

void UIDrawList::AddRoundedRectGradient(const TEVector2 &pMin, const TEVector2 &pMax, float rounding,
                                        const TEColor &colTop, const TEColor &colBottom) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddRoundedRectGradient(ForgeToVec2(pMin), ForgeToVec2(pMax), rounding, ForgeToColorU32(colTop),
                                   ForgeToColorU32(colBottom));
}

void UIDrawList::AddRoundedRectWithBorder(const TEVector2 &pMin, const TEVector2 &pMax, float rounding,
                                          const TEColor &fillColor, float borderWidth, const TEColor &borderColor) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddRoundedRectWithBorder(ForgeToVec2(pMin), ForgeToVec2(pMax), rounding, ForgeToColorU32(fillColor),
                                     borderWidth, ForgeToColorU32(borderColor));
}

void UIDrawList::AddRoundedRectWithBorderGradient(const TEVector2 &pMin, const TEVector2 &pMax, float rounding,
                                                  const TEColor &fillTop, const TEColor &fillBottom, float borderWidth,
                                                  const TEColor &borderTop, const TEColor &borderBottom) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddRoundedRectWithBorderGradient(ForgeToVec2(pMin), ForgeToVec2(pMax), rounding, ForgeToColorU32(fillTop),
                                             ForgeToColorU32(fillBottom), borderWidth, ForgeToColorU32(borderTop),
                                             ForgeToColorU32(borderBottom));
}

void UIDrawList::AddBorderGradient(const TEVector2 &pMin, const TEVector2 &pMax, float rounding, float borderWidth,
                                   const TEColor &colTop, const TEColor &colBottom) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddBorderGradient(ForgeToVec2(pMin), ForgeToVec2(pMax), rounding, borderWidth, ForgeToColorU32(colTop),
                              ForgeToColorU32(colBottom));
}

void UIDrawList::AddShadow(const TEVector2 &pMin, const TEVector2 &pMax, float rounding, float shadowBlur,
                           const TEColor &shadowColor) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddShadow(ForgeToVec2(pMin), ForgeToVec2(pMax), rounding, shadowBlur, ForgeToColorU32(shadowColor));
}

void UIDrawList::AddCircleFilled(const TEVector2 &center, float radius, const TEColor &color) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddCircle(ForgeToVec2(center), radius, ForgeToColorU32(color));
}

void UIDrawList::AddCircle(const TEVector2 &center, float radius, const TEColor &color, int32_t segments,
                           float thickness) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl || radius <= 0.0f)
        return;
    const int32_t segs = segments < 8 ? 8 : segments;
    const uint32_t col = ForgeToColorU32(color);
    const float twoPi = 6.28318530718f;
    for (int32_t i = 0; i < segs; ++i)
    {
        const float a0 = twoPi * static_cast<float>(i) / static_cast<float>(segs);
        const float a1 = twoPi * static_cast<float>(i + 1) / static_cast<float>(segs);
        dl->AddLine(forge::ForgeVec2(center.x + Cos(a0) * radius, center.y + Sin(a0) * radius),
                    forge::ForgeVec2(center.x + Cos(a1) * radius, center.y + Sin(a1) * radius), thickness, col);
    }
}

void UIDrawList::AddTriangleFilled(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3,
                                   const TEColor &color) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddQuadFilled(ForgeToVec2(p1), ForgeToVec2(p2), ForgeToVec2(p3), ForgeToVec2(p3), ForgeToColorU32(color));
}

void UIDrawList::AddConvexPolyFilled(const TEVector2 *points, int32_t numPoints, const TEColor &color) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl || !points || numPoints < 3)
        return;
    const uint32_t col = ForgeToColorU32(color);
    for (int32_t i = 1; i + 1 < numPoints; ++i)
    {
        dl->AddQuadFilled(ForgeToVec2(points[0]), ForgeToVec2(points[i]), ForgeToVec2(points[i + 1]),
                          ForgeToVec2(points[i + 1]), col);
    }
}

void UIDrawList::AddLine(const TEVector2 &p1, const TEVector2 &p2, const TEColor &color, float thickness) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddLine(ForgeToVec2(p1), ForgeToVec2(p2), thickness, ForgeToColorU32(color));
}

void UIDrawList::AddPolyline(const TEVector2 *points, int32_t numPoints, const TEColor &color, float thickness,
                             bool closed) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl || !points || numPoints < 2)
        return;
    const uint32_t col = ForgeToColorU32(color);
    for (int32_t i = 0; i + 1 < numPoints; ++i)
        dl->AddLine(ForgeToVec2(points[i]), ForgeToVec2(points[i + 1]), thickness, col);
    if (closed && numPoints > 2)
        dl->AddLine(ForgeToVec2(points[numPoints - 1]), ForgeToVec2(points[0]), thickness, col);
}

void UIDrawList::AddBezierCubic(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEVector2 &p4,
                                const TEColor &color, float thickness, int32_t segments) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl)
        return;
    const int32_t segs = segments < 4 ? 4 : segments;
    const uint32_t col = ForgeToColorU32(color);
    TEVector2 prev = p1;
    for (int32_t i = 1; i <= segs; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(segs);
        const float u = 1.0f - t;
        const float b0 = u * u * u;
        const float b1 = 3.0f * u * u * t;
        const float b2 = 3.0f * u * t * t;
        const float b3 = t * t * t;
        const TEVector2 cur(b0 * p1.x + b1 * p2.x + b2 * p3.x + b3 * p4.x,
                            b0 * p1.y + b1 * p2.y + b2 * p3.y + b3 * p4.y);
        dl->AddLine(ForgeToVec2(prev), ForgeToVec2(cur), thickness, col);
        prev = cur;
    }
}

void UIDrawList::AddText(const TEVector2 &pos, const TEString &text, const TEColor &color, float fontSize) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!dl || !ctx)
        return;
    ctx->GetActiveFont().AppendTextToDrawList(dl, text.c_str(), ForgeToVec2(pos), fontSize, ForgeToColorU32(color));
}

void UIDrawList::AddImage(UITextureID texture, const TEVector2 &pMin, const TEVector2 &pMax, const TEVector2 &uvMin,
                          const TEVector2 &uvMax, const TEColor &tint) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->AddTexturedQuad(ForgeToVec2(pMin), ForgeToVec2(pMax), ForgeToVec2(uvMin), ForgeToVec2(uvMax), texture,
                            ForgeToColorU32(tint));
}

void UIDrawList::AddNineSlice(UITextureID texture, const TEVector2 &pMin, const TEVector2 &pMax,
                              const TEVector4 &margins, const TEVector2 &texSize, const TEColor &tint,
                              const TEVector2 &uvMin, const TEVector2 &uvMax) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl || texture == 0)
        return;
    const float invW = texSize.x > 0.0f ? (1.0f / texSize.x) : 0.0f;
    const float invH = texSize.y > 0.0f ? (1.0f / texSize.y) : 0.0f;
    const float uvSpanX = uvMax.x - uvMin.x;
    const float uvSpanY = uvMax.y - uvMin.y;
    const forge::ForgeVec4 bPx(margins.x, margins.y, margins.z, margins.w);
    const forge::ForgeVec4 bUV(margins.x * invW * uvSpanX, margins.y * invH * uvSpanY, margins.z * invW * uvSpanX,
                               margins.w * invH * uvSpanY);
    dl->AddNineSlice(ForgeToVec2(pMin), ForgeToVec2(pMax), bPx, ForgeToVec2(uvMin), ForgeToVec2(uvMax), bUV, texture,
                     ForgeToColorU32(tint));
}

void UIDrawList::AddNineSlice(const UINineSlice &slice, const TEVector2 &pMin, const TEVector2 &pMax) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl || !slice.IsValid())
        return;
    dl->AddNineSlice(ForgeToVec2(pMin), ForgeToVec2(pMax),
                     forge::ForgeVec4(slice.BorderPx.x, slice.BorderPx.y, slice.BorderPx.z, slice.BorderPx.w),
                     ForgeToVec2(slice.UVMin), ForgeToVec2(slice.UVMax),
                     forge::ForgeVec4(slice.BorderUV.x, slice.BorderUV.y, slice.BorderUV.z, slice.BorderUV.w),
                     slice.Texture, ForgeToColorU32(slice.Tint));
}

void UIDrawList::AddRadialGauge(const TEVector2 &center, float radius, float progress, float innerRadiusFrac,
                                float startAngleRad, const TEColor &color, bool clockwise) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (!dl)
        return;
    const float innerR = radius * innerRadiusFrac;
    dl->AddRadialGauge(ForgeToVec2(center), radius, innerR, progress, ForgeToColorU32(color), startAngleRad, clockwise);
}

bool UIDrawList::AddCallback(UIDrawCallbackFn fn, void *userData) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!dl || !ctx || !fn)
        return false;
    auto *bridge = static_cast<ForgeDrawCallbackBridge *>(
        ctx->GetArena().Allocate(sizeof(ForgeDrawCallbackBridge), alignof(ForgeDrawCallbackBridge)));
    if (!bridge)
        return false;
    bridge->Fn = fn;
    bridge->UserData = userData;
    return dl->AddCallback(&ForgeDrawCallbackTrampoline, bridge);
}

void UIDrawList::PushClipRect(const TEVector2 &pMin, const TEVector2 &pMax) const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->PushClipRect(forge::ForgeVec4(pMin.x, pMin.y, pMax.x, pMax.y));
}

void UIDrawList::PopClipRect() const
{
    auto *dl = static_cast<forge::ForgeDrawList *>(NativeHandle);
    if (dl)
        dl->PopClipRect();
}
