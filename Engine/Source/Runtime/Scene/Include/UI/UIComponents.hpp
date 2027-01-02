#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TimeHUD.hpp"
#include "UIAnchor.hpp"
#include "UIBindingTypes.hpp"
#include "UIDPIScaler.hpp"
#include "UIInputConfig.hpp"

// =============================================================================
// Pure-ECS Gameplay UI POD Components (Deterministic, Snapshot-Safe, Zero TimeGUI)
// =============================================================================

TE_ENUM()
enum class EUIScaleMode : uint8_t
{
    PixelPerfect = 0,
    ScaleWithViewport = 1,
    FixedReference = 2
};

TE_ENUM()
enum class EUIGaugeKind : uint8_t
{
    LinearBar = 0,
    RadialArc = 1,
    Ring = 2
};

TE_ENUM()
enum class EUIButtonVisualState : uint8_t
{
    Normal = 0,
    Hovered = 1,
    Pressed = 2,
    Disabled = 3
};

TE_ENUM()
enum class EUITextHAlign : uint8_t
{
    Left = 0,
    Center = 1,
    Right = 2
};

TE_ENUM()
enum class EUITextVAlign : uint8_t
{
    Top = 0,
    Center = 1,
    Bottom = 2
};

TE_ENUM()
enum class EUIBrushDrawAs : uint8_t
{
    RoundedBox = 0,
    Image = 1,
    Box9Slice = 2,
    Border9Slice = 3
};

TE_ENUM()
enum class EUILayoutMode : uint8_t
{
    Free = 0,
    Horizontal = 1,
    Vertical = 2,
    Grid = 3,
    Overlay = 4
};

TE_CLASS(Component, DisplayName = "HUD Canvas", Category = "UI & HUD")
class TE_API HUDCanvasComponent
{
public:
    GENERATED_BODY(HUDCanvasComponent)

    TE_PROPERTY(DisplayName = "Layer Order", Category = "Canvas")
    int32_t LayerOrder = 0;

    TE_PROPERTY(DisplayName = "HUD Layout Path", Category = "Canvas")
    TEString HUDLayoutPath;

    TE_PROPERTY(DisplayName = "Scale Mode", Category = "Canvas")
    EUIScaleMode ScaleMode = EUIScaleMode::ScaleWithViewport;

    TE_PROPERTY(DisplayName = "DPI Scale Rule", Category = "Canvas")
    EUIDPIScaleRule ScaleRule = EUIDPIScaleRule::ShortestSide;

    TE_PROPERTY(DisplayName = "Reference Size", Category = "Canvas")
    TEVector2 ReferenceSize{1280.0f, 720.0f};

    TE_PROPERTY(DisplayName = "Visible", Category = "Canvas")
    bool Visible = true;

    TE_PROPERTY(DisplayName = "Active", Category = "Canvas")
    bool Active = true;

    TE_PROPERTY(DisplayName = "Input Enabled", Category = "Canvas")
    bool InputEnabled = true;

    TE_PROPERTY(DisplayName = "Is Modal", Category = "Canvas")
    bool IsModal = false;

    TE_PROPERTY(DisplayName = "Auto Handle Back Button", Category = "Canvas")
    bool AutoHandleBackButton = true;

    TE_PROPERTY(DisplayName = "Input Config", Category = "Canvas")
    UIInputConfig InputConfig;

    TE_PROPERTY(DisplayName = "Retained Static Cache", Category = "Performance")
    bool UseRetainedCache = false;

    // Runtime pure-ECS modal screen stack (entity IDs of stacked UI screens; back = active top screen)
    TEArray<uint64_t> ScreenStack;
};

TE_CLASS(Component, DisplayName = "HUD Rect", Category = "UI & HUD")
class TE_API HUDRectComponent
{
public:
    GENERATED_BODY(HUDRectComponent)

    TE_PROPERTY(DisplayName = "Anchor Min", Category = "Layout")
    TEVector2 AnchorMin{0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Anchor Max", Category = "Layout")
    TEVector2 AnchorMax{0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Offset", Category = "Layout")
    TEVector2 Offset{0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Size", Category = "Layout")
    TEVector2 Size{160.0f, 36.0f};

    TE_PROPERTY(DisplayName = "Pivot", Category = "Layout")
    TEVector2 Pivot{0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Padding", Category = "Layout")
    TEVector4 Padding{0.0f, 0.0f, 0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Z-Order", Category = "Layout")
    int32_t ZOrder = 0;

    TE_PROPERTY(DisplayName = "Visible", Category = "Layout")
    bool Visible = true;

    TE_PROPERTY(DisplayName = "Clip Children", Category = "Layout")
    bool ClipChildren = false;

    TE_PROPERTY(DisplayName = "Size To Content", Category = "Layout")
    bool SizeToContent = false;

    // Runtime computed rect (resolved every frame by UILayoutSystem)
    UIRect ScreenRect{0.0f, 0.0f, 0.0f, 0.0f};
    uint32_t DirtyFlags = 1u;
};

TE_CLASS(Component, DisplayName = "HUD Layout Group", Category = "UI & HUD")
class TE_API HUDLayoutGroupComponent
{
public:
    GENERATED_BODY(HUDLayoutGroupComponent)

    TE_PROPERTY(DisplayName = "Mode", Category = "Layout")
    EUILayoutMode Mode = EUILayoutMode::Vertical;

    TE_PROPERTY(DisplayName = "Spacing", Category = "Layout")
    float Spacing = 6.0f;

    TE_PROPERTY(DisplayName = "Content Padding", Category = "Layout")
    TEVector4 ContentPadding{0.0f, 0.0f, 0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Grid Columns", Category = "Layout")
    int32_t GridColumns = 4;

    TE_PROPERTY(DisplayName = "Horizontal Align", Category = "Layout")
    EUITextHAlign HAlign = EUITextHAlign::Left;

    TE_PROPERTY(DisplayName = "Vertical Align", Category = "Layout")
    EUITextVAlign VAlign = EUITextVAlign::Top;
};

TE_CLASS(Component, DisplayName = "HUD Text", Category = "UI & HUD")
class TE_API HUDTextComponent
{
public:
    GENERATED_BODY(HUDTextComponent)

    TE_PROPERTY(DisplayName = "Text", Category = "Appearance")
    TEString Text;

    TE_PROPERTY(DisplayName = "Font Path", Category = "Asset:FontAsset")
    TEString FontPath;

    TE_PROPERTY(DisplayName = "Font Size", Category = "Appearance")
    float FontSize = 15.0f;

    TE_PROPERTY(DisplayName = "Color", Category = "Appearance")
    TEColor Color{0.953f, 0.957f, 0.965f, 1.0f};

    TE_PROPERTY(DisplayName = "Shadow Color", Category = "Appearance")
    TEColor ShadowColor{0.0f, 0.0f, 0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Shadow Offset", Category = "Appearance")
    TEVector2 ShadowOffset{1.0f, 1.0f};

    TE_PROPERTY(DisplayName = "Horizontal Align", Category = "Appearance")
    EUITextHAlign HAlign = EUITextHAlign::Left;

    TE_PROPERTY(DisplayName = "Vertical Align", Category = "Appearance")
    EUITextVAlign VAlign = EUITextVAlign::Center;

    UIFontHandle CachedFont = UI_DEFAULT_FONT;
    TEString CachedFontPath;
    float CachedFontSize = 0.0f;
};

TE_CLASS(Component, DisplayName = "HUD Image", Category = "UI & HUD")
class TE_API HUDImageComponent
{
public:
    GENERATED_BODY(HUDImageComponent)

    TE_PROPERTY(DisplayName = "Asset Path", Category = "Asset:Texture")
    TEString AssetPath;

    TE_PROPERTY(DisplayName = "Material Path", Category = "Asset:Material")
    TEString MaterialPath;

    TE_PROPERTY(DisplayName = "Draw As", Category = "Brush")
    EUIBrushDrawAs DrawAs = EUIBrushDrawAs::RoundedBox;

    TE_PROPERTY(DisplayName = "Tint", Category = "Brush")
    TEColor Tint{1.0f, 1.0f, 1.0f, 1.0f};

    TE_PROPERTY(DisplayName = "Border Color", Category = "Brush")
    TEColor BorderColor{0.0f, 0.0f, 0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Border Width", Category = "Brush")
    float BorderWidth = 0.0f;

    TE_PROPERTY(DisplayName = "Nine-Slice Borders (px)", Category = "Brush")
    TEVector4 NineSliceBordersPx{0.0f, 0.0f, 0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "Texture Size", Category = "Brush")
    TEVector2 TextureSize{0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "UV Min", Category = "Brush")
    TEVector2 UVMin{0.0f, 0.0f};

    TE_PROPERTY(DisplayName = "UV Max", Category = "Brush")
    TEVector2 UVMax{1.0f, 1.0f};

    TE_PROPERTY(DisplayName = "Rounding", Category = "Brush")
    float Rounding = 4.0f;

    UITextureID TextureHandle = 0;
    uint64_t MaterialHandle = 0;
};

TE_CLASS(Component, DisplayName = "HUD Gauge", Category = "UI & HUD")
class TE_API HUDGaugeComponent
{
public:
    GENERATED_BODY(HUDGaugeComponent)

    TE_PROPERTY(DisplayName = "Value", Category = "Gauge")
    float Value = 0.75f;

    TE_PROPERTY(DisplayName = "Min", Category = "Gauge")
    float Min = 0.0f;

    TE_PROPERTY(DisplayName = "Max", Category = "Gauge")
    float Max = 1.0f;

    TE_PROPERTY(DisplayName = "Kind", Category = "Gauge")
    EUIGaugeKind Kind = EUIGaugeKind::LinearBar;

    TE_PROPERTY(DisplayName = "Start Angle (rad)", Category = "Gauge")
    float StartAngleRad = -1.5707963f;

    TE_PROPERTY(DisplayName = "Clockwise", Category = "Gauge")
    bool Clockwise = true;

    TE_PROPERTY(DisplayName = "Inner Radius Fraction", Category = "Gauge")
    float InnerRadiusFrac = 0.70f;

    TE_PROPERTY(DisplayName = "Fill Color", Category = "Brush")
    TEColor FillColor{0.369f, 0.416f, 0.824f, 1.0f};

    TE_PROPERTY(DisplayName = "Track Color", Category = "Brush")
    TEColor TrackColor{0.122f, 0.161f, 0.216f, 0.72f};

    TE_PROPERTY(DisplayName = "Corner Radius", Category = "Brush")
    float CornerRadius = 4.0f;

    TE_PROPERTY(DisplayName = "Material Path", Category = "Asset:Material")
    TEString MaterialPath;

    TE_PROPERTY(DisplayName = "Track Texture Path", Category = "Asset:Texture")
    TEString TrackTexturePath;

    TE_PROPERTY(DisplayName = "Fill Texture Path", Category = "Asset:Texture")
    TEString FillTexturePath;

    float NormalizedFraction() const
    {
        const float span = Max - Min;
        if (span <= 0.00001f)
            return 0.0f;
        const float frac = (Value - Min) / span;
        return frac < 0.0f ? 0.0f : (frac > 1.0f ? 1.0f : frac);
    }
};

TE_CLASS(Component, DisplayName = "HUD Button", Category = "UI & HUD")
class TE_API HUDButtonComponent
{
public:
    GENERATED_BODY(HUDButtonComponent)

    TE_PROPERTY(DisplayName = "Label", Category = "Behavior")
    TEString Label = "Button";

    TE_PROPERTY(DisplayName = "On Click Action", Category = "Behavior")
    TEString OnClickAction;

    TE_PROPERTY(DisplayName = "Enabled", Category = "Behavior")
    bool Enabled = true;

    TE_PROPERTY(DisplayName = "Toggle Mode", Category = "Behavior")
    bool ToggleMode = false;

    TE_PROPERTY(DisplayName = "Checked", Category = "Behavior")
    bool Checked = false;

    TE_PROPERTY(DisplayName = "Normal Color", Category = "Style")
    TEColor NormalColor{0.122f, 0.161f, 0.216f, 0.82f};

    TE_PROPERTY(DisplayName = "Hover Color", Category = "Style")
    TEColor HoverColor{0.216f, 0.255f, 0.318f, 0.90f};

    TE_PROPERTY(DisplayName = "Pressed Color", Category = "Style")
    TEColor PressedColor{0.369f, 0.416f, 0.824f, 0.85f};

    TE_PROPERTY(DisplayName = "Border Color", Category = "Style")
    TEColor BorderColor{0.369f, 0.416f, 0.824f, 0.55f};

    TE_PROPERTY(DisplayName = "Text Color", Category = "Style")
    TEColor TextColor{0.953f, 0.957f, 0.965f, 1.0f};

    TE_PROPERTY(DisplayName = "Rounding", Category = "Style")
    float Rounding = 6.0f;

    TE_PROPERTY(DisplayName = "Font Path", Category = "Asset:FontAsset")
    TEString FontPath;

    TE_PROPERTY(DisplayName = "Font Size", Category = "Style")
    float FontSize = 14.0f;

    TE_PROPERTY(DisplayName = "Normal Skin Path", Category = "Asset:Texture")
    TEString NormalSkinPath;

    TE_PROPERTY(DisplayName = "Hover Skin Path", Category = "Asset:Texture")
    TEString HoverSkinPath;

    TE_PROPERTY(DisplayName = "Pressed Skin Path", Category = "Asset:Texture")
    TEString PressedSkinPath;

    TE_PROPERTY(DisplayName = "Disabled Skin Path", Category = "Asset:Texture")
    TEString DisabledSkinPath;

    TE_PROPERTY(DisplayName = "Material Path", Category = "Asset:Material")
    TEString MaterialPath;

    TE_PROPERTY(DisplayName = "Skin Slice Borders (px)", Category = "Style")
    TEVector4 SkinSliceBordersPx{8.0f, 8.0f, 8.0f, 8.0f};

    UINineSlice NormalSkin{};
    UINineSlice HoverSkin{};
    UINineSlice PressedSkin{};
    UINineSlice DisabledSkin{};
    UIFontHandle CachedFont = UI_DEFAULT_FONT;
    TEString CachedFontPath;
    float CachedFontSize = 0.0f;

    EUIButtonVisualState State = EUIButtonVisualState::Normal;
    bool WasClicked = false;
};

TE_CLASS(Component, DisplayName = "HUD Sub-Widget", Category = "UI & HUD")
class TE_API HUDSubWidgetComponent
{
public:
    GENERATED_BODY(HUDSubWidgetComponent)

    TE_PROPERTY(DisplayName = "Sub-Widget Asset", Category = "Asset:UIAsset")
    TEString SubWidgetAssetPath;

    TE_PROPERTY(DisplayName = "Instance Overrides", Category = "Sub-Widget")
    TEString InstanceOverrides; // Semicolon-separated Key=Value pairs applied to child HUDDataStoreComponent

    uint64_t SpawnedRootEntity = 0;
    TEString SpawnedAssetPath;

    TEArray<TEPair<TEString, TEString>> ParseOverrides() const
    {
        TEArray<TEPair<TEString, TEString>> out;
        if (InstanceOverrides.IsEmpty())
            return out;
        TEArray<TEString> parts = InstanceOverrides.Split(";");
        for (size_t i = 0; i < parts.Num(); ++i)
        {
            const TEString entry = parts[i].Trim();
            const int eq = entry.Find("=");
            if (eq > 0)
            {
                TEPair<TEString, TEString> kv;
                kv.Key = entry.Left(eq).Trim();
                kv.Value = entry.Mid(eq + 1).Trim();
                if (!kv.Key.IsEmpty())
                    out.Add(kv);
            }
        }
        return out;
    }

    void SetOverride(const TEString &key, const TEString &value)
    {
        if (key.IsEmpty())
            return;
        TEArray<TEPair<TEString, TEString>> entries = ParseOverrides();
        bool updated = false;
        for (size_t i = 0; i < entries.Num(); ++i)
        {
            if (entries[i].Key == key)
            {
                entries[i].Value = value;
                updated = true;
                break;
            }
        }
        if (!updated)
        {
            TEPair<TEString, TEString> kv;
            kv.Key = key;
            kv.Value = value;
            entries.Add(kv);
        }
        TEString serialized;
        for (size_t i = 0; i < entries.Num(); ++i)
        {
            if (i > 0)
                serialized += ";";
            serialized += entries[i].Key + "=" + entries[i].Value;
        }
        InstanceOverrides = serialized;
    }
};

TE_CLASS(Component, DisplayName = "HUD Script", Category = "UI & HUD")
class TE_API HUDScriptComponent
{
public:
    GENERATED_BODY(HUDScriptComponent)

    TE_PROPERTY(DisplayName = "Script Source", Category = "Script")
    TEString ScriptSource;

    TE_PROPERTY(DisplayName = "Script Asset Path", Category = "Asset:TScript")
    TEString ScriptAssetPath;

    TE_PROPERTY(DisplayName = "Enabled", Category = "Script")
    bool Enabled = true;

    bool RuntimeInitialized = false;
};

TE_CLASS(Component, DisplayName = "HUD Anim", Category = "UI & HUD")
class TE_API HUDAnimComponent
{
public:
    GENERATED_BODY(HUDAnimComponent)

    TE_PROPERTY(DisplayName = "Anim ID", Category = "Animation")
    TEString AnimId;

    TE_PROPERTY(DisplayName = "Target Field", Category = "Animation")
    uint32_t TargetField = static_cast<uint32_t>(TimeHUDAnimField::Opacity);

    TE_PROPERTY(DisplayName = "Curve", Category = "Animation")
    uint32_t Curve = static_cast<uint32_t>(TimeHUDAnimCurve::ExpDecay);

    TE_PROPERTY(DisplayName = "Start Value", Category = "Animation")
    float StartValue = 0.0f;

    TE_PROPERTY(DisplayName = "Target Value", Category = "Animation")
    float TargetValue = 1.0f;

    TE_PROPERTY(DisplayName = "Duration / Speed", Category = "Animation")
    float DurationOrSpeed = 8.0f;

    TE_PROPERTY(DisplayName = "Playing", Category = "Animation")
    bool Playing = false;

    float CurrentValue = 1.0f;
    uint16_t GpuAnimSlot = 0;
};

TE_CLASS(Component, DisplayName = "HUD Nav", Category = "UI & HUD")
class TE_API HUDNavComponent
{
public:
    GENERATED_BODY(HUDNavComponent)

    TE_PROPERTY(DisplayName = "Focusable", Category = "Navigation")
    bool Focusable = true;

    TE_PROPERTY(DisplayName = "Tab Index", Category = "Navigation")
    int32_t TabIndex = 0;

    TE_PROPERTY(DisplayName = "Show Focus Ring", Category = "Navigation")
    bool ShowFocusRing = true;

    uint64_t NavUpEntity = 0;
    uint64_t NavDownEntity = 0;
    uint64_t NavLeftEntity = 0;
    uint64_t NavRightEntity = 0;
    bool Focused = false;
};

enum class EHUDValueKind : uint8_t
{
    None = 0,
    Bool = 1,
    Int32 = 2,
    Int64 = 3,
    Float = 4,
    Double = 5,
    String = 6,
    Color = 7
};

struct TE_API HUDDataValue
{
    EHUDValueKind Kind = EHUDValueKind::None;
    union
    {
        uint64_t RawBits;
        bool BoolVal;
        int32_t Int32Val;
        int64_t Int64Val;
        float FloatVal;
        double DoubleVal;
    };
    TEString StringVal;
    TEColor ColorVal{1.0f, 1.0f, 1.0f, 1.0f};

    HUDDataValue() : Kind(EHUDValueKind::None), RawBits(0) {}

    static HUDDataValue FromBool(bool v)
    {
        HUDDataValue out;
        out.Kind = EHUDValueKind::Bool;
        out.RawBits = v ? 1ull : 0ull;
        return out;
    }

    static HUDDataValue FromInt(int64_t v)
    {
        HUDDataValue out;
        out.Kind = EHUDValueKind::Int64;
        out.Int64Val = v;
        return out;
    }

    static HUDDataValue FromInt32(int32_t v)
    {
        HUDDataValue out;
        out.Kind = EHUDValueKind::Int32;
        out.RawBits = 0;
        out.Int32Val = v;
        return out;
    }

    static HUDDataValue FromFloat(float v)
    {
        HUDDataValue out;
        out.Kind = EHUDValueKind::Float;
        out.RawBits = 0;
        out.FloatVal = v;
        return out;
    }

    static HUDDataValue FromDouble(double v)
    {
        HUDDataValue out;
        out.Kind = EHUDValueKind::Double;
        out.DoubleVal = v;
        return out;
    }

    static HUDDataValue FromString(const TEString &v)
    {
        HUDDataValue out;
        out.Kind = EHUDValueKind::String;
        out.StringVal = v;
        return out;
    }

    static HUDDataValue FromColor(const TEColor &c)
    {
        HUDDataValue out;
        out.Kind = EHUDValueKind::Color;
        out.ColorVal = c;
        return out;
    }

    bool AsBool() const
    {
        switch (Kind)
        {
        case EHUDValueKind::Bool:
            return RawBits != 0ull;
        case EHUDValueKind::Int32:
            return Int32Val != 0;
        case EHUDValueKind::Int64:
            return Int64Val != 0;
        case EHUDValueKind::Float:
            return FloatVal != 0.0f;
        case EHUDValueKind::Double:
            return DoubleVal != 0.0;
        case EHUDValueKind::String:
            return !StringVal.IsEmpty() && StringVal != "0" && StringVal != "false";
        default:
            return false;
        }
    }

    int64_t AsInt64() const
    {
        switch (Kind)
        {
        case EHUDValueKind::Bool:
            return RawBits != 0ull ? 1 : 0;
        case EHUDValueKind::Int32:
            return static_cast<int64_t>(Int32Val);
        case EHUDValueKind::Int64:
            return Int64Val;
        case EHUDValueKind::Float:
            return static_cast<int64_t>(FloatVal);
        case EHUDValueKind::Double:
            return static_cast<int64_t>(DoubleVal);
        case EHUDValueKind::String:
            return StringVal.ToInt64();
        default:
            return 0;
        }
    }

    float AsFloat() const
    {
        switch (Kind)
        {
        case EHUDValueKind::Bool:
            return RawBits != 0ull ? 1.0f : 0.0f;
        case EHUDValueKind::Int32:
            return static_cast<float>(Int32Val);
        case EHUDValueKind::Int64:
            return static_cast<float>(Int64Val);
        case EHUDValueKind::Float:
            return FloatVal;
        case EHUDValueKind::Double:
            return static_cast<float>(DoubleVal);
        case EHUDValueKind::String:
            return StringVal.ToFloat();
        default:
            return 0.0f;
        }
    }

    double AsDouble() const
    {
        switch (Kind)
        {
        case EHUDValueKind::Bool:
            return RawBits != 0ull ? 1.0 : 0.0;
        case EHUDValueKind::Int32:
            return static_cast<double>(Int32Val);
        case EHUDValueKind::Int64:
            return static_cast<double>(Int64Val);
        case EHUDValueKind::Float:
            return static_cast<double>(FloatVal);
        case EHUDValueKind::Double:
            return DoubleVal;
        case EHUDValueKind::String:
            return static_cast<double>(StringVal.ToFloat());
        default:
            return 0.0;
        }
    }

    TEString ToString() const
    {
        switch (Kind)
        {
        case EHUDValueKind::Bool:
            return RawBits != 0ull ? "true" : "false";
        case EHUDValueKind::Int32:
            return TEString::FromInt(Int32Val);
        case EHUDValueKind::Int64:
            return TEString::FromInt64(Int64Val);
        case EHUDValueKind::Float:
            return TEString::FromFloat(FloatVal);
        case EHUDValueKind::Double:
            return TEString::FromFloat(static_cast<float>(DoubleVal));
        case EHUDValueKind::String:
            return StringVal;
        case EHUDValueKind::Color:
            return TEString::Format("%.2f,%.2f,%.2f,%.2f", ColorVal.r, ColorVal.g, ColorVal.b, ColorVal.a);
        default:
            return "";
        }
    }

    bool Equals(const HUDDataValue &other) const
    {
        if (Kind != other.Kind)
            return false;
        switch (Kind)
        {
        case EHUDValueKind::String:
            return StringVal == other.StringVal;
        case EHUDValueKind::Color:
            return ColorVal.r == other.ColorVal.r && ColorVal.g == other.ColorVal.g && ColorVal.b == other.ColorVal.b &&
                   ColorVal.a == other.ColorVal.a;
        default:
            return RawBits == other.RawBits;
        }
    }

    uint64_t ComputeHash() const
    {
        uint64_t h = static_cast<uint64_t>(Kind) * 1099511628211ull;
        if (Kind == EHUDValueKind::String)
            return h ^ TimeHUD::HashID(StringVal);
        if (Kind == EHUDValueKind::Color)
        {
            uint32_t c0 = 0, c1 = 0, c2 = 0, c3 = 0;
            memcpy(&c0, &ColorVal.r, sizeof(uint32_t));
            memcpy(&c1, &ColorVal.g, sizeof(uint32_t));
            memcpy(&c2, &ColorVal.b, sizeof(uint32_t));
            memcpy(&c3, &ColorVal.a, sizeof(uint32_t));
            uint64_t lo = static_cast<uint64_t>(c0) | (static_cast<uint64_t>(c1) << 32);
            uint64_t hi = static_cast<uint64_t>(c2) | (static_cast<uint64_t>(c3) << 32);
            return h ^ lo ^ (hi * 0x9E3779B97F4A7C15ull);
        }
        return h ^ (RawBits * 0x9E3779B97F4A7C15ull);
    }
};

/// Flat non-virtual SoA POD data store for designer-authored ViewModelAsset (.teasset)
/// and UIAsset local variables. Replaces legacy heap-allocated TEViewModel OOP hierarchy.
TE_CLASS(Component, DisplayName = "HUD Data Store", Category = "UI & HUD")
class TE_API HUDDataStoreComponent
{
public:
    GENERATED_BODY(HUDDataStoreComponent)

    TE_PROPERTY(DisplayName = "Store Name", Category = "Data")
    TEString StoreName;

    TEArray<uint64_t> KeyHashes;
    TEArray<TEString> Keys;
    TEArray<HUDDataValue> Values;
    TEInlineBitset DirtyMask;
    uint64_t Version = 0;

    int32_t FindSlot(const TEString &key) const;
    int32_t FindSlotByHash(uint64_t hash) const;
    void SetValue(const TEString &key, const HUDDataValue &val);
    void SetBool(const TEString &key, bool v) { SetValue(key, HUDDataValue::FromBool(v)); }
    void SetInt(const TEString &key, int64_t v) { SetValue(key, HUDDataValue::FromInt(v)); }
    void SetFloat(const TEString &key, float v) { SetValue(key, HUDDataValue::FromFloat(v)); }
    void SetDouble(const TEString &key, double v) { SetValue(key, HUDDataValue::FromDouble(v)); }
    void SetString(const TEString &key, const TEString &v) { SetValue(key, HUDDataValue::FromString(v)); }
    void SetColor(const TEString &key, const TEColor &c) { SetValue(key, HUDDataValue::FromColor(c)); }

    const HUDDataValue *GetValue(const TEString &key) const;
    const HUDDataValue *GetValueBySlot(int32_t slot) const;
    bool IsDirty() const { return DirtyMask.IsAnySet(); }
    void ClearDirty() { DirtyMask.ClearAll(); }
    void Clear();
    size_t Num() const { return Keys.Num(); }
};

enum class EHUDSourceKind : uint8_t
{
    Unresolved = 0,
    ReflectedComponent = 1,
    DataStore = 2
};

enum class EHUDTargetKind : uint8_t
{
    Unresolved = 0,
    Text = 1,
    Value = 2,
    Visible = 3,
    Label = 4,
    Color = 5,
    ReflectedGeneric = 6
};

TE_CLASS(Component, DisplayName = "HUD Binding", Category = "UI & HUD")
class TE_API HUDBindingComponent
{
public:
    GENERATED_BODY(HUDBindingComponent)

    TE_PROPERTY(DisplayName = "Source Component", Category = "Binding")
    TEString SourceComponent; // Optional reflected ECS component name (empty = HUDDataStoreComponent)

    TE_PROPERTY(DisplayName = "Store Name", Category = "Binding")
    TEString StoreName; // Optional HUDDataStoreComponent::StoreName or alias

    TE_PROPERTY(DisplayName = "Source Field", Category = "Binding")
    TEString SourceField; // Reflected property name or "StoreName.Field" / local variable

    TE_PROPERTY(DisplayName = "Target Property", Category = "Binding")
    TEString TargetProperty; // "Text", "Value", "Visible", "Label", "Color", or "CompName.PropName"

    TE_PROPERTY(DisplayName = "Operation", Category = "Binding")
    EUIBindingOp Op = EUIBindingOp::Direct;

    TE_PROPERTY(DisplayName = "Format Pattern", Category = "Binding")
    TEString FormatPattern; // Optional e.g. "HP: {0}"

    TE_PROPERTY(DisplayName = "Param A", Category = "Binding")
    float ParamA = 100.0f;

    TE_PROPERTY(DisplayName = "Param B", Category = "Binding")
    float ParamB = 0.0f;

    TE_PROPERTY(DisplayName = "Two Way", Category = "Binding")
    bool TwoWay = false;

    // Optional explicit source entity ID (0 = auto-resolve self / ancestor / scene)
    uint64_t SourceEntity = 0;

    // Runtime cached pointers/offsets resolved once on first tick (0 reflection/alloc on steady frames)
    uint64_t LastValueHash = 0;
    uint64_t LastDataStoreVersion = 0;
    bool HasCachedValue = false;
    EHUDSourceKind CachedSourceKind = EHUDSourceKind::Unresolved;
    uint64_t CachedSourceEntity = 0;
    ComponentID CachedSourceCompID = 0;
    size_t CachedFieldOffset = 0;
    EHUDValueKind CachedFieldKind = EHUDValueKind::None;
    int32_t CachedDataSlot = -1;

    EHUDTargetKind CachedTargetKind = EHUDTargetKind::Unresolved;
    ComponentID CachedTargetCompID = 0;
    size_t CachedTargetOffset = 0;
    EHUDValueKind CachedTargetFieldKind = EHUDValueKind::None;

    void InvalidateCache()
    {
        LastValueHash = 0;
        LastDataStoreVersion = 0;
        HasCachedValue = false;
        CachedSourceKind = EHUDSourceKind::Unresolved;
        CachedSourceEntity = 0;
        CachedSourceCompID = 0;
        CachedFieldOffset = 0;
        CachedFieldKind = EHUDValueKind::None;
        CachedDataSlot = -1;
        CachedTargetKind = EHUDTargetKind::Unresolved;
        CachedTargetCompID = 0;
        CachedTargetOffset = 0;
        CachedTargetFieldKind = EHUDValueKind::None;
    }
};

TE_CLASS(Component, DisplayName = "HUD Binding List", Category = "UI & HUD")
class TE_API HUDBindingListComponent
{
public:
    GENERATED_BODY(HUDBindingListComponent)

    TEArray<HUDBindingComponent> Bindings;
};

TE_CLASS(Component, DisplayName = "HUD Slot", Category = "UI & HUD")
class TE_API HUDSlotComponent
{
public:
    GENERATED_BODY(HUDSlotComponent)

    TE_PROPERTY(DisplayName = "Use GPU Retained Scene", Category = "Performance")
    bool UseGpuScene = true;

    TimeHUDPrimitiveSlot SceneSlot = TIME_HUD_INVALID_SLOT;
    uint64_t LastContentHash = 0;
};

TE_CLASS(Component, DisplayName = "HUD Semantics", Category = "UI & HUD")
class TE_API HUDSemanticsComponent
{
public:
    GENERATED_BODY(HUDSemanticsComponent)

    TE_PROPERTY(DisplayName = "Role", Category = "Accessibility")
    uint8_t Role = static_cast<uint8_t>(TimeHUDSemanticRole::Unknown);

    TE_PROPERTY(DisplayName = "Accessible Label", Category = "Accessibility")
    TEString Label;
};
