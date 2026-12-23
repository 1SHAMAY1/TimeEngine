#include "PreRequisites.h"
#include "UI/UIComponent.hpp"
#include "Renderer2D.hpp"

TEVector4 UIComponent::ComputeScreenRect(const TEVector2 &parentPos, const TEVector2 &parentSize,
                                         float32 dpiScale) const
{
    float32 s = dpiScale > 0.0001f ? dpiScale : 1.0f;
    float32 anchorMinX = parentPos.x + parentSize.x * Anchors.x;
    float32 anchorMinY = parentPos.y + parentSize.y * Anchors.y;
    float32 anchorMaxX = parentPos.x + parentSize.x * Anchors.z;
    float32 anchorMaxY = parentPos.y + parentSize.y * Anchors.w;

    bool stretchX = (Anchors.z - Anchors.x) > 0.0001f;
    bool stretchY = (Anchors.w - Anchors.y) > 0.0001f;

    float32 w = stretchX ? ((anchorMaxX - anchorMinX) - (Padding.x + Padding.z) * s) : (Size.x * s);
    float32 h = stretchY ? ((anchorMaxY - anchorMinY) - (Padding.y + Padding.w) * s) : (Size.y * s);
    if (w < 1.0f)
        w = 1.0f;
    if (h < 1.0f)
        h = 1.0f;

    float32 x = stretchX ? (anchorMinX + Padding.x * s) : (anchorMinX + Position.x * s - Pivot.x * w);
    float32 y = stretchY ? (anchorMinY + Padding.y * s) : (anchorMinY + Position.y * s - Pivot.y * h);
    return TEVector4(x, y, w, h);
}

void UIComponent::RenderNineSliceQuad(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                                      const TEVector4 &color, float32 dpiScale) const
{
    if (!renderer || rectSize.x <= 0.0f || rectSize.y <= 0.0f)
        return;

    float32 s = dpiScale > 0.0001f ? dpiScale : 1.0f;
    float32 l = NineSliceMargins.x * s;
    float32 t = NineSliceMargins.y * s;
    float32 r = NineSliceMargins.z * s;
    float32 b = NineSliceMargins.w * s;

    // Clamp margins so they never exceed half the rect dimensions
    float32 maxHalfW = rectSize.x * 0.5f;
    float32 maxHalfH = rectSize.y * 0.5f;
    if (l > maxHalfW)
        l = maxHalfW;
    if (r > maxHalfW)
        r = maxHalfW;
    if (t > maxHalfH)
        t = maxHalfH;
    if (b > maxHalfH)
        b = maxHalfH;

    TEVector center(rectMin.x + rectSize.x * 0.5f, rectMin.y + rectSize.y * 0.5f,
                    static_cast<float32>(ZOrder) * 0.001f);
    renderer->DrawQuad(center, rectSize, color);

    // Subtle 9-slice border frame when margins are non-zero
    if (l > 0.5f || t > 0.5f || r > 0.5f || b > 0.5f)
    {
        TEColor borderCol(color.x * 1.25f > 1.0f ? 1.0f : color.x * 1.25f,
                          color.y * 1.25f > 1.0f ? 1.0f : color.y * 1.25f,
                          color.z * 1.25f > 1.0f ? 1.0f : color.z * 1.25f, color.w);
        float32 thickness = Max(1.0f, dpiScale);
        renderer->DrawLine(TEVector2(rectMin.x, rectMin.y), TEVector2(rectMin.x + rectSize.x, rectMin.y), thickness,
                           borderCol);
        renderer->DrawLine(TEVector2(rectMin.x + rectSize.x, rectMin.y),
                           TEVector2(rectMin.x + rectSize.x, rectMin.y + rectSize.y), thickness, borderCol);
        renderer->DrawLine(TEVector2(rectMin.x + rectSize.x, rectMin.y + rectSize.y),
                           TEVector2(rectMin.x, rectMin.y + rectSize.y), thickness, borderCol);
        renderer->DrawLine(TEVector2(rectMin.x, rectMin.y + rectSize.y), TEVector2(rectMin.x, rectMin.y), thickness,
                           borderCol);
    }
}

void UIComponent::OnRenderUI(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                             float32 dpiScale) const
{
    if (!Visible)
        return;
    RenderNineSliceQuad(renderer, rectMin, rectSize, TintColor, dpiScale);
}

void UIComponent::OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel, const TERef<Material> &material) const
{
    (void)material;
    if (!Visible || !renderer)
        return;

    // World/preview fallback: convert pixel-ish Size into world units centered at worldModel translation
    TEVector2 center(worldModel[3][0], worldModel[3][1]);
    TEVector2 worldSize(Size.x * 0.01f, Size.y * 0.01f);
    TEVector2 rectMin(center.x - worldSize.x * 0.5f, center.y - worldSize.y * 0.5f);
    OnRenderUI(renderer, rectMin, worldSize, 0.01f);
}

void UIProgressBarComponent::OnRenderUI(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                                        float32 dpiScale) const
{
    if (!Visible || !renderer)
        return;
    RenderNineSliceQuad(renderer, rectMin, rectSize, BackgroundColor, dpiScale);

    float32 clamped = Percent < 0.0f ? 0.0f : (Percent > 1.0f ? 1.0f : Percent);
    if (clamped > 0.001f)
    {
        float32 pad = 2.0f * (dpiScale > 0.0001f ? dpiScale : 1.0f);
        float32 innerW = (rectSize.x - pad * 2.0f) * clamped;
        float32 innerH = rectSize.y - pad * 2.0f;
        if (innerW > 0.0f && innerH > 0.0f)
        {
            TEVector fillCenter(rectMin.x + pad + innerW * 0.5f, rectMin.y + pad + innerH * 0.5f,
                                static_cast<float32>(ZOrder) * 0.001f + 0.0003f);
            renderer->DrawQuad(fillCenter, TEVector2(innerW, innerH), FillColor);
        }
    }
}

void UIToggleSwitchComponent::OnRenderUI(Renderer2D *renderer, const TEVector2 &rectMin, const TEVector2 &rectSize,
                                         float32 dpiScale) const
{
    if (!Visible || !renderer)
        return;
    TEVector4 trackColor = IsChecked ? OnColor : OffColor;
    RenderNineSliceQuad(renderer, rectMin, rectSize, trackColor, dpiScale);

    float32 pad = 3.0f * (dpiScale > 0.0001f ? dpiScale : 1.0f);
    float32 knobSize = rectSize.y - pad * 2.0f;
    if (knobSize > 0.0f)
    {
        float32 knobX =
            IsChecked ? (rectMin.x + rectSize.x - pad - knobSize * 0.5f) : (rectMin.x + pad + knobSize * 0.5f);
        TEVector knobCenter(knobX, rectMin.y + rectSize.y * 0.5f, static_cast<float32>(ZOrder) * 0.001f + 0.0004f);
        renderer->DrawQuad(knobCenter, TEVector2(knobSize, knobSize), TEVector4(0.95f, 0.97f, 1.0f, 1.0f));
    }
}
