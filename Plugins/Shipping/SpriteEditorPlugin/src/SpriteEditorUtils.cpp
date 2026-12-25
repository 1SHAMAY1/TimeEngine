#include "SpriteEditorUtils.hpp"
#include "Reflection/TEReflection.hpp"
#include "Submodes/SpriteTScriptHost.hpp"

static SpriteTScriptHost *g_ActiveSpriteScriptHost = nullptr;

void SpriteEditorUtils::EnsureRegistered()
{
    auto &reg = TEReflectionRegistry::Get();
    if (reg.FindClass("SpriteEditorUtils") != nullptr)
        return;

    TEClass cls("SpriteEditorUtils", "TFunctionLibrary", sizeof(SpriteEditorUtils), nullptr, TETypeSource::Plugin,
                "SpriteEditorPlugin");
    constexpr uint32_t kStaticFn = TEFunc_ScriptCallable | TEFunc_Static;
    cls.AddMethod(MakeFunctionDesc("clear", &SpriteEditorUtils::clear, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("get_width", &SpriteEditorUtils::get_width, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("get_height", &SpriteEditorUtils::get_height, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("get_frame", &SpriteEditorUtils::get_frame, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("get_total_frames", &SpriteEditorUtils::get_total_frames, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("get_frame_progress", &SpriteEditorUtils::get_frame_progress, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("get_phase", &SpriteEditorUtils::get_phase, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("set_active_cell", &SpriteEditorUtils::set_active_cell, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("reset_active_cell", &SpriteEditorUtils::reset_active_cell, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("set_pixel", &SpriteEditorUtils::set_pixel, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("get_pixel", &SpriteEditorUtils::get_pixel, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("blend_pixel", &SpriteEditorUtils::blend_pixel, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_line", &SpriteEditorUtils::draw_line, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_rect", &SpriteEditorUtils::draw_rect, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_rounded_rect", &SpriteEditorUtils::draw_rounded_rect, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_circle", &SpriteEditorUtils::draw_circle, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_ellipse", &SpriteEditorUtils::draw_ellipse, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_9slice", &SpriteEditorUtils::draw_9slice, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("flood_fill", &SpriteEditorUtils::flood_fill, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("outline", &SpriteEditorUtils::outline, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("outline_selective", &SpriteEditorUtils::outline_selective, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("apply_rim_light", &SpriteEditorUtils::apply_rim_light, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("apply_inner_shadow", &SpriteEditorUtils::apply_inner_shadow, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_shaded_rect", &SpriteEditorUtils::draw_shaded_rect, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_shaded_rounded_rect", &SpriteEditorUtils::draw_shaded_rounded_rect, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_shaded_ellipse", &SpriteEditorUtils::draw_shaded_ellipse, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_shaded_capsule", &SpriteEditorUtils::draw_shaded_capsule, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_triangle", &SpriteEditorUtils::draw_triangle, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_shaded_quad", &SpriteEditorUtils::draw_shaded_quad, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("draw_bevel_rect", &SpriteEditorUtils::draw_bevel_rect, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("dither_threshold", &SpriteEditorUtils::dither_threshold, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("build_ramp_color", &SpriteEditorUtils::build_ramp_color, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("rgba", &SpriteEditorUtils::rgba, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("hash2d", &SpriteEditorUtils::hash2d, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("clamp", &SpriteEditorUtils::clamp, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("lerp", &SpriteEditorUtils::lerp, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("SampleBayer4x4", &SpriteEditorUtils::SampleBayer4x4, kStaticFn));
    cls.AddMethod(MakeFunctionDesc("BlendPixel", &SpriteEditorUtils::BlendPixel, kStaticFn));
    reg.RegisterType(cls);
}

void SpriteEditorUtils::SetActiveHost(SpriteTScriptHost *host) { g_ActiveSpriteScriptHost = host; }
SpriteTScriptHost *SpriteEditorUtils::GetActiveHost() { return g_ActiveSpriteScriptHost; }

void SpriteEditorUtils::ClearPixelBuffer(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                         const TEVector4 &color)
{
    if (width <= 0 || height <= 0)
        return;

    const size_t required = TECast<size_t>(width) * TECast<size_t>(height);
    if (buffer.Num() != required)
        buffer.Resize(required, color);

    for (size_t i = 0; i < buffer.Num(); ++i)
        buffer[i] = color;
}

void SpriteEditorUtils::PackRGBA8(const TEArray<TEVector4> &floatBuffer, TEArray<uint8> &outBytes)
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

SpriteGridRect SpriteEditorUtils::ComputeAlphaBounds(const TEArray<TEVector4> &buffer, int32 width, int32 height,
                                                     float alphaThreshold)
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

TEArray<SpriteGridRect> SpriteEditorUtils::ComputeGridCells(int32 sheetWidth, int32 sheetHeight, int32 cellWidth,
                                                            int32 cellHeight, int32 paddingX, int32 paddingY)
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

SpriteNineSliceMargins SpriteEditorUtils::ClampNineSlice(const SpriteNineSliceMargins &margins, int32 width,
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

SpriteNineSliceMargins SpriteEditorUtils::ComputeDefaultNineSlice(int32 width, int32 height, int32 borderPx)
{
    SpriteNineSliceMargins m;
    m.Left = borderPx;
    m.Right = borderPx;
    m.Top = borderPx;
    m.Bottom = borderPx;
    return ClampNineSlice(m, width, height);
}

void SpriteEditorUtils::ApplyOutline(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                     const TEVector4 &outlineColor, bool eightWay)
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

void SpriteEditorUtils::ApplySelectiveOutline(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                              const TEVector4 &darkColor, float32 tintStrength, bool eightWay)
{
    if (width <= 0 || height <= 0 || buffer.Num() < TECast<size_t>(width) * TECast<size_t>(height))
        return;

    TEArray<TEVector4> src = buffer;
    static const int32 kDx8[8] = {-1, 1, 0, 0, -1, 1, -1, 1};
    static const int32 kDy8[8] = {0, 0, -1, 1, -1, -1, 1, 1};
    const int32 dirCount = eightWay ? 8 : 4;
    const float32 t = Clamp(tintStrength, 0.0f, 1.0f);

    for (int32 y = 0; y < height; ++y)
    {
        for (int32 x = 0; x < width; ++x)
        {
            const size_t idx = TECast<size_t>(y) * TECast<size_t>(width) + TECast<size_t>(x);
            if (src[idx].w > 0.001f)
                continue;

            TEVector4 accum(0.0f, 0.0f, 0.0f, 0.0f);
            int32 hits = 0;
            for (int32 d = 0; d < dirCount; ++d)
            {
                const int32 nx = x + kDx8[d];
                const int32 ny = y + kDy8[d];
                if (nx >= 0 && nx < width && ny >= 0 && ny < height)
                {
                    const TEVector4 &nc = src[TECast<size_t>(ny) * TECast<size_t>(width) + TECast<size_t>(nx)];
                    if (nc.w > 0.001f)
                    {
                        accum.x += nc.x;
                        accum.y += nc.y;
                        accum.z += nc.z;
                        ++hits;
                    }
                }
            }

            if (hits > 0)
            {
                const float32 inv = 1.0f / TECast<float32>(hits);
                const float32 dr = accum.x * inv * 0.28f;
                const float32 dg = accum.y * inv * 0.26f;
                const float32 db = accum.z * inv * 0.34f;
                buffer[idx] = TEVector4(
                    Clamp(dr + (darkColor.x - dr) * t, 0.0f, 1.0f),
                    Clamp(dg + (darkColor.y - dg) * t, 0.0f, 1.0f),
                    Clamp(db + (darkColor.z - db) * t, 0.0f, 1.0f),
                    Clamp(darkColor.w, 0.0f, 1.0f));
            }
        }
    }
}

void SpriteEditorUtils::ApplyRimLight(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                      float32 lightX, float32 lightY, const TEVector4 &highlightColor,
                                      float32 strength)
{
    if (width <= 0 || height <= 0 || buffer.Num() < TECast<size_t>(width) * TECast<size_t>(height))
        return;

    const float32 s = Clamp(strength, 0.0f, 1.0f);
    const int32 stepX = (lightX > 0.25f) ? 1 : ((lightX < -0.25f) ? -1 : 0);
    const int32 stepY = (lightY > 0.25f) ? 1 : ((lightY < -0.25f) ? -1 : -1);
    TEArray<TEVector4> src = buffer;

    for (int32 y = 0; y < height; ++y)
    {
        for (int32 x = 0; x < width; ++x)
        {
            const size_t idx = TECast<size_t>(y) * TECast<size_t>(width) + TECast<size_t>(x);
            const TEVector4 &c = src[idx];
            if (c.w <= 0.001f)
                continue;

            const int32 nx = x + stepX;
            const int32 ny = y + stepY;
            bool exposed = (nx < 0 || nx >= width || ny < 0 || ny >= height);
            if (!exposed)
            {
                const TEVector4 &nc = src[TECast<size_t>(ny) * TECast<size_t>(width) + TECast<size_t>(nx)];
                exposed = (nc.w <= 0.001f);
            }

            if (exposed)
            {
                buffer[idx] = TEVector4(
                    Clamp(c.x + (highlightColor.x - c.x) * s, 0.0f, 1.0f),
                    Clamp(c.y + (highlightColor.y - c.y) * s, 0.0f, 1.0f),
                    Clamp(c.z + (highlightColor.z - c.z) * s, 0.0f, 1.0f),
                    c.w);
            }
        }
    }
}

void SpriteEditorUtils::ApplyInnerShadow(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                         float32 lightX, float32 lightY, const TEVector4 &shadowColor,
                                         float32 strength)
{
    ApplyRimLight(buffer, width, height, -lightX, -lightY, shadowColor, strength);
}

float SpriteEditorUtils::SampleBayer4x4(int32 x, int32 y)
{
    static const int32 kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    const int32 bx = ((x % 4) + 4) % 4;
    const int32 by = ((y % 4) + 4) % 4;
    return (TECast<float>(kBayer[by * 4 + bx]) + 0.5f) / 16.0f;
}

TEVector4 SpriteEditorUtils::QuantizeToPalette(const TEVector4 &color, const TEArray<TEVector4> &palette)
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

TEVector4 SpriteEditorUtils::BlendPixel(const TEVector4 &dst, const TEVector4 &src, float layerOpacity, int32 blendMode)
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
            { return (d < 0.5f) ? (2.0f * d * s) : (1.0f - 2.0f * (1.0f - d) * (1.0f - s)); };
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

TEArray<TEVector4> SpriteEditorUtils::GeneratePaletteRamp(const TEVector4 &baseColor, int32 steps)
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
            const float k = -t;
            c.x = Clamp(baseColor.x * (1.0f - 0.62f * k), 0.0f, 1.0f);
            c.y = Clamp(baseColor.y * (1.0f - 0.56f * k), 0.0f, 1.0f);
            c.z = Clamp(baseColor.z * (1.0f - 0.42f * k) + 0.04f * k, 0.0f, 1.0f);
        }
        else if (t > 0.0f)
        {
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

// ===== Reflected TScript Function Library Implementations =====
void SpriteEditorUtils::clear(const TEVector4 &color)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->Clear(color);
}

int32 SpriteEditorUtils::get_width()
{
    return g_ActiveSpriteScriptHost ? g_ActiveSpriteScriptHost->GetWidth() : 0;
}

int32 SpriteEditorUtils::get_height()
{
    return g_ActiveSpriteScriptHost ? g_ActiveSpriteScriptHost->GetHeight() : 0;
}

int32 SpriteEditorUtils::get_frame()
{
    return g_ActiveSpriteScriptHost ? g_ActiveSpriteScriptHost->GetFrame() : 0;
}

int32 SpriteEditorUtils::get_total_frames()
{
    return g_ActiveSpriteScriptHost ? g_ActiveSpriteScriptHost->GetTotalFrames() : 1;
}

float32 SpriteEditorUtils::get_frame_progress()
{
    if (!g_ActiveSpriteScriptHost)
        return 0.0f;
    const int32 total = g_ActiveSpriteScriptHost->GetTotalFrames();
    if (total <= 1)
        return 0.0f;
    return TECast<float32>(g_ActiveSpriteScriptHost->GetFrame()) / TECast<float32>(total - 1);
}

float32 SpriteEditorUtils::get_phase(float32 cycles)
{
    if (!g_ActiveSpriteScriptHost)
        return 0.0f;
    const int32 total = g_ActiveSpriteScriptHost->GetTotalFrames();
    if (total <= 0)
        return 0.0f;
    const float32 ang = 6.2831853f * cycles *
                        (TECast<float32>(g_ActiveSpriteScriptHost->GetFrame()) / TECast<float32>(total));
    return Sin(ang);
}

void SpriteEditorUtils::set_active_cell(int32 col, int32 row)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->SetActiveCell(col, row);
}

void SpriteEditorUtils::reset_active_cell()
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->ResetActiveCell();
}

void SpriteEditorUtils::set_pixel(int32 x, int32 y, const TEVector4 &color)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->SetPixel(x, y, color);
}

TEVector4 SpriteEditorUtils::get_pixel(int32 x, int32 y)
{
    return g_ActiveSpriteScriptHost ? g_ActiveSpriteScriptHost->GetPixel(x, y) : TEVector4(0, 0, 0, 0);
}

void SpriteEditorUtils::blend_pixel(int32 x, int32 y, const TEVector4 &color, float32 opacity, int32 mode)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->BlendPixelAt(x, y, color, opacity, mode);
}

void SpriteEditorUtils::draw_line(int32 x0, int32 y0, int32 x1, int32 y1, const TEVector4 &color, int32 thickness)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawLine(x0, y0, x1, y1, color, Max(1, thickness));
}

void SpriteEditorUtils::draw_rect(int32 x, int32 y, int32 w, int32 h, const TEVector4 &color, bool filled)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawRect(x, y, w, h, color, filled);
}

void SpriteEditorUtils::draw_rounded_rect(int32 x, int32 y, int32 w, int32 h, float32 radius, const TEVector4 &color,
                                          bool filled)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawRoundedRect(x, y, w, h, radius, color, filled);
}

void SpriteEditorUtils::draw_circle(float32 cx, float32 cy, float32 r, const TEVector4 &color, bool filled)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawEllipse(cx, cy, r, r, color, filled);
}

void SpriteEditorUtils::draw_ellipse(float32 cx, float32 cy, float32 rx, float32 ry, const TEVector4 &color,
                                     bool filled)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawEllipse(cx, cy, rx, ry, color, filled);
}

void SpriteEditorUtils::draw_9slice(int32 x, int32 y, int32 w, int32 h, int32 left, int32 right, int32 top,
                                    int32 bottom, const TEVector4 &fillColor, const TEVector4 &borderColor)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawNineSlice(x, y, w, h, left, right, top, bottom, fillColor, borderColor);
}

void SpriteEditorUtils::flood_fill(int32 sx, int32 sy, const TEVector4 &fillColor)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->FloodFill(sx, sy, fillColor);
}

void SpriteEditorUtils::outline(const TEVector4 &outlineColor, bool eightWay)
{
    if (g_ActiveSpriteScriptHost)
    {
        ApplyOutline(g_ActiveSpriteScriptHost->GetPixelBufferMutable(),
                     g_ActiveSpriteScriptHost->GetBufferWidth(),
                     g_ActiveSpriteScriptHost->GetBufferHeight(), outlineColor, eightWay);
    }
}

void SpriteEditorUtils::outline_selective(const TEVector4 &darkColor, float32 tintStrength, bool eightWay)
{
    if (g_ActiveSpriteScriptHost)
    {
        ApplySelectiveOutline(g_ActiveSpriteScriptHost->GetPixelBufferMutable(),
                              g_ActiveSpriteScriptHost->GetBufferWidth(),
                              g_ActiveSpriteScriptHost->GetBufferHeight(), darkColor, tintStrength, eightWay);
    }
}

void SpriteEditorUtils::apply_rim_light(float32 lightX, float32 lightY, const TEVector4 &highlightColor,
                                        float32 strength)
{
    if (g_ActiveSpriteScriptHost)
    {
        ApplyRimLight(g_ActiveSpriteScriptHost->GetPixelBufferMutable(),
                      g_ActiveSpriteScriptHost->GetBufferWidth(),
                      g_ActiveSpriteScriptHost->GetBufferHeight(), lightX, lightY, highlightColor, strength);
    }
}

void SpriteEditorUtils::apply_inner_shadow(float32 lightX, float32 lightY, const TEVector4 &shadowColor,
                                           float32 strength)
{
    if (g_ActiveSpriteScriptHost)
    {
        ApplyInnerShadow(g_ActiveSpriteScriptHost->GetPixelBufferMutable(),
                         g_ActiveSpriteScriptHost->GetBufferWidth(),
                         g_ActiveSpriteScriptHost->GetBufferHeight(), lightX, lightY, shadowColor, strength);
    }
}

void SpriteEditorUtils::draw_shaded_rect(int32 x, int32 y, int32 w, int32 h, const TEVector4 &baseColor,
                                         float32 lightX, float32 lightY, bool innerSeam)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawShadedRect(x, y, w, h, baseColor, lightX, lightY, innerSeam);
}

void SpriteEditorUtils::draw_shaded_rounded_rect(int32 x, int32 y, int32 w, int32 h, float32 radius,
                                                 const TEVector4 &baseColor, float32 lightX, float32 lightY,
                                                 bool innerSeam)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawShadedRoundedRect(x, y, w, h, radius, baseColor, lightX, lightY, innerSeam);
}

void SpriteEditorUtils::draw_shaded_ellipse(float32 cx, float32 cy, float32 rx, float32 ry, const TEVector4 &baseColor,
                                            float32 lightX, float32 lightY, bool innerSeam)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawShadedEllipse(cx, cy, rx, ry, baseColor, lightX, lightY, innerSeam);
}

void SpriteEditorUtils::draw_shaded_capsule(float32 x0, float32 y0, float32 x1, float32 y1, float32 r0, float32 r1,
                                            const TEVector4 &baseColor, float32 lightX, float32 lightY, bool innerSeam)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawShadedCapsule(x0, y0, x1, y1, r0, r1, baseColor, lightX, lightY, innerSeam);
}

void SpriteEditorUtils::draw_triangle(float32 x0, float32 y0, float32 x1, float32 y1, float32 x2, float32 y2,
                                      const TEVector4 &color, bool filled)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawTriangle(x0, y0, x1, y1, x2, y2, color, filled);
}

void SpriteEditorUtils::draw_shaded_quad(float32 x0, float32 y0, float32 x1, float32 y1, float32 x2, float32 y2,
                                         float32 x3, float32 y3, const TEVector4 &baseColor, float32 lightX,
                                         float32 lightY, bool innerSeam)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawShadedQuad(x0, y0, x1, y1, x2, y2, x3, y3, baseColor, lightX, lightY, innerSeam);
}

void SpriteEditorUtils::draw_bevel_rect(int32 x, int32 y, int32 w, int32 h, float32 radius, const TEVector4 &fillColor,
                                        const TEVector4 &topHighlight, const TEVector4 &bottomShadow,
                                        const TEVector4 &borderColor)
{
    if (g_ActiveSpriteScriptHost)
        g_ActiveSpriteScriptHost->DrawBevelRect(x, y, w, h, radius, fillColor, topHighlight, bottomShadow, borderColor);
}

float32 SpriteEditorUtils::dither_threshold(int32 x, int32 y) { return SampleBayer4x4(x, y); }

TEVector4 SpriteEditorUtils::build_ramp_color(const TEVector4 &baseColor, int32 steps, int32 index)
{
    TEArray<TEVector4> ramp = GeneratePaletteRamp(baseColor, steps);
    if (ramp.IsEmpty())
        return TEVector4(1, 1, 1, 1);
    const int32 idx = Clamp(index, 0, TECast<int32>(ramp.Num()) - 1);
    return ramp[TECast<size_t>(idx)];
}

TEVector4 SpriteEditorUtils::rgba(float32 r, float32 g, float32 b, float32 a) { return TEVector4(r, g, b, a); }

float32 SpriteEditorUtils::hash2d(int32 x, int32 y, int32 seed)
{
    uint32 h = TECast<uint32>(x * 374761393 + y * 668265263 + seed * 1442695041);
    h = (h ^ (h >> 13)) * 1274126177u;
    h = h ^ (h >> 16);
    return TECast<float32>(h & 0x00FFFFFFu) / TECast<float32>(0x01000000u);
}

float32 SpriteEditorUtils::clamp(float32 v, float32 minV, float32 maxV) { return Clamp(v, minV, maxV); }

float32 SpriteEditorUtils::lerp(float32 a, float32 b, float32 t) { return a + (b - a) * t; }
