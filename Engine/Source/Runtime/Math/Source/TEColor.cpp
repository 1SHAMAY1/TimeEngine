#include "PreRequisites.h"
#include "TEColor.hpp"
#ifdef TE_SUPPORT_OPENGL
#include "Renderer/OpenGL/TEOpenGLColor.hpp"
#endif
#include "RendererContext.hpp"
#include "MathUtils.hpp"

TEColor::TEColor() : r(0.0f), g(0.0f), b(0.0f), a(1.0f) {}

TEColor::TEColor(float r, float g, float b, float a) : r(r), g(g), b(b), a(a) {}

TEColor::TEColor(const TEVector4 &color) : r(color.x), g(color.y), b(color.z), a(color.w) {}

TEVector4::TEVector4(const TEColor &c) : x(c.r), y(c.g), z(c.b), w(c.a) {}

TEColor &TEColor::operator=(const TEVector4 &color)
{
    r = color.x;
    g = color.y;
    b = color.z;
    a = color.w;
    return *this;
}

TEVector4 TEColor::ToVector4() const { return TEVector4(r, g, b, a); }

const TEColor &TEColor::Red()
{
    switch (RendererContext::GetAPI())
    {
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return TEOpenGLColor::Red;
#endif
    default:
        static TEColor fallback = {1, 0, 0, 1};
        return fallback;
    }
}

const TEColor &TEColor::Green()
{
    switch (RendererContext::GetAPI())
    {
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return TEOpenGLColor::Green;
#endif
    default:
        static TEColor fallback = {0, 1, 0, 1};
        return fallback;
    }
}

const TEColor &TEColor::Blue()
{
    switch (RendererContext::GetAPI())
    {
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return TEOpenGLColor::Blue;
#endif
    default:
        static TEColor fallback = {0, 0, 1, 1};
        return fallback;
    }
}

const TEColor &TEColor::White()
{
    switch (RendererContext::GetAPI())
    {
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return TEOpenGLColor::White;
#endif
    default:
        static TEColor fallback = {1, 1, 1, 1};
        return fallback;
    }
}

const TEColor &TEColor::Black()
{
    switch (RendererContext::GetAPI())
    {
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return TEOpenGLColor::Black;
#endif
    default:
        static TEColor fallback = {0, 0, 0, 1};
        return fallback;
    }
}

const TEColor &TEColor::Transparent()
{
    switch (RendererContext::GetAPI())
    {
#ifdef TE_SUPPORT_OPENGL
    case GraphicsAPI::OpenGL:
        return TEOpenGLColor::Transparent;
#endif
    default:
        static TEColor fallback = {0, 0, 0, 0};
        return fallback;
    }
}

TEColor TEColor::ToLinear(const TEColor &srgb)
{
    float linR = Pow(srgb.r, 2.2f);
    float linG = Pow(srgb.g, 2.2f);
    float linB = Pow(srgb.b, 2.2f);
    return TEColor(linR, linG, linB, srgb.a);
}

TEColor TEColor::FromHex(const TEString &hex)
{
    unsigned int r = 0, g = 0, b = 0, a = 255;

    if (hex.Length() == 7 || hex.Length() == 9)
    {
        r = (unsigned int)::strtoul(hex.Mid(1, 2).c_str(), nullptr, 16);
        g = (unsigned int)::strtoul(hex.Mid(3, 2).c_str(), nullptr, 16);
        b = (unsigned int)::strtoul(hex.Mid(5, 2).c_str(), nullptr, 16);
        if (hex.Length() == 9)
        {
            a = (unsigned int)::strtoul(hex.Mid(7, 2).c_str(), nullptr, 16);
        }
    }

    return TEColor(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}

TEColor TEColor::FromRGBA8(uint8_t r8, uint8_t g8, uint8_t b8, uint8_t a8)
{
    return TEColor(TECast<float>(r8) / 255.0f, TECast<float>(g8) / 255.0f, TECast<float>(b8) / 255.0f,
                   TECast<float>(a8) / 255.0f);
}
