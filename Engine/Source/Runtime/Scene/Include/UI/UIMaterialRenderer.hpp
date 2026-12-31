#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "TEColor.hpp"
#include "TimeUITypes.hpp"

struct UIMaterialRenderResult
{
    UITextureID Texture = 0;
    TEVector2 UVMin{0.0f, 0.0f};
    TEVector2 UVMax{1.0f, 1.0f};
    TEColor FallbackColor{1.0f, 1.0f, 1.0f, 1.0f};
    bool FlipY = false;

    bool HasGPUTexture() const { return Texture != 0; }
};

/// Thread-safe pure-engine offscreen UI Material renderer (MD_UI analogue).
/// Render() is safe to call from WidgetThread: it only reads cached UITextureIDs/FallbackColor
/// under a mutex and enqueues missing, resized, or animated material requests.
/// FlushPendingRenders() MUST be called on RenderThread to perform all GPU loads,
/// offscreen Framebuffer allocations/draws, and retired GPU resource destruction.
/// Falls back cleanly to BaseColor tint when running headlessly with no GPU backend.
class TE_API UIMaterialRenderer
{
public:
    /// WidgetThread-safe cache lookup + request enqueue (zero GPU calls).
    static UIMaterialRenderResult Render(const TEString &materialPath, uint32_t targetW, uint32_t targetH,
                                         float elapsedTimeSeconds, const TEColor &tint = TEColor::White(),
                                         float cornerRounding = 4.0f);

    /// RenderThread-only drain of retired GPU objects and pending offscreen material draws.
    /// Returns true if any UI material texture became ready or refreshed and UI should redraw.
    static bool FlushPendingRenders();

    /// Any-thread cache invalidation; GPU objects are retired for destruction on RenderThread.
    static void ClearCaches();
};
