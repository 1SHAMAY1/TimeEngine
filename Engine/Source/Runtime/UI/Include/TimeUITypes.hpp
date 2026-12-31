#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "MathUtils.hpp"
#include "TEColor.hpp"

using UITextureID = uint64_t;
using UIFontHandle = uint32_t;
using UISignalID = uint64_t;
using UIViewportID = uint32_t;

inline constexpr UIViewportID UI_MAIN_VIEWPORT_ID = 0u;
inline constexpr UIFontHandle UI_DEFAULT_FONT = 0u;

using TimeGUITextureID = UITextureID;
using TimeGUIFontHandle = UIFontHandle;
using TimeGUISignalID = UISignalID;

enum class UIDimensionKind : uint8_t
{
    Px = 0,
    Percent = 1,
    Fit = 2,
    Grow = 3
};

struct TE_API UIDimension
{
    UIDimensionKind Kind = UIDimensionKind::Fit;
    float Value = 0.0f;

    static UIDimension Px(float px) { return {UIDimensionKind::Px, px}; }
    static UIDimension Percent(float pct) { return {UIDimensionKind::Percent, pct}; }
    static UIDimension Fit() { return {UIDimensionKind::Fit, 0.0f}; }
    static UIDimension Grow(float weight = 1.0f) { return {UIDimensionKind::Grow, weight}; }
};

using TimeGUIDimensionKind = UIDimensionKind;
using TimeGUIDimension = UIDimension;

enum class UILabelPlacement : uint8_t
{
    Right = 0,
    Above = 1,
    Left = 2,
    None = 3
};

using TimeGUILabelPlacement = UILabelPlacement;

enum class UIAlign : uint8_t
{
    Start = 0,
    Center = 1,
    End = 2,
    Stretch = 3
};

enum class UISplitDir : uint8_t
{
    None = 0,
    Left = 1,
    Right = 2,
    Up = 3,
    Down = 4
};

using TimeGUISplitDir = UISplitDir;

enum class UIDockZone : uint8_t
{
    None = 0,
    Center = 1,
    Left = 2,
    Right = 3,
    Top = 4,
    Bottom = 5
};

using TimeGUIDockDropZone = UIDockZone;

enum class UISliderLayout : uint8_t
{
    Overlay = 0,
    LabelLeft = 1,
    LabelRight = 2,
    LabelAbove = 3,
    Bare = 4
};

enum class UISliderThumbShape : uint8_t
{
    Pill = 0,
    Circle = 1,
    Rect = 2,
    Image = 3
};

enum class UIButtonContentAlign : uint8_t
{
    Center = 0,
    Left = 1,
    Right = 2
};

enum class UIProgressTextMode : uint8_t
{
    None = 0,
    Overlay = 1,
    Right = 2,
    Left = 3
};

enum class UIScrollbarMode : uint8_t
{
    AutoHide = 0,
    AlwaysShow = 1,
    Hidden = 2
};

enum class UITabBarPlacement : uint8_t
{
    Top = 0,
    Bottom = 1,
    Left = 2,
    Right = 3
};

enum class UIWindowFlags : uint8_t
{
    None = 0,
    NoClose = 1u << 0,
    NoCollapse = 1u << 1,
    NoResize = 1u << 2,
    NoTitleBar = 1u << 3
};

inline constexpr UIWindowFlags operator|(UIWindowFlags a, UIWindowFlags b) noexcept
{
    return static_cast<UIWindowFlags>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

inline constexpr UIWindowFlags operator&(UIWindowFlags a, UIWindowFlags b) noexcept
{
    return static_cast<UIWindowFlags>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

inline constexpr UIWindowFlags &operator|=(UIWindowFlags &a, UIWindowFlags b) noexcept
{
    a = a | b;
    return a;
}

inline constexpr bool UIHasWindowFlag(UIWindowFlags flags, UIWindowFlags flag) noexcept
{
    return (static_cast<uint8_t>(flags) & static_cast<uint8_t>(flag)) != 0;
}

enum class UIRowFlags : uint8_t
{
    None = 0,
    Wrap = 1u << 0,
    Shrink = 1u << 1
};

inline constexpr UIRowFlags operator|(UIRowFlags a, UIRowFlags b) noexcept
{
    return static_cast<UIRowFlags>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

inline constexpr UIRowFlags operator&(UIRowFlags a, UIRowFlags b) noexcept
{
    return static_cast<UIRowFlags>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

inline constexpr UIRowFlags &operator|=(UIRowFlags &a, UIRowFlags b) noexcept
{
    a = a | b;
    return a;
}

inline constexpr bool UIHasRowFlag(UIRowFlags flags, UIRowFlags flag) noexcept
{
    return (static_cast<uint8_t>(flags) & static_cast<uint8_t>(flag)) != 0;
}

struct TE_API UIRect
{
    float X = 0.0f;
    float Y = 0.0f;
    float W = 0.0f;
    float H = 0.0f;

    bool Contains(const TEVector2 &pt) const
    {
        return pt.x >= X && pt.y >= Y && pt.x <= (X + W) && pt.y <= (Y + H);
    }

    operator TEVector4() const { return TEVector4(X, Y, W, H); }
};

using TimeGUIRect = UIRect;

struct TE_API UICornerRadius
{
    float TopLeft = 0.0f;
    float TopRight = 0.0f;
    float BottomRight = 0.0f;
    float BottomLeft = 0.0f;

    static UICornerRadius Uniform(float r) { return {r, r, r, r}; }
};

struct TE_API UIEdgeInsets
{
    float Left = 0.0f;
    float Top = 0.0f;
    float Right = 0.0f;
    float Bottom = 0.0f;

    static UIEdgeInsets All(float v) { return {v, v, v, v}; }
    static UIEdgeInsets XY(float x, float y) { return {x, y, x, y}; }
};

struct TE_API UINineSlice
{
    UITextureID Texture = 0;
    TEVector2 UVMin{0.0f, 0.0f};
    TEVector2 UVMax{1.0f, 1.0f};
    TEVector4 BorderPx{0.0f, 0.0f, 0.0f, 0.0f};
    TEVector4 BorderUV{0.0f, 0.0f, 0.0f, 0.0f};
    TEColor Tint{1.0f, 1.0f, 1.0f, 1.0f};

    bool IsValid() const { return Texture != 0; }
    bool HasBorders() const
    {
        return BorderPx.x > 0.0f || BorderPx.y > 0.0f || BorderPx.z > 0.0f || BorderPx.w > 0.0f;
    }
};

struct TE_API UIViewportDesc
{
    UIViewportID ID = UI_MAIN_VIEWPORT_ID;
    TEVector2 Pos{0.0f, 0.0f};
    TEVector2 Size{800.0f, 600.0f};
    TEString Title;
    bool Focused = true;
    bool Decorated = true;
    bool Resizable = true;
    bool TopMost = false;
};

struct TE_API UIMonitorInfo
{
    int32_t Index = 0;
    UIRect WorkArea{0.0f, 0.0f, 1920.0f, 1080.0f};
    TEVector2 DPIScale{1.0f, 1.0f};
    bool IsPrimary = false;
};

struct TE_API UITheme
{
    TEColor Background{0.027f, 0.027f, 0.031f, 1.000f};
    TEColor PanelBg{0.055f, 0.059f, 0.071f, 0.900f};
    TEColor PanelHeader{0.075f, 0.082f, 0.098f, 0.920f};
    TEColor WidgetBase{0.094f, 0.102f, 0.122f, 0.860f};
    TEColor WidgetHover{0.141f, 0.153f, 0.184f, 0.920f};
    TEColor WidgetActive{0.184f, 0.443f, 0.890f, 0.340f};
    TEColor Accent{0.184f, 0.443f, 0.890f, 1.000f};
    TEColor AccentHover{0.275f, 0.533f, 0.949f, 1.000f};
    TEColor TextPrimary{1.000f, 1.000f, 1.000f, 1.000f};
    TEColor TextMuted{0.561f, 0.588f, 0.639f, 1.000f};
    TEColor Border{0.149f, 0.157f, 0.188f, 1.000f};
    TEColor Success{0.431f, 0.906f, 0.718f, 1.0f};
    TEColor Warning{0.957f, 0.722f, 0.376f, 1.0f};
    TEColor Error{0.910f, 0.420f, 0.350f, 1.0f};

    float WindowRounding = 10.0f;
    float WidgetRounding = 8.0f;
    float BorderWidth = 1.0f;
    float ItemSpacing = 10.0f;
    float ScrollbarWidth = 8.0f;

    float WindowHeaderHeight = 38.0f;
    float WindowMinWidth = 220.0f;
    float WindowMinHeight = 100.0f;
    float WindowPaddingX = 16.0f;
    float WindowPaddingY = 14.0f;
    float WindowEdgeGrip = 6.0f;
    float WindowCornerGrip = 14.0f;
    float ScrollWheelStep = 28.0f;

    float DockTabBarHeight = 26.0f;
    float DockEdgeDropRatio = 0.25f;
    float DockCompassBtnSize = 24.0f;
    float DockCompassOffset = 28.0f;
    float DockDragThreshold = 10.0f;
    float DockTabMinWidth = 110.0f;
    float DockTabMaxWidth = 190.0f;
    TEColor DockTabInactiveBg{0.086f, 0.094f, 0.114f, 0.940f};
    TEColor DockTabActiveBg{0.055f, 0.059f, 0.071f, 1.000f};
    TEColor DockTabHoverBg{0.141f, 0.153f, 0.184f, 0.960f};

    TEColor FocusRingColor{0.184f, 0.443f, 0.890f, 0.880f};
    float FocusRingThickness = 2.0f;
    float FocusRingOffset = 2.0f;

    // Optional 9-slice widget skins (active when Texture != 0)
    UINineSlice PanelBgSkin{};
    UINineSlice ButtonNormalSkin{};
    UINineSlice ButtonHoverSkin{};
    UINineSlice ButtonActiveSkin{};
    UINineSlice ButtonDisabledSkin{};
    UINineSlice SliderTrackSkin{};
    UINineSlice SliderFillSkin{};
    UINineSlice SliderThumbSkin{};
    UINineSlice CheckboxBoxSkin{};
    UINineSlice CheckboxHoverSkin{};
    UINineSlice CheckboxCheckedSkin{};
    UINineSlice ScrollbarTrackSkin{};
    UINineSlice ScrollbarThumbSkin{};
    UINineSlice ScrollbarThumbHoverSkin{};
    UINineSlice TextInputBgSkin{};
    UINineSlice TextInputFocusedSkin{};
    UINineSlice DropdownBoxSkin{};
    UINineSlice DropdownPopupSkin{};
    UINineSlice DropdownItemHoverSkin{};
    UINineSlice TabBarBgSkin{};
    UINineSlice TabNormalSkin{};
    UINineSlice TabActiveSkin{};
    UINineSlice ProgressTrackSkin{};
    UINineSlice ProgressFillSkin{};
    UINineSlice CursorSkin{};

    static UITheme Dark();
    static UITheme ObsidianIndigo();
    static UITheme MonochromeSlate();
    static UITheme DeepCanvasSky();
    static UITheme CarbonCoral();
    static UITheme Glass();
    static UITheme Light();
    static UITheme Cyberpunk();
};

using TimeGUITheme = UITheme;

struct TE_API UIDragDropPayload
{
    TEString Type;
    const void *Data = nullptr;
    size_t DataSize = 0;
    bool Active = false;
};

using TimeGUIDragDropPayload = UIDragDropPayload;

using UIDrawCallbackFn = void (*)(void *userData);

struct TE_API UIDrawList
{
    void *NativeHandle = nullptr;

    void AddRectFilled(const TEVector2 &pMin, const TEVector2 &pMax, const TEColor &color,
                       float rounding = 0.0f) const;
    void AddRect(const TEVector2 &pMin, const TEVector2 &pMax, const TEColor &color, float rounding = 0.0f,
                 float thickness = 1.0f) const;
    void AddRoundedRectGradient(const TEVector2 &pMin, const TEVector2 &pMax, float rounding, const TEColor &colTop,
                                const TEColor &colBottom) const;
    void AddRoundedRectWithBorder(const TEVector2 &pMin, const TEVector2 &pMax, float rounding,
                                  const TEColor &fillColor, float borderWidth, const TEColor &borderColor) const;
    void AddRoundedRectWithBorderGradient(const TEVector2 &pMin, const TEVector2 &pMax, float rounding,
                                          const TEColor &fillTop, const TEColor &fillBottom, float borderWidth,
                                          const TEColor &borderTop, const TEColor &borderBottom) const;
    void AddBorderGradient(const TEVector2 &pMin, const TEVector2 &pMax, float rounding, float borderWidth,
                           const TEColor &colTop, const TEColor &colBottom) const;
    void AddShadow(const TEVector2 &pMin, const TEVector2 &pMax, float rounding, float shadowBlur,
                   const TEColor &shadowColor) const;
    void AddCircleFilled(const TEVector2 &center, float radius, const TEColor &color) const;
    void AddCircle(const TEVector2 &center, float radius, const TEColor &color, int32_t segments = 16,
                   float thickness = 1.0f) const;
    void AddTriangleFilled(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEColor &color) const;
    void AddConvexPolyFilled(const TEVector2 *points, int32_t numPoints, const TEColor &color) const;
    void AddLine(const TEVector2 &p1, const TEVector2 &p2, const TEColor &color, float thickness = 1.0f) const;
    void AddPolyline(const TEVector2 *points, int32_t numPoints, const TEColor &color, float thickness = 1.0f,
                     bool closed = false) const;
    void AddBezierCubic(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEVector2 &p4,
                        const TEColor &color, float thickness = 1.0f, int32_t segments = 16) const;
    void AddText(const TEVector2 &pos, const TEString &text, const TEColor &color, float fontSize = 14.0f) const;
    void AddImage(UITextureID texture, const TEVector2 &pMin, const TEVector2 &pMax,
                  const TEVector2 &uvMin = TEVector2(0.0f, 0.0f), const TEVector2 &uvMax = TEVector2(1.0f, 1.0f),
                  const TEColor &tint = TEColor(1.0f, 1.0f, 1.0f, 1.0f)) const;
    void AddNineSlice(UITextureID texture, const TEVector2 &pMin, const TEVector2 &pMax, const TEVector4 &margins,
                      const TEVector2 &texSize, const TEColor &tint = TEColor(1.0f, 1.0f, 1.0f, 1.0f),
                      const TEVector2 &uvMin = TEVector2(0.0f, 0.0f),
                      const TEVector2 &uvMax = TEVector2(1.0f, 1.0f)) const;
    void AddNineSlice(const UINineSlice &slice, const TEVector2 &pMin, const TEVector2 &pMax) const;
    void AddRadialGauge(const TEVector2 &center, float radius, float progress, float innerRadiusFrac,
                        float startAngleRad, const TEColor &color, bool clockwise = true) const;
    bool AddCallback(UIDrawCallbackFn fn, void *userData = nullptr) const;
    void PushClipRect(const TEVector2 &pMin, const TEVector2 &pMax) const;
    void PopClipRect() const;
};

using TimeGUIDrawList = UIDrawList;
