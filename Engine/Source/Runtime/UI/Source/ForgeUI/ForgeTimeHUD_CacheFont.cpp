#include "PreRequisites.h"
#include "TimeHUD.hpp"
#include "ForgeUIContextAccess.hpp"

#include <ForgeUI/Render/ForgeDrawCache.h>
#include <ForgeUI/Font/ForgeFont_STB.h>

// =============================================================================
// TimeHUDCache (Retained Static-HUD Subtree Geometry Cache)
// =============================================================================
struct TimeHUDCache::Impl
{
    forge::ForgeDrawCache Cache;
};

TimeHUDCache::TimeHUDCache() : m_Impl(CreateScope<Impl>()) {}
TimeHUDCache::~TimeHUDCache() = default;

bool TimeHUDCache::BeginRegion(uint64_t regionId, uint64_t contentHash)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    return m_Impl->Cache.BeginRegion(regionId, contentHash, ctx->GetDrawList(), ctx->FrameIndex());
}

void TimeHUDCache::EndRegion()
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        m_Impl->Cache.EndRegion(ctx->GetDrawList());
}

void TimeHUDCache::Invalidate(uint64_t regionId) { m_Impl->Cache.Invalidate(regionId); }
void TimeHUDCache::InvalidateAll() { m_Impl->Cache.InvalidateAll(); }
uint32_t TimeHUDCache::GetHitCount() const { return m_Impl->Cache.GetHitCount(); }
uint32_t TimeHUDCache::GetMissCount() const { return m_Impl->Cache.GetMissCount(); }
void TimeHUDCache::ResetStats() { m_Impl->Cache.ResetStats(); }

// =============================================================================
// TimeHUDFont (Embedded MSDF Inter + Opt-In Runtime TTF/OTF Font Registry)
// =============================================================================
struct LoadedHUDFontEntry
{
    UIFontHandle Handle = UI_DEFAULT_FONT;
    TEString Path;
    int32_t PixelHeight = 16;
    TEScope<forge::ForgeFont_MSDF> Font;
    uint64_t AtlasTexture = 0;
};

static int32_t QuantizeHUDFontHeight(float pixelHeight)
{
    const float clamped = (pixelHeight < 6.0f) ? 6.0f : pixelHeight;
    return static_cast<int32_t>(clamped + 0.5f);
}

static TEMutex &GetLoadedHUDFontsMutex()
{
    static TEMutex s_Mutex;
    return s_Mutex;
}

static TEArray<LoadedHUDFontEntry> &GetLoadedHUDFonts()
{
    static TEArray<LoadedHUDFontEntry> s_Fonts;
    return s_Fonts;
}

// RenderThread-only: uploads STB-baked font atlas via backend->CreateTexture and registers font on ForgeContext.
UIFontHandle TimeHUDFont::LoadFromFile(const TEString &ttfPath, float pixelHeight, uint32_t atlasSize)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    auto *backend = ForgeUIContextAccess::GetRenderBackend();
    if (!ctx || !backend || ttfPath.IsEmpty())
        return UI_DEFAULT_FONT;

    const int32_t quantizedPx = QuantizeHUDFontHeight(pixelHeight);
    {
        TELockGuard<TEMutex> lock(GetLoadedHUDFontsMutex());
        auto &fonts = GetLoadedHUDFonts();
        for (size_t i = 0; i < fonts.Num(); ++i)
        {
            if (fonts[i].Path == ttfPath && fonts[i].PixelHeight == quantizedPx)
                return fonts[i].Handle;
        }
    }

#if defined(STB_TRUETYPE_H_INCLUDED) || defined(__STB_INCLUDE_STB_TRUETYPE_H__)
    forge::IForgeBackend *nativeBackend = backend->GetNativeBackend();
    if (nativeBackend)
    {
        auto fontObj = CreateScope<forge::ForgeFont_MSDF>();
        const forge::ForgeSTBFontLoadResult res = forge::LoadFontFromFileSTB(
            *fontObj, *nativeBackend, ttfPath.c_str(), static_cast<float>(quantizedPx), atlasSize);
        if (res.success)
        {
            const UIFontHandle handle = ctx->RegisterFont(fontObj.get());
            LoadedHUDFontEntry entry;
            entry.Handle = handle;
            entry.Path = ttfPath;
            entry.PixelHeight = quantizedPx;
            entry.Font = TEMove(fontObj);
            entry.AtlasTexture = res.atlasTexture;
            TELockGuard<TEMutex> lock(GetLoadedHUDFontsMutex());
            GetLoadedHUDFonts().Add(TEMove(entry));
            return handle;
        }
    }
#else
    (void)atlasSize;
#endif
    return UI_DEFAULT_FONT;
}

// RenderThread-only: destroys GPU atlas texture.
void TimeHUDFont::Unload(UIFontHandle handle)
{
    if (handle == UI_DEFAULT_FONT)
        return;
    auto *backend = ForgeUIContextAccess::GetRenderBackend();
    uint64_t atlasTex = 0;
    {
        TELockGuard<TEMutex> lock(GetLoadedHUDFontsMutex());
        auto &fonts = GetLoadedHUDFonts();
        for (size_t i = 0; i < fonts.Num(); ++i)
        {
            if (fonts[i].Handle == handle)
            {
                atlasTex = fonts[i].AtlasTexture;
                fonts.RemoveAt(i);
                break;
            }
        }
    }
    if (backend && atlasTex != 0)
        backend->DestroyTexture(atlasTex);
}

void TimeHUDFont::Push(UIFontHandle handle)
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->PushFont(handle);
}

void TimeHUDFont::Pop()
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->PopFont();
}

UIFontHandle TimeHUDFont::Current()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->GetCurrentFont() : UI_DEFAULT_FONT;
}

TEVector2 TimeHUDFont::MeasureText(const TEString &text, float fontSize, UIFontHandle handle)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return TEVector2(0.0f, fontSize);
    forge::ForgeFont_MSDF *font = (handle != UI_DEFAULT_FONT) ? ctx->GetFontByHandle(handle) : &ctx->GetActiveFont();
    if (!font)
        font = &ctx->GetFont();
    return ForgeFromVec2(font->MeasureText(text.c_str(), fontSize));
}

static uint32_t DecodeHUDUTF8(const char *&ptr)
{
    const uint8_t c0 = static_cast<uint8_t>(*ptr++);
    if (c0 < 0x80u)
        return c0;
    if ((c0 & 0xE0u) == 0xC0u && (*ptr != '\0'))
    {
        const uint8_t c1 = static_cast<uint8_t>(*ptr++);
        return ((static_cast<uint32_t>(c0 & 0x1Fu) << 6) | static_cast<uint32_t>(c1 & 0x3Fu));
    }
    if ((c0 & 0xF0u) == 0xE0u && ptr[0] != '\0' && ptr[1] != '\0')
    {
        const uint8_t c1 = static_cast<uint8_t>(*ptr++);
        const uint8_t c2 = static_cast<uint8_t>(*ptr++);
        return ((static_cast<uint32_t>(c0 & 0x0Fu) << 12) | (static_cast<uint32_t>(c1 & 0x3Fu) << 6) |
                static_cast<uint32_t>(c2 & 0x3Fu));
    }
    if ((c0 & 0xF8u) == 0xF0u && ptr[0] != '\0' && ptr[1] != '\0' && ptr[2] != '\0')
    {
        const uint8_t c1 = static_cast<uint8_t>(*ptr++);
        const uint8_t c2 = static_cast<uint8_t>(*ptr++);
        const uint8_t c3 = static_cast<uint8_t>(*ptr++);
        return ((static_cast<uint32_t>(c0 & 0x07u) << 18) | (static_cast<uint32_t>(c1 & 0x3Fu) << 12) |
                (static_cast<uint32_t>(c2 & 0x3Fu) << 6) | static_cast<uint32_t>(c3 & 0x3Fu));
    }
    return static_cast<uint32_t>('?');
}

void TimeHUDFont::DrawText(const TEVector2 &pos, const TEString &text, float fontSize, const TEColor &color,
                           UIFontHandle handle)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx || text.IsEmpty())
        return;
    forge::ForgeFont_MSDF *font = (handle != UI_DEFAULT_FONT) ? ctx->GetFontByHandle(handle) : &ctx->GetActiveFont();
    if (!font)
        font = &ctx->GetFont();

    // Non-MSDF fonts (STB-baked RGBA8 alpha atlases) cannot go through ForgePipelineType::Text
    // because DX11/Vulkan backends hardcode textMode=1 (MSDF), turning white RGB into solid blocks.
    // Route them through AddTexturedQuad so alpha blends sharply on every graphics backend.
    if (!font->IsMSDF())
    {
        const uint64_t atlasTex = font->GetAtlasTextureHandle();
        if (atlasTex != 0)
        {
            forge::ForgeDrawList &dl = ctx->GetDrawList();
            const uint32_t colU32 = ForgeToColorU32(color);
            const float scale = fontSize / forge::kDefaultFontBaseEm;
            const float lineStep = font->GetLineHeight() * scale;
            const float ascent = font->GetAscent();
            const float baseOriginX = Floor(pos.x + 0.5f);
            float curX = baseOriginX;
            float curY = Floor(pos.y + 0.5f);

            const char *ptr = text.c_str();
            while (*ptr)
            {
                if (*ptr == '\n')
                {
                    curX = baseOriginX;
                    curY = Floor(curY + lineStep + 0.5f);
                    ++ptr;
                    continue;
                }
                const uint32_t cp = DecodeHUDUTF8(ptr);
                forge::ForgeGlyphMetrics gm{};
                if (font->GetGlyphMetrics(cp, &gm))
                {
                    if (cp != ' ' && gm.width > 0.0f && gm.height > 0.0f)
                    {
                        const forge::ForgeVec2 minPos(curX + gm.bearingX * scale,
                                                      curY + (ascent - gm.bearingY) * scale);
                        const forge::ForgeVec2 maxPos(minPos.x + gm.width * scale, minPos.y + gm.height * scale);
                        const forge::ForgeVec2 uvMin(gm.uvMinX, gm.uvMinY);
                        const forge::ForgeVec2 uvMax(gm.uvMaxX, gm.uvMaxY);
                        dl.AddTexturedQuad(minPos, maxPos, uvMin, uvMax, atlasTex, colU32);
                    }
                    curX += gm.advanceX * scale;
                }
                else
                {
                    curX += 7.0f * scale;
                }
            }
            return;
        }
    }

    font->AppendTextToDrawList(&ctx->GetDrawList(), text.c_str(), ForgeToVec2(pos), fontSize, ForgeToColorU32(color));
}

// =============================================================================
// TimeHUDNineSlice (9-Slice Skin Rendering for Gameplay UI)
// =============================================================================
void TimeHUDNineSlice::Draw(const UINineSlice &slice, const UIRect &bounds)
{
    if (!slice.IsValid())
        return;
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return;
    ctx->GetDrawList().AddNineSlice(
        forge::ForgeVec2(bounds.X, bounds.Y), forge::ForgeVec2(bounds.X + bounds.W, bounds.Y + bounds.H),
        forge::ForgeVec4(slice.BorderPx.x, slice.BorderPx.y, slice.BorderPx.z, slice.BorderPx.w),
        ForgeToVec2(slice.UVMin), ForgeToVec2(slice.UVMax),
        forge::ForgeVec4(slice.BorderUV.x, slice.BorderUV.y, slice.BorderUV.z, slice.BorderUV.w), slice.Texture,
        ForgeToColorU32(slice.Tint));
}

void TimeHUDNineSlice::Draw(UITextureID texture, const UIRect &bounds, const TEVector4 &borderPx,
                            const TEVector2 &texSize, const TEColor &tint)
{
    if (texture == 0)
        return;
    const float invW = texSize.x > 0.0f ? (1.0f / texSize.x) : 0.0f;
    const float invH = texSize.y > 0.0f ? (1.0f / texSize.y) : 0.0f;
    UINineSlice slice;
    slice.Texture = texture;
    slice.BorderPx = borderPx;
    slice.BorderUV = TEVector4(borderPx.x * invW, borderPx.y * invH, borderPx.z * invW, borderPx.w * invH);
    slice.Tint = tint;
    Draw(slice, bounds);
}
