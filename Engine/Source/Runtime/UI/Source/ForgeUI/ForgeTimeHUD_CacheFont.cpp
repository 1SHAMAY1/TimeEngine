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
    TEScope<forge::ForgeFont_MSDF> Font;
    uint64_t AtlasTexture = 0;
};

static TEArray<LoadedHUDFontEntry> &GetLoadedHUDFonts()
{
    static TEArray<LoadedHUDFontEntry> s_Fonts;
    return s_Fonts;
}

UIFontHandle TimeHUDFont::LoadFromFile(const TEString &ttfPath, float pixelHeight, uint32_t atlasSize)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    auto *backend = ForgeUIContextAccess::GetRenderBackend();
    if (!ctx || !backend || ttfPath.IsEmpty())
        return UI_DEFAULT_FONT;

    auto &fonts = GetLoadedHUDFonts();
    for (size_t i = 0; i < fonts.Num(); ++i)
    {
        if (fonts[i].Path == ttfPath)
            return fonts[i].Handle;
    }

#if defined(STB_TRUETYPE_H_INCLUDED) || defined(__STB_INCLUDE_STB_TRUETYPE_H__)
    forge::IForgeBackend *nativeBackend = backend->GetNativeBackend();
    if (nativeBackend)
    {
        auto fontObj = CreateScope<forge::ForgeFont_MSDF>();
        const forge::ForgeSTBFontLoadResult res =
            forge::LoadFontFromFileSTB(*fontObj, *nativeBackend, ttfPath.c_str(), pixelHeight, atlasSize);
        if (res.success)
        {
            const UIFontHandle handle = ctx->RegisterFont(fontObj.get());
            LoadedHUDFontEntry entry;
            entry.Handle = handle;
            entry.Path = ttfPath;
            entry.Font = TEMove(fontObj);
            entry.AtlasTexture = res.atlasTexture;
            fonts.Add(TEMove(entry));
            return handle;
        }
    }
#else
    (void)pixelHeight;
    (void)atlasSize;
#endif
    return UI_DEFAULT_FONT;
}

void TimeHUDFont::Unload(UIFontHandle handle)
{
    if (handle == UI_DEFAULT_FONT)
        return;
    auto *backend = ForgeUIContextAccess::GetRenderBackend();
    auto &fonts = GetLoadedHUDFonts();
    for (size_t i = 0; i < fonts.Num(); ++i)
    {
        if (fonts[i].Handle == handle)
        {
            if (backend && fonts[i].AtlasTexture != 0)
                backend->DestroyTexture(fonts[i].AtlasTexture);
            fonts.RemoveAt(i);
            return;
        }
    }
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
    forge::ForgeFont_MSDF *font =
        (handle != UI_DEFAULT_FONT) ? ctx->GetFontByHandle(handle) : &ctx->GetActiveFont();
    if (!font)
        font = &ctx->GetFont();
    return ForgeFromVec2(font->MeasureText(text.c_str(), fontSize));
}

void TimeHUDFont::DrawText(const TEVector2 &pos, const TEString &text, float fontSize, const TEColor &color,
                           UIFontHandle handle)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return;
    forge::ForgeFont_MSDF *font =
        (handle != UI_DEFAULT_FONT) ? ctx->GetFontByHandle(handle) : &ctx->GetActiveFont();
    if (!font)
        font = &ctx->GetFont();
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
