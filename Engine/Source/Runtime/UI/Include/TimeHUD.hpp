#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"
#include "TimeUITypes.hpp"

struct InputProcessorDesc;
class EntityManager;

using TimeHUDPrimitiveSlot = uint32_t;
inline constexpr TimeHUDPrimitiveSlot TIME_HUD_INVALID_SLOT = 0xFFFFFFFFu;

enum class TimeHUDAnimCurve : uint32_t
{
    None = 0,
    Linear = 1,
    EaseOutCubic = 2,
    ExpDecay = 3,
    CritDampedSpring = 4
};

enum class TimeHUDAnimField : uint32_t
{
    Opacity = 0,
    Color = 1,
    WidthFrac = 2,
    RadialProgress = 3,
    OffsetXY = 4
};

enum class TimeHUDFocusRingMode : uint8_t
{
    Auto = 0,
    Manual = 1,
    Off = 2
};

enum class TimeHUDNavDir : uint8_t
{
    None = 0,
    Up = 1,
    Down = 2,
    Left = 3,
    Right = 4
};

enum class TimeHUDSemanticRole : uint8_t
{
    Unknown = 0,
    Window,
    Panel,
    Button,
    Label,
    TextInput,
    Checkbox,
    RadioButton,
    Slider,
    Tab,
    TreeItem,
    MenuItem,
    Tooltip
};

enum class TimeHUDSemanticState : uint8_t
{
    None = 0,
    Focused = 1 << 0,
    Disabled = 1 << 1,
    Checked = 1 << 2,
    Expanded = 1 << 3,
    Hovered = 1 << 4
};

/// Persistent GPU-retained Game HUD primitive buffer (ForgeUI D-GUI).
/// Uses 32-byte GPU primitives with dirty-range uploads and closed-form GPU animations.
class TE_API TimeHUDScene
{
public:
    explicit TimeHUDScene(uint32_t initialCapacity = 1024);
    ~TimeHUDScene();

    TimeHUDScene(const TimeHUDScene &) = delete;
    TimeHUDScene &operator=(const TimeHUDScene &) = delete;

    void Clear();

    TimeHUDPrimitiveSlot AllocSlot();
    void FreeSlot(TimeHUDPrimitiveSlot slot);

    bool WriteRect(TimeHUDPrimitiveSlot slot, const TEVector2 &pos, const TEVector2 &size, const TEColor &color,
                   uint16_t animSlot = 0);
    bool WriteRoundedRect(TimeHUDPrimitiveSlot slot, const TEVector2 &pos, const TEVector2 &size, float radius,
                          const TEColor &color, uint16_t animSlot = 0);
    bool WriteRoundedRectWithBorder(TimeHUDPrimitiveSlot slot, const TEVector2 &pos, const TEVector2 &size,
                                    float radius, const TEColor &fillColor, float borderWidth,
                                    const TEColor &borderColor, uint16_t animSlot = 0);
    bool WriteCircle(TimeHUDPrimitiveSlot slot, const TEVector2 &center, float radius, const TEColor &color,
                     uint16_t animSlot = 0);
    bool WriteRadialGauge(TimeHUDPrimitiveSlot slot, const TEVector2 &center, float outerRadius, float innerRadius,
                          float progress, const TEColor &color, float startAngleRad = -1.5707963f,
                          bool clockwise = true, uint16_t animSlot = 0);

    uint16_t TriggerAnimScalar(const TEString &id, float startVal, float targetVal, float startTime,
                               float durationOrRate, TimeHUDAnimCurve curve, TimeHUDAnimField field);
    uint16_t TriggerAnimColor(const TEString &id, const TEColor &startCol, const TEColor &targetCol, float startTime,
                              float durationOrRate, TimeHUDAnimCurve curve);
    void ClearAnim(const TEString &id);
    bool HasActiveAnimations(float nowSeconds) const;

    uint32_t LiveCount() const;
    uint32_t ActiveSpan() const;
    bool IsDirty() const;

    /// Uploads only dirty primitive ranges and active GPU animation slots, then renders in a single draw call.
    void SyncAndRender(float gpuTimeSeconds);

private:
    struct Impl;
    TEScope<Impl> m_Impl;
};

/// Hot-reloadable declarative Game HUD layout (`.forgehud.ini`) with data bindings.
class TE_API TimeHUDLayout
{
public:
    TimeHUDLayout();
    ~TimeHUDLayout();

    TimeHUDLayout(const TimeHUDLayout &) = delete;
    TimeHUDLayout &operator=(const TimeHUDLayout &) = delete;

    bool LoadFromFile(const TEString &path);
    bool LoadFromMemory(const TEString &iniText);
    bool ReloadIfChanged();
    void Clear();

    void ClearBindings();
    void SetFloat(const TEString &key, float value);
    void SetInt(const TEString &key, int32_t value);
    void SetBool(const TEString &key, bool value);
    void SetText(const TEString &key, const TEString &value);
    void SetColor(const TEString &key, const TEColor &color);
    void SetTexture(const TEString &key, uint64_t handle);

    size_t GetNodeCount() const;
    TEString GetLastError() const;
    TEString GetSourcePath() const;

    void Render() const;

private:
    struct Impl;
    TEScope<Impl> m_Impl;
};

/// Fixed-capacity gameplay HUD animation table (ForgeAnim: exponential decay & spring dynamics).
class TE_API TimeHUDAnim
{
public:
    TimeHUDAnim();
    ~TimeHUDAnim();

    TimeHUDAnim(const TimeHUDAnim &) = delete;
    TimeHUDAnim &operator=(const TimeHUDAnim &) = delete;

    void BeginFrame(uint64_t frameIndex);
    void Reset();

    float AnimateFloat(const TEString &id, float target, float speed, float dt);
    float SpringFloat(const TEString &id, float target, float stiffness, float damping, float dt);
    TEColor AnimateColor(const TEString &id, const TEColor &target, float speed, float dt);
    void SetFloat(const TEString &id, float value, float velocity = 0.0f);
    void ResetAnim(const TEString &id);
    bool IsAnimating(const TEString &id) const;
    size_t ActiveCount() const;

private:
    struct Impl;
    TEScope<Impl> m_Impl;
};

/// Spatial gamepad / keyboard D-pad navigation coordinator (ForgeNav).
class TE_API TimeHUDNav
{
public:
    TimeHUDNav();
    ~TimeHUDNav();

    TimeHUDNav(const TimeHUDNav &) = delete;
    TimeHUDNav &operator=(const TimeHUDNav &) = delete;

    void BeginFrame();
    void Reset();
    void RegisterFocusable(uint64_t id, const UIRect &bounds);
    uint64_t MoveFocus(uint64_t currentId, TimeHUDNavDir dir) const;
    bool FindItemBounds(uint64_t id, UIRect &outBounds) const;

    void SetFocusRingMode(TimeHUDFocusRingMode mode);
    TimeHUDFocusRingMode GetFocusRingMode() const;
    void SetFocusedID(uint64_t id);
    uint64_t GetFocusedID() const;
    void DrawFocusRing(const UIRect &bounds, float cornerRadius = 6.0f) const;

    /// Stateless Client HUD input processor registration (pure-ECS HUDNavComponent / HUDCanvasComponent)
    static InputProcessorDesc BuildInputProcessorDesc();
    static void RegisterInputProcessor();
    static void UnregisterInputProcessor();
    static void SetActiveEntityManager(EntityManager *em);
    static EntityManager *GetActiveEntityManager();

private:
    struct Impl;
    TEScope<Impl> m_Impl;
};

/// Retained geometry cache for static Gameplay HUD regions (ForgeDrawCache).
class TE_API TimeHUDCache
{
public:
    TimeHUDCache();
    ~TimeHUDCache();

    TimeHUDCache(const TimeHUDCache &) = delete;
    TimeHUDCache &operator=(const TimeHUDCache &) = delete;

    /// Returns true on cache MISS (caller emits geometry and calls EndRegion).
    /// Returns false on cache HIT (cached geometry already replayed into active draw list).
    bool BeginRegion(uint64_t regionId, uint64_t contentHash);
    void EndRegion();
    void Invalidate(uint64_t regionId);
    void InvalidateAll();

    uint32_t GetHitCount() const;
    uint32_t GetMissCount() const;
    void ResetStats();

private:
    struct Impl;
    TEScope<Impl> m_Impl;
};

/// Opt-in AccessKit-style semantics sidecar for accessibility & screen readers (0 bytes when disabled).
class TE_API TimeHUDSemantics
{
public:
    static void SetEnabled(bool enabled);
    static bool IsEnabled();
    static void EmitNode(uint64_t id, uint64_t parentId, TimeHUDSemanticRole role, const UIRect &bounds,
                         const TEString &label, TimeHUDSemanticState state = TimeHUDSemanticState::None);
    static uint32_t GetNodeCount();
};

/// Gameplay HUD font loading & text measurement (embedded MSDF Inter + runtime TTF/OTF via ForgeFont_STB).
class TE_API TimeHUDFont
{
public:
    static UIFontHandle LoadFromFile(const TEString &ttfPath, float pixelHeight = 16.0f, uint32_t atlasSize = 512u);
    static void Unload(UIFontHandle handle);
    static void Push(UIFontHandle handle);
    static void Pop();
    static UIFontHandle Current();
    static TEVector2 MeasureText(const TEString &text, float fontSize = 14.0f, UIFontHandle handle = UI_DEFAULT_FONT);
    static void DrawText(const TEVector2 &pos, const TEString &text, float fontSize, const TEColor &color,
                         UIFontHandle handle = UI_DEFAULT_FONT);
};

/// Gameplay HUD 9-slice skin drawing helper (zero TimeGUI dependency).
class TE_API TimeHUDNineSlice
{
public:
    static void Draw(const UINineSlice &slice, const UIRect &bounds);
    static void Draw(UITextureID texture, const UIRect &bounds, const TEVector4 &borderPx, const TEVector2 &texSize,
                     const TEColor &tint = TEColor(1.0f, 1.0f, 1.0f, 1.0f));
};

/// Flat Gameplay Runtime UI facade (zero TimeGUI dependency — safe in shipped standalone games).
class TE_API TimeHUD
{
public:
    static UIDrawList GetDrawList();
    static UIRect GetViewportRect();
    static void PushViewportClip(const UIRect &rect);
    static void PopViewportClip();
    static TEVector2 GetMousePos();
    static bool IsMouseDown(int32_t button = 0);
    static bool IsMouseClicked(int32_t button = 0);
    static bool IsMouseReleased(int32_t button = 0);
    static float GetDeltaTime();
    static double GetTimeSeconds();
    static uint64_t HashID(const TEString &str);
    static UITextureID CreateTexture(uint32_t width, uint32_t height, const void *pixels, bool isRGBA = true);
    static void DestroyTexture(UITextureID texture);
};
