#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "TFunctionLibrary.hpp"

class SpriteTScriptHost;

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

TE_CLASS()
class SpriteEditorUtils : public TFunctionLibrary
{
public:
    GENERATED_BODY(SpriteEditorUtils)

    // ===== Active Script Host Context & Reflection Bootstrap =====
    static void EnsureRegistered();
    static void SetActiveHost(SpriteTScriptHost *host);
    static SpriteTScriptHost *GetActiveHost();

    // ===== RGBA Pixel Buffer & Texture Helpers =====
    static void ClearPixelBuffer(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                 const TEVector4 &color = TEVector4(0.0f, 0.0f, 0.0f, 0.0f));
    static void PackRGBA8(const TEArray<TEVector4> &floatBuffer, TEArray<uint8> &outBytes);
    static SpriteGridRect ComputeAlphaBounds(const TEArray<TEVector4> &buffer, int32 width, int32 height,
                                             float alphaThreshold = 0.001f);

    // ===== Spritesheet & Tilemap Grid Slicing =====
    static TEArray<SpriteGridRect> ComputeGridCells(int32 sheetWidth, int32 sheetHeight, int32 cellWidth,
                                                    int32 cellHeight, int32 paddingX = 0, int32 paddingY = 0);

    // ===== Default 9-Slice Helpers =====
    static SpriteNineSliceMargins ClampNineSlice(const SpriteNineSliceMargins &margins, int32 width, int32 height);
    static SpriteNineSliceMargins ComputeDefaultNineSlice(int32 width, int32 height, int32 borderPx = 8);

    // ===== Pixel Post-Processing Helpers =====
    static void ApplyOutline(TEArray<TEVector4> &buffer, int32 width, int32 height,
                             const TEVector4 &outlineColor, bool eightWay = false);
    static void ApplySelectiveOutline(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                      const TEVector4 &darkColor, float32 tintStrength = 0.65f,
                                      bool eightWay = false);
    static void ApplyRimLight(TEArray<TEVector4> &buffer, int32 width, int32 height,
                              float32 lightX, float32 lightY, const TEVector4 &highlightColor,
                              float32 strength = 0.55f);
    static void ApplyInnerShadow(TEArray<TEVector4> &buffer, int32 width, int32 height,
                                 float32 lightX, float32 lightY, const TEVector4 &shadowColor,
                                 float32 strength = 0.45f);

    // ===== Reflected TScript Function Library (Canvas, Frame, Draw, PostFX, Math) =====
    TE_FUNCTION(Static, Public)
    static void clear(const TEVector4 &color);

    TE_FUNCTION(Static, Public)
    static int32 get_width();

    TE_FUNCTION(Static, Public)
    static int32 get_height();

    TE_FUNCTION(Static, Public)
    static int32 get_frame();

    TE_FUNCTION(Static, Public)
    static int32 get_total_frames();

    TE_FUNCTION(Static, Public)
    static float32 get_frame_progress();

    TE_FUNCTION(Static, Public)
    static float32 get_phase(float32 cycles = 1.0f);

    TE_FUNCTION(Static, Public)
    static void set_active_cell(int32 col, int32 row);

    TE_FUNCTION(Static, Public)
    static void reset_active_cell();

    TE_FUNCTION(Static, Public)
    static void set_pixel(int32 x, int32 y, const TEVector4 &color);

    TE_FUNCTION(Static, Public)
    static TEVector4 get_pixel(int32 x, int32 y);

    TE_FUNCTION(Static, Public)
    static void blend_pixel(int32 x, int32 y, const TEVector4 &color, float32 opacity = 1.0f, int32 mode = 0);

    TE_FUNCTION(Static, Public)
    static void draw_line(int32 x0, int32 y0, int32 x1, int32 y1, const TEVector4 &color, int32 thickness = 1);

    TE_FUNCTION(Static, Public)
    static void draw_rect(int32 x, int32 y, int32 w, int32 h, const TEVector4 &color, bool filled = true);

    TE_FUNCTION(Static, Public)
    static void draw_rounded_rect(int32 x, int32 y, int32 w, int32 h, float32 radius, const TEVector4 &color,
                                  bool filled = true);

    TE_FUNCTION(Static, Public)
    static void draw_circle(float32 cx, float32 cy, float32 r, const TEVector4 &color, bool filled = true);

    TE_FUNCTION(Static, Public)
    static void draw_ellipse(float32 cx, float32 cy, float32 rx, float32 ry, const TEVector4 &color,
                             bool filled = true);

    TE_FUNCTION(Static, Public)
    static void draw_9slice(int32 x, int32 y, int32 w, int32 h, int32 left, int32 right, int32 top, int32 bottom,
                            const TEVector4 &fillColor, const TEVector4 &borderColor);

    TE_FUNCTION(Static, Public)
    static void flood_fill(int32 sx, int32 sy, const TEVector4 &fillColor);

    TE_FUNCTION(Static, Public)
    static void outline(const TEVector4 &outlineColor, bool eightWay = false);

    TE_FUNCTION(Static, Public)
    static void outline_selective(const TEVector4 &darkColor, float32 tintStrength = 0.65f, bool eightWay = false);

    TE_FUNCTION(Static, Public)
    static void apply_rim_light(float32 lightX, float32 lightY, const TEVector4 &highlightColor,
                                float32 strength = 0.55f);

    TE_FUNCTION(Static, Public)
    static void apply_inner_shadow(float32 lightX, float32 lightY, const TEVector4 &shadowColor,
                                   float32 strength = 0.45f);

    TE_FUNCTION(Static, Public)
    static void draw_shaded_rect(int32 x, int32 y, int32 w, int32 h, const TEVector4 &baseColor,
                                 float32 lightX = -0.6f, float32 lightY = -0.75f, bool innerSeam = true);

    TE_FUNCTION(Static, Public)
    static void draw_shaded_rounded_rect(int32 x, int32 y, int32 w, int32 h, float32 radius,
                                         const TEVector4 &baseColor, float32 lightX = -0.6f, float32 lightY = -0.75f,
                                         bool innerSeam = true);

    TE_FUNCTION(Static, Public)
    static void draw_shaded_ellipse(float32 cx, float32 cy, float32 rx, float32 ry, const TEVector4 &baseColor,
                                    float32 lightX = -0.6f, float32 lightY = -0.75f, bool innerSeam = true);

    TE_FUNCTION(Static, Public)
    static void draw_shaded_capsule(float32 x0, float32 y0, float32 x1, float32 y1, float32 r0, float32 r1,
                                    const TEVector4 &baseColor, float32 lightX = -0.6f, float32 lightY = -0.75f,
                                    bool innerSeam = true);

    TE_FUNCTION(Static, Public)
    static void draw_triangle(float32 x0, float32 y0, float32 x1, float32 y1, float32 x2, float32 y2,
                              const TEVector4 &color, bool filled = true);

    TE_FUNCTION(Static, Public)
    static void draw_shaded_quad(float32 x0, float32 y0, float32 x1, float32 y1, float32 x2, float32 y2,
                                 float32 x3, float32 y3, const TEVector4 &baseColor, float32 lightX = -0.6f,
                                 float32 lightY = -0.75f, bool innerSeam = true);

    TE_FUNCTION(Static, Public)
    static void draw_bevel_rect(int32 x, int32 y, int32 w, int32 h, float32 radius, const TEVector4 &fillColor,
                                const TEVector4 &topHighlight, const TEVector4 &bottomShadow,
                                const TEVector4 &borderColor);

    TE_FUNCTION(Static, Public)
    static float32 dither_threshold(int32 x, int32 y);

    TE_FUNCTION(Static, Public)
    static TEVector4 build_ramp_color(const TEVector4 &baseColor, int32 steps, int32 index);

    TE_FUNCTION(Static, Public)
    static TEVector4 rgba(float32 r, float32 g, float32 b, float32 a = 1.0f);

    TE_FUNCTION(Static, Public)
    static float32 hash2d(int32 x, int32 y, int32 seed);

    TE_FUNCTION(Static, Public)
    static float32 clamp(float32 v, float32 minV, float32 maxV);

    TE_FUNCTION(Static, Public)
    static float32 lerp(float32 a, float32 b, float32 t);

    TE_FUNCTION(Static, Public)
    static float32 SampleBayer4x4(int32 x, int32 y);

    TE_FUNCTION(Static, Public)
    static TEVector4 QuantizeToPalette(const TEVector4 &color, const TEArray<TEVector4> &palette);

    TE_FUNCTION(Static, Public)
    static TEVector4 BlendPixel(const TEVector4 &dst, const TEVector4 &src, float32 layerOpacity, int32 blendMode);

    TE_FUNCTION(Static, Public)
    static TEArray<TEVector4> GeneratePaletteRamp(const TEVector4 &baseColor, int32 steps = 5);
};
