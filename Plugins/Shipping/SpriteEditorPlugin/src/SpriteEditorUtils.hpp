#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

struct SpriteNineSliceMargins
{
    int32 Left = 0;
    int32 Right = 0;
    int32 Top = 0;
    int32 Bottom = 0;

    bool IsValid() const { return Left >= 0 && Right >= 0 && Top >= 0 && Bottom >= 0; }
    bool HasBorders() const { return Left > 0 || Right > 0 || Top > 0 || Bottom > 0; }
};

struct SpriteGridRect
{
    int32 X = 0;
    int32 Y = 0;
    int32 Width = 0;
    int32 Height = 0;
};

class SpriteEditorUtils
{
public:
    // ===== RGBA Pixel Buffer & Texture Helpers =====
    static inline void ClearPixelBuffer(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                        const TEVector4 &color = TEVector4(0.0f, 0.0f, 0.0f, 0.0f))
    {
        if (width <= 0 || height <= 0)
            return;

        const size_t required = TECast<size_t>(width) * TECast<size_t>(height);
        if (buffer.Num() != required)
            buffer.Resize(required, color);

        for (size_t i = 0; i < buffer.Num(); ++i)
            buffer[i] = color;
    }

    static inline void PackRGBA8(const TEArray<TEVector4> &floatBuffer, TEArray<uint8> &outBytes)
    {
        outBytes.Resize(floatBuffer.Num() * 4, 0);
        for (size_t i = 0; i < floatBuffer.Num(); ++i)
        {
            const TEVector4 &c = floatBuffer[i];
            outBytes[i * 4 + 0] = TECast<uint8>(Clamp(c.x, 0.0f, 1.0f) * 255.0f + 0.5f);
            outBytes[i * 4 + 1] = TECast<uint8>(Clamp(c.y, 0.0f, 1.0f) * 255.0f + 0.5f);
            outBytes[i * 4 + 2] = TECast<uint8>(Clamp(c.z, 0.0f, 1.0f) * 255.0f + 0.5f);
            outBytes[i * 4 + 3] = TECast<uint8>(Clamp(c.w, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }

    static inline SpriteGridRect ComputeAlphaBounds(const TEArray<TEVector4> &buffer, int32 width, int32 height,
                                                    float alphaThreshold = 0.001f)
    {
        SpriteGridRect rect;
        if (width <= 0 || height <= 0 || buffer.Num() < TECast<size_t>(width) * TECast<size_t>(height))
            return rect;

        int32 minX = width;
        int32 minY = height;
        int32 maxX = -1;
        int32 maxY = -1;

        for (int32 y = 0; y < height; ++y)
        {
            for (int32 x = 0; x < width; ++x)
            {
                if (buffer[TECast<size_t>(y) * TECast<size_t>(width) + TECast<size_t>(x)].w > alphaThreshold)
                {
                    if (x < minX) minX = x;
                    if (y < minY) minY = y;
                    if (x > maxX) maxX = x;
                    if (y > maxY) maxY = y;
                }
            }
        }

        if (maxX >= minX && maxY >= minY)
        {
            rect.X = minX;
            rect.Y = minY;
            rect.Width = (maxX - minX) + 1;
            rect.Height = (maxY - minY) + 1;
        }
        return rect;
    }

    // ===== Spritesheet & Tilemap Grid Slicing =====
    static inline TEArray<SpriteGridRect> ComputeGridCells(int32 sheetWidth, int32 sheetHeight, int32 cellWidth,
                                                           int32 cellHeight, int32 paddingX = 0, int32 paddingY = 0)
    {
        TEArray<SpriteGridRect> cells;
        if (sheetWidth <= 0 || sheetHeight <= 0 || cellWidth <= 0 || cellHeight <= 0)
            return cells;

        const int32 stepX = cellWidth + Max(0, paddingX);
        const int32 stepY = cellHeight + Max(0, paddingY);

        for (int32 y = 0; y + cellHeight <= sheetHeight; y += stepY)
        {
            for (int32 x = 0; x + cellWidth <= sheetWidth; x += stepX)
            {
                SpriteGridRect r;
                r.X = x;
                r.Y = y;
                r.Width = cellWidth;
                r.Height = cellHeight;
                cells.Add(r);
            }
        }
        return cells;
    }

    // ===== Default 9-Slice Helpers =====
    static inline SpriteNineSliceMargins ClampNineSlice(const SpriteNineSliceMargins &margins, int32 width,
                                                        int32 height)
    {
        SpriteNineSliceMargins out;
        const int32 maxHalfW = Max(0, width / 2);
        const int32 maxHalfH = Max(0, height / 2);
        out.Left = Clamp(margins.Left, 0, maxHalfW);
        out.Right = Clamp(margins.Right, 0, maxHalfW);
        out.Top = Clamp(margins.Top, 0, maxHalfH);
        out.Bottom = Clamp(margins.Bottom, 0, maxHalfH);
        return out;
    }

    static inline SpriteNineSliceMargins ComputeDefaultNineSlice(int32 width, int32 height, int32 borderPx = 8)
    {
        SpriteNineSliceMargins m;
        m.Left = borderPx;
        m.Right = borderPx;
        m.Top = borderPx;
        m.Bottom = borderPx;
        return ClampNineSlice(m, width, height);
    }

    // ===== Pixel Post-Processing Helpers =====
    static inline void ApplyOutline(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                    const TEVector4 &outlineColor, bool eightWay = false)
    {
        if (width <= 0 || height <= 0 || buffer.Num() < TECast<size_t>(width) * TECast<size_t>(height))
            return;

        TEArray<TEVector4> src = buffer;
        static const int32 kDx8[8] = {-1, 1, 0, 0, -1, 1, -1, 1};
        static const int32 kDy8[8] = {0, 0, -1, 1, -1, -1, 1, 1};
        const int32 dirCount = eightWay ? 8 : 4;

        for (int32 y = 0; y < height; ++y)
        {
            for (int32 x = 0; x < width; ++x)
            {
                const size_t idx = TECast<size_t>(y) * TECast<size_t>(width) + TECast<size_t>(x);
                if (src[idx].w > 0.001f)
                    continue;

                for (int32 d = 0; d < dirCount; ++d)
                {
                    const int32 nx = x + kDx8[d];
                    const int32 ny = y + kDy8[d];
                    if (nx >= 0 && nx < width && ny >= 0 && ny < height)
                    {
                        if (src[TECast<size_t>(ny) * TECast<size_t>(width) + TECast<size_t>(nx)].w > 0.001f)
                        {
                            buffer[idx] = outlineColor;
                            break;
                        }
                    }
                }
            }
        }
    }

    static inline float SampleBayer4x4(int32 x, int32 y)
    {
        static const int32 kBayer[16] = {
            0,  8,  2,  10,
            12, 4,  14, 6,
            3,  11, 1,  9,
            15, 7,  13, 5
        };
        const int32 bx = ((x % 4) + 4) % 4;
        const int32 by = ((y % 4) + 4) % 4;
        return (TECast<float>(kBayer[by * 4 + bx]) + 0.5f) / 16.0f;
    }

    static inline TEVector4 QuantizeToPalette(const TEVector4 &color, const TEArray<TEVector4> &palette)
    {
        if (palette.IsEmpty() || color.w <= 0.001f)
            return color;

        float bestDist = 1e30f;
        TEVector4 best = palette[0];
        for (size_t i = 0; i < palette.Num(); ++i)
        {
            const TEVector4 &p = palette[i];
            const float dr = color.x - p.x;
            const float dg = color.y - p.y;
            const float db = color.z - p.z;
            const float dist = dr * dr + dg * dg + db * db;
            if (dist < bestDist)
            {
                bestDist = dist;
                best = p;
            }
        }
        best.w = color.w;
        return best;
    }

    // ===== Layer Blend Modes (0: Normal, 1: Multiply, 2: Add, 3: Overlay) =====
    static inline TEVector4 BlendPixel(const TEVector4 &dst, const TEVector4 &src, float layerOpacity, int32 blendMode)
    {
        const float sa = Clamp(src.w * layerOpacity, 0.0f, 1.0f);
        if (sa <= 0.001f)
            return dst;

        float br = src.x;
        float bg = src.y;
        float bb = src.z;

        if (dst.w > 0.001f)
        {
            if (blendMode == 1) // Multiply
            {
                br = dst.x * src.x;
                bg = dst.y * src.y;
                bb = dst.z * src.z;
            }
            else if (blendMode == 2) // Add
            {
                br = Clamp(dst.x + src.x, 0.0f, 1.0f);
                bg = Clamp(dst.y + src.y, 0.0f, 1.0f);
                bb = Clamp(dst.z + src.z, 0.0f, 1.0f);
            }
            else if (blendMode == 3) // Overlay
            {
                auto OverlayCh = [](float d, float s) -> float
                {
                    return (d < 0.5f) ? (2.0f * d * s) : (1.0f - 2.0f * (1.0f - d) * (1.0f - s));
                };
                br = Clamp(OverlayCh(dst.x, src.x), 0.0f, 1.0f);
                bg = Clamp(OverlayCh(dst.y, src.y), 0.0f, 1.0f);
                bb = Clamp(OverlayCh(dst.z, src.z), 0.0f, 1.0f);
            }
        }

        const float da = Clamp(dst.w, 0.0f, 1.0f);
        const float outA = sa + da * (1.0f - sa);
        if (outA <= 0.001f)
            return TEVector4(0.0f, 0.0f, 0.0f, 0.0f);

        TEVector4 out;
        out.x = Clamp((br * sa + dst.x * da * (1.0f - sa)) / outA, 0.0f, 1.0f);
        out.y = Clamp((bg * sa + dst.y * da * (1.0f - sa)) / outA, 0.0f, 1.0f);
        out.z = Clamp((bb * sa + dst.z * da * (1.0f - sa)) / outA, 0.0f, 1.0f);
        out.w = outA;
        return out;
    }

    // ===== Cohesive Palette Ramp Generator (Shadow -> Mid -> Highlight) =====
    static inline TEArray<TEVector4> GeneratePaletteRamp(const TEVector4 &baseColor, int32 steps = 5)
    {
        TEArray<TEVector4> ramp;
        steps = Clamp(steps, 3, 9);
        const int32 mid = steps / 2;

        for (int32 i = 0; i < steps; ++i)
        {
            const float t = TECast<float>(i - mid) / TECast<float>(Max(1, mid));
            TEVector4 c = baseColor;
            if (t < 0.0f)
            {
                // Shift toward cool shadow
                const float k = -t;
                c.x = Clamp(baseColor.x * (1.0f - 0.62f * k), 0.0f, 1.0f);
                c.y = Clamp(baseColor.y * (1.0f - 0.56f * k), 0.0f, 1.0f);
                c.z = Clamp(baseColor.z * (1.0f - 0.42f * k) + 0.04f * k, 0.0f, 1.0f);
            }
            else if (t > 0.0f)
            {
                // Shift toward warm highlight
                const float k = t;
                c.x = Clamp(baseColor.x + (1.0f - baseColor.x) * (0.68f * k), 0.0f, 1.0f);
                c.y = Clamp(baseColor.y + (1.0f - baseColor.y) * (0.62f * k), 0.0f, 1.0f);
                c.z = Clamp(baseColor.z + (1.0f - baseColor.z) * (0.48f * k), 0.0f, 1.0f);
            }
            c.w = 1.0f;
            ramp.Add(c);
        }
        return ramp;
    }
};
