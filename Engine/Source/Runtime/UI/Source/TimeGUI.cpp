#include "PreRequisites.h"
#include "TimeGUI.hpp"
#include "UIEngine.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

namespace TimeGUI
{

static TimeGUIStyle s_StyleInstance;
static TimeGUIIO s_IOInstance;

// =========================================================================
// Lifecycle Management
// =========================================================================

bool Init(void *nativeWindow) { return UIEngine::Get().Initialize(nativeWindow); }

bool InitOpenGLBackend() { return UIEngine::Get().InitializeRenderBackend(); }

void ShutdownOpenGLBackend() { UIEngine::Get().ShutdownRenderBackend(); }

void BindWidgetThreadContext() { UIEngine::Get().BindThreadContext(); }

void Shutdown() { UIEngine::Get().Shutdown(); }

void PrepareGLFWFrame() { UIEngine::Get().PrepareFrame(); }

void BeginFrame(uint32_t width, uint32_t height) { UIEngine::Get().BeginFrame(width, height); }

void *EndFrame(uint32_t width, uint32_t height) { return UIEngine::Get().EndFrame(width, height); }

void RenderDrawData(void *drawData) { UIEngine::Get().RenderDrawData(drawData); }

// =========================================================================
// Styles & IO
// =========================================================================

void StyleColorsDark()
{
    s_StyleInstance.WindowRounding = 4.0f;
    s_StyleInstance.ChildRounding = 4.0f;
    s_StyleInstance.FrameRounding = 3.0f;
    s_StyleInstance.PopupRounding = 4.0f;
    s_StyleInstance.ScrollbarRounding = 9.0f;
    s_StyleInstance.GrabRounding = 3.0f;
    s_StyleInstance.TabRounding = 4.0f;
    s_StyleInstance.WindowBorderSize = 1.0f;
    s_StyleInstance.FrameBorderSize = 0.0f;
    s_StyleInstance.PopupBorderSize = 1.0f;
    s_StyleInstance.WindowPadding = TEVector2(8.0f, 8.0f);
    s_StyleInstance.FramePadding = TEVector2(4.0f, 3.0f);
    s_StyleInstance.ItemSpacing = TEVector2(8.0f, 4.0f);

    s_StyleInstance.Colors[TimeGUICol_Text] = TEColor(0.90f, 0.90f, 0.90f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_TextDisabled] = TEColor(0.50f, 0.50f, 0.50f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_WindowBg] = TEColor(0.13f, 0.14f, 0.15f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_ChildBg] = TEColor(0.13f, 0.14f, 0.15f, 0.00f);
    s_StyleInstance.Colors[TimeGUICol_PopupBg] = TEColor(0.19f, 0.19f, 0.19f, 0.92f);
    s_StyleInstance.Colors[TimeGUICol_Border] = TEColor(0.25f, 0.25f, 0.25f, 0.50f);
    s_StyleInstance.Colors[TimeGUICol_BorderShadow] = TEColor(0.00f, 0.00f, 0.00f, 0.00f);
    s_StyleInstance.Colors[TimeGUICol_FrameBg] = TEColor(0.20f, 0.21f, 0.22f, 0.54f);
    s_StyleInstance.Colors[TimeGUICol_FrameBgHovered] = TEColor(0.40f, 0.40f, 0.40f, 0.40f);
    s_StyleInstance.Colors[TimeGUICol_FrameBgActive] = TEColor(0.18f, 0.18f, 0.18f, 0.67f);
    s_StyleInstance.Colors[TimeGUICol_TitleBg] = TEColor(0.09f, 0.10f, 0.10f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_TitleBgActive] = TEColor(0.14f, 0.15f, 0.16f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_TitleBgCollapsed] = TEColor(0.00f, 0.00f, 0.00f, 0.51f);
    s_StyleInstance.Colors[TimeGUICol_MenuBarBg] = TEColor(0.14f, 0.14f, 0.14f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_ScrollbarBg] = TEColor(0.02f, 0.02f, 0.02f, 0.53f);
    s_StyleInstance.Colors[TimeGUICol_ScrollbarGrab] = TEColor(0.31f, 0.31f, 0.31f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_ScrollbarGrabHovered] = TEColor(0.41f, 0.41f, 0.41f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_ScrollbarGrabActive] = TEColor(0.51f, 0.51f, 0.51f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_CheckMark] = TEColor(0.94f, 0.94f, 0.94f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_CheckboxSelectedBg] = TEColor(0.24f, 0.28f, 0.35f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_SliderGrab] = TEColor(0.51f, 0.51f, 0.51f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_SliderGrabActive] = TEColor(0.86f, 0.86f, 0.86f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_Button] = TEColor(0.44f, 0.44f, 0.44f, 0.40f);
    s_StyleInstance.Colors[TimeGUICol_ButtonHovered] = TEColor(0.46f, 0.47f, 0.48f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_ButtonActive] = TEColor(0.42f, 0.42f, 0.42f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_Header] = TEColor(0.70f, 0.70f, 0.70f, 0.31f);
    s_StyleInstance.Colors[TimeGUICol_HeaderHovered] = TEColor(0.70f, 0.70f, 0.70f, 0.80f);
    s_StyleInstance.Colors[TimeGUICol_HeaderActive] = TEColor(0.48f, 0.50f, 0.52f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_Separator] = TEColor(0.43f, 0.43f, 0.50f, 0.50f);
    s_StyleInstance.Colors[TimeGUICol_SeparatorHovered] = TEColor(0.72f, 0.72f, 0.72f, 0.78f);
    s_StyleInstance.Colors[TimeGUICol_SeparatorActive] = TEColor(0.51f, 0.51f, 0.51f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_ResizeGrip] = TEColor(0.91f, 0.91f, 0.91f, 0.25f);
    s_StyleInstance.Colors[TimeGUICol_ResizeGripHovered] = TEColor(0.81f, 0.81f, 0.81f, 0.67f);
    s_StyleInstance.Colors[TimeGUICol_ResizeGripActive] = TEColor(0.46f, 0.46f, 0.46f, 0.95f);
    s_StyleInstance.Colors[TimeGUICol_InputTextCursor] = TEColor(1.00f, 1.00f, 1.00f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_Tab] = TEColor(0.18f, 0.20f, 0.22f, 0.86f);
    s_StyleInstance.Colors[TimeGUICol_TabHovered] = TEColor(0.38f, 0.40f, 0.42f, 0.80f);
    s_StyleInstance.Colors[TimeGUICol_TabSelected] = TEColor(0.28f, 0.30f, 0.32f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_TabSelectedOverline] = TEColor(0.00f, 0.00f, 0.00f, 0.00f);
    s_StyleInstance.Colors[TimeGUICol_TabDimmed] = TEColor(0.12f, 0.13f, 0.14f, 0.97f);
    s_StyleInstance.Colors[TimeGUICol_TabDimmedSelected] = TEColor(0.20f, 0.22f, 0.24f, 1.00f);
    s_StyleInstance.Colors[TimeGUICol_DockingPreview] = TEColor(0.25f, 0.28f, 0.34f, 0.40f);
    s_StyleInstance.Colors[TimeGUICol_DockingEmptyBg] = TEColor(0.20f, 0.20f, 0.20f, 1.00f);
}

void StyleColorsClassic() { StyleColorsDark(); }
void StyleColorsLight() { StyleColorsDark(); }

TimeGUIStyle &GetStyle()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetStyle();
    return s_StyleInstance;
}

TimeGUIIO &GetIO()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetIO();
    return s_IOInstance;
}

// =========================================================================
// Windows & Containers
// =========================================================================

bool Begin(const TEString &name, bool *open, TimeGUIWindowFlags flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->Begin(name, open, flags);
    return false;
}

void End()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->End();
}

bool BeginChild(const TEString &strId, const TEVector2 &size, bool border, TimeGUIWindowFlags flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginChild(strId, size, border, flags);
    return false;
}

void EndChild()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndChild();
}

bool BeginMenuBar()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginMenuBar();
    return false;
}

void EndMenuBar()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndMenuBar();
}

bool BeginMenu(const TEString &label, bool enabled)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginMenu(label, enabled);
    return false;
}

void EndMenu()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndMenu();
}

bool MenuItem(const TEString &label, const TEString &shortcut, bool selected, bool enabled)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->MenuItem(label, shortcut, selected, enabled);
    return false;
}

bool MenuItem(const TEString &label, const TEString &shortcut, bool *p_selected, bool enabled)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->MenuItem(label, shortcut, p_selected, enabled);
    return false;
}

// =========================================================================
// Basic Widgets
// =========================================================================

bool Button(const TEString &label, float width, float height) { return Button(label, TEVector2(width, height)); }

TEString CleanLabel(const TEString &label);
static TEMap<TEString, NineSliceSkin> s_NineSliceSkins;

void RegisterNineSliceSkin(const TEString &name, const NineSliceSkin &skin) { s_NineSliceSkins[name] = skin; }

bool HasNineSliceSkin(const TEString &name) { return s_NineSliceSkins.Find(name) != nullptr; }

bool DrawNineSliceSkin(const TEString &name, const TEVector2 &pos, const TEVector2 &size, const TEVector4 &tintCol)
{
    const NineSliceSkin *skin = s_NineSliceSkins.Find(name);
    if (!skin || !skin->TextureID)
        return false;
    DrawImageNineSlice(skin->TextureID, pos, size, skin->Margins, skin->TexSize, tintCol, skin->UVMin, skin->UVMax);
    return true;
}

void ClearNineSliceSkins() { s_NineSliceSkins.Clear(); }

static TEArray<TEVector4> s_ButtonTintStack;
static TEArray<TEPair<TimeGUICol, TEColor>> s_StyleColorStack;

void PushButtonTint(const TEVector4 &tint) { s_ButtonTintStack.Add(tint); }

void PopButtonTint()
{
    if (!s_ButtonTintStack.IsEmpty())
        s_ButtonTintStack.PopBack();
}

bool Button(const TEString &label, const TEVector2 &size)
{
    auto *api = UIEngine::Get().GetUIAPI();
    if (!api)
        return false;

    if (HasNineSliceSkin("ButtonNormal"))
    {
        TEString visible = CleanLabel(label);
        TEVector2 btnSize = size;
        const auto &style = GetStyle();
        if (btnSize.x <= 0.0f || btnSize.y <= 0.0f)
        {
            TEVector2 textSize = CalcTextSize(visible.empty() ? " " : visible.c_str());
            if (btnSize.x <= 0.0f)
                btnSize.x = textSize.x + style.FramePadding.x * 2.0f;
            if (btnSize.y <= 0.0f)
                btnSize.y = textSize.y + style.FramePadding.y * 2.0f;
        }

        bool clicked = api->InvisibleButton(label, btnSize, 0);
        TEVector2 bMin = GetItemRectMin();
        TEVector2 bMax = GetItemRectMax();
        TEVector2 bSize(bMax.x - bMin.x, bMax.y - bMin.y);

        const char *skinName = IsItemActive() ? "ButtonPressed" : (IsItemHovered() ? "ButtonHover" : "ButtonNormal");
        if (!HasNineSliceSkin(skinName))
            skinName = "ButtonNormal";

        if (!s_ButtonTintStack.IsEmpty())
        {
            const TEVector4 &t = s_ButtonTintStack.Back();
            float mul = IsItemActive() ? 0.92f : (IsItemHovered() ? 1.12f : 1.0f);
            TEVector4 tint(t.x * mul, t.y * mul, t.z * mul, t.w);
            DrawNineSliceSkin(skinName, bMin, bSize, tint);
        }
        else
        {
            // Read live pushed TimeGUICol_Button color (supports transparent nav buttons and semantic green/amber/red tints)
            unsigned int liveCol = GetColorU32(TimeGUICol_Button);
            float a = StaticCast<float>((liveCol >> 24) & 0xFF) / 255.0f;
            if (a > 0.05f)
            {
                float r = StaticCast<float>(liveCol & 0xFF) / 255.0f;
                float g = StaticCast<float>((liveCol >> 8) & 0xFF) / 255.0f;
                float b = StaticCast<float>((liveCol >> 16) & 0xFF) / 255.0f;
                // Neutral slate buttons get untinted 9-slice art; semantic colored buttons (red/green/blue/amber/purple) tint the 9-slice
                bool isSemanticTint = (g > r + 0.12f) || (r > g + 0.12f) || (b > r + 0.12f && b > g + 0.05f) ||
                                      (r > 0.45f && g > 0.35f && b < 0.25f) || (r > g + 0.10f && b > g + 0.10f);
                TEVector4 tint = isSemanticTint ? TEVector4(r * 1.35f + 0.2f, g * 1.35f + 0.2f, b * 1.35f + 0.2f, 1.0f)
                                                : TEVector4(1.0f, 1.0f, 1.0f, 1.0f);
                DrawNineSliceSkin(skinName, bMin, bSize, tint);
            }
        }

        if (!visible.empty())
        {
            TEVector2 textSize = CalcTextSize(visible.c_str());
            TEVector2 textPos(bMin.x + (bSize.x - textSize.x) * 0.5f, bMin.y + (bSize.y - textSize.y) * 0.5f);
            unsigned int textCol = ColorConvertFloat4ToU32(style.Colors[TimeGUICol_Text]);
            GetWindowDrawList().AddText(textPos, textCol, visible.c_str());
        }
        return clicked;
    }

    return api->Button(label, size);
}

bool InvisibleButton(const TEString &strId, const TEVector2 &size, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->InvisibleButton(strId, size, flags);
    return false;
}

void TextUnformatted(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TextUnformatted(text);
}

void AlignTextToFramePadding()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->AlignTextToFramePadding();
}

void Text(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Text(text);
}

void TextDisabled(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TextDisabled(text);
}

void TextColored(const TEColor &color, const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TextColored(color, text);
}

void TextColored(const TEVector4 &color, const TEString &text)
{
    TextColored(TEColor(color.x, color.y, color.z, color.w), text);
}

void TextWrapped(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TextWrapped(text);
}

bool Checkbox(const TEString &label, bool *checked)
{
    auto *api = UIEngine::Get().GetUIAPI();
    if (!api)
        return false;

    if (checked && HasNineSliceSkin("CheckboxOn") && HasNineSliceSkin("CheckboxOff"))
    {
        const auto &style = GetStyle();
        TEString visible = CleanLabel(label);
        float boxSz = GetFrameHeight();
        TEVector2 textSize = visible.empty() ? TEVector2(0.0f, 0.0f) : CalcTextSize(visible.c_str());
        float totalW = boxSz + (visible.empty() ? 0.0f : style.ItemSpacing.x + textSize.x);

        bool clicked = api->InvisibleButton(label, TEVector2(totalW, boxSz), 0);
        if (clicked)
            *checked = !(*checked);

        TEVector2 rMin = GetItemRectMin();
        DrawNineSliceSkin(*checked ? "CheckboxOn" : "CheckboxOff", rMin, TEVector2(boxSz, boxSz),
                          IsItemHovered() ? TEVector4(1.0f, 1.0f, 1.0f, 1.0f) : TEVector4(0.92f, 0.92f, 0.92f, 1.0f));

        if (!visible.empty())
        {
            TEVector2 textPos(rMin.x + boxSz + style.ItemSpacing.x, rMin.y + (boxSz - textSize.y) * 0.5f);
            GetWindowDrawList().AddText(textPos, ColorConvertFloat4ToU32(style.Colors[TimeGUICol_Text]), visible.c_str());
        }
        return clicked;
    }

    return api->Checkbox(label, checked);
}

bool RadioButton(const TEString &label, bool active)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        bool pressed = api->RadioButton(label, active);
        TEVector2 rMin = GetItemRectMin();
        float sz = GetFrameHeight();
        if (sz > 4.0f)
        {
            TEVector2 center(rMin.x + sz * 0.5f, rMin.y + sz * 0.5f);
            float radius = (sz * 0.5f) - 2.0f;
            TimeGUIDrawList dl = GetWindowDrawList();
            dl.AddCircleFilled(center, radius, 0xFF1E1917, 20);
            unsigned int borderCol = active ? 0xFFFEBE38 : (IsItemHovered() ? 0xFF907A68 : 0xFF4A423A);
            dl.AddCircle(center, radius, borderCol, 20, 1.5f);
            if (active)
                dl.AddCircleFilled(center, radius * 0.46f, 0xFFFEBE38, 16);
        }
        return pressed;
    }
    return false;
}

bool RadioButton(const TEString &label, int *v, int v_button)
{
    bool active = (v != nullptr) && (*v == v_button);
    bool pressed = RadioButton(label, active);
    if (pressed && v != nullptr)
        *v = v_button;
    return pressed;
}

// =========================================================================
// Sliders & Drags
// =========================================================================

bool DragFloat(const TEString &label, float *value, float speed, float min, float max, const TEString &format,
               int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DragFloat(label, value, speed, min, max, format, flags);
    return false;
}

bool DragFloat2(const TEString &label, float *v, float speed, float min, float max, const TEString &format, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DragFloat2(label, v, speed, min, max, format, flags);
    return false;
}

bool DragFloat3(const TEString &label, float *v, float speed, float min, float max, const TEString &format, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DragFloat3(label, v, speed, min, max, format, flags);
    return false;
}

bool DragFloat4(const TEString &label, float *v, float speed, float min, float max, const TEString &format, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DragFloat4(label, v, speed, min, max, format, flags);
    return false;
}

bool DragInt(const TEString &label, int *v, float speed, int min, int max)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DragInt(label, v, speed, min, max);
    return false;
}

bool InputInt(const TEString &label, int *v, int step, int step_fast, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->InputInt(label, v, step, step_fast, flags);
    return false;
}

static void DrawNineSliceSliderChrome(const TEVector2 &pos, const TEVector2 &size, float t, bool hovered, bool active)
{
    if (!HasNineSliceSkin("SliderTrack") || size.x <= 0.0f || size.y <= 0.0f)
        return;

    float clampedT = Clamp(t, 0.0f, 1.0f);
    float trackH = Max(16.0f, size.y * 0.85f);
    TEVector2 trackPos(pos.x, pos.y + (size.y - trackH) * 0.5f);
    TEVector2 trackSize(size.x, trackH);
    DrawNineSliceSkin("SliderTrack", trackPos, trackSize);

    float fillW = trackSize.x * clampedT;
    if (fillW > 2.0f && HasNineSliceSkin("SliderFill"))
    {
        TimeGUIDrawList dl = GetWindowDrawList();
        dl.PushClipRect(trackPos, TEVector2(trackPos.x + fillW, trackPos.y + trackSize.y), true);
        DrawNineSliceSkin("SliderFill", trackPos, trackSize);
        dl.PopClipRect();
    }

    if (HasNineSliceSkin("SliderKnob"))
    {
        float knobSz = Max(14.0f, size.y - 2.0f);
        float usableW = Max(0.0f, trackSize.x - knobSz);
        float knobX = trackPos.x + usableW * clampedT;
        float knobY = pos.y + (size.y - knobSz) * 0.5f;
        TEVector4 tint = active ? TEVector4(1.15f, 1.15f, 1.15f, 1.0f)
                                : (hovered ? TEVector4(1.08f, 1.08f, 1.08f, 1.0f) : TEVector4(1.0f, 1.0f, 1.0f, 1.0f));
        DrawNineSliceSkin("SliderKnob", TEVector2(knobX, knobY), TEVector2(knobSz, knobSz), tint);
    }
}

static TEString ExtractVisibleLabel(const TEString &label)
{
    int hashIdx = label.Find("##");
    if (hashIdx == 0)
        return "";
    if (hashIdx > 0)
        return label.Substr(0, static_cast<size_t>(hashIdx));
    return label;
}

template <typename TApiCall, typename TParseFn>
static bool SkinnedSliderWithReadout(const TEString &label, float t, const TEString &displayVal,
                                     TApiCall &&apiTrackCall, TParseFn &&parseAndApply)
{
    const bool useSkin = HasNineSliceSkin("SliderTrack");
    if (!useSkin)
        return apiTrackCall(label);

    TEVector2 avail = GetContentRegionAvail();
    float totalW = CalcItemWidth();

    PushID(label.c_str());

    TEString visibleLabel = ExtractVisibleLabel(label);
    if (!visibleLabel.IsEmpty())
    {
        TextUnformatted(visibleLabel);
        SameLine(0.0f, 8.0f);
        avail = GetContentRegionAvail();
    }

    float maxAvailW = Max(96.0f, avail.x);
    float sliderTotalW = (totalW > 0.0f) ? Min(totalW, maxAvailW) : maxAvailW;
    if (!visibleLabel.IsEmpty() && totalW > maxAvailW)
    {
        sliderTotalW = maxAvailW;
    }

    float measuredReadout = CalcTextSize(displayVal).x + 18.0f;
    float maxReadout = Max(68.0f, sliderTotalW * 0.48f);
    float readoutW = Clamp(Max(sliderTotalW * 0.28f, measuredReadout), 46.0f, maxReadout);
    float trackW = Max(36.0f, sliderTotalW - readoutW - 6.0f);

    const TEColor transparent(0.0f, 0.0f, 0.0f, 0.0f);
    PushStyleColor(TimeGUICol_FrameBg, transparent);
    PushStyleColor(TimeGUICol_FrameBgHovered, transparent);
    PushStyleColor(TimeGUICol_FrameBgActive, transparent);
    PushStyleColor(TimeGUICol_SliderGrab, transparent);
    PushStyleColor(TimeGUICol_SliderGrabActive, transparent);
    SetNextItemWidth(trackW);
    bool changed = apiTrackCall("##trk");
    PopStyleColor(5);

    TEVector2 trkMin = GetItemRectMin();
    TEVector2 trkMax = GetItemRectMax();
    DrawNineSliceSliderChrome(trkMin, TEVector2(trkMax.x - trkMin.x, trkMax.y - trkMin.y), t, IsItemHovered(),
                              IsItemActive());

    SameLine(0.0f, 6.0f);
    SetNextItemWidth(readoutW);
    TEString editBuf = displayVal;
    bool committed = InputText("##val", editBuf, TimeGUIInputTextFlags_EnterReturnsTrue | TimeGUIInputTextFlags_CharsDecimal);
    if ((committed || IsItemDeactivatedAfterEdit()) && editBuf != displayVal)
    {
        if (parseAndApply(editBuf))
            changed = true;
    }

    PopID();
    return changed;
}

bool SliderFloat(const TEString &label, float *v, float v_min, float v_max, const TEString &format, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        float denom = (v_max - v_min);
        float t = (v && denom != 0.0f) ? (*v - v_min) / denom : 0.0f;
        const char *fmt = format.IsEmpty() ? "%.2f" : format.c_str();
        TEString displayVal = v ? TEString::Format(fmt, *v) : "0.00";
        return SkinnedSliderWithReadout(
            label, t, displayVal,
            [&](const TEString &trkLabel)
            {
                TEString emptyFmt = HasNineSliceSkin("SliderTrack") ? "" : format;
                return api->SliderFloat(trkLabel, v, v_min, v_max, emptyFmt, flags);
            },
            [&](const TEString &text) -> bool
            {
                if (!v)
                    return false;
                float parsed = Clamp(text.ToFloat(), v_min, v_max);
                if (parsed != *v)
                {
                    *v = parsed;
                    return true;
                }
                return false;
            });
    }
    return false;
}

bool SliderInt(const TEString &label, int *v, int v_min, int v_max, const TEString &format, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        float denom = static_cast<float>(v_max - v_min);
        float t = (v && denom != 0.0f) ? static_cast<float>(*v - v_min) / denom : 0.0f;
        const char *fmt = format.IsEmpty() ? "%d" : format.c_str();
        TEString displayVal = v ? TEString::Format(fmt, *v) : "0";
        return SkinnedSliderWithReadout(
            label, t, displayVal,
            [&](const TEString &trkLabel)
            {
                TEString emptyFmt = HasNineSliceSkin("SliderTrack") ? "" : format;
                return api->SliderInt(trkLabel, v, v_min, v_max, emptyFmt, flags);
            },
            [&](const TEString &text) -> bool
            {
                if (!v)
                    return false;
                int parsed = Clamp(text.ToInt(), v_min, v_max);
                if (parsed != *v)
                {
                    *v = parsed;
                    return true;
                }
                return false;
            });
    }
    return false;
}

bool ColorEdit3(const TEString &label, float *col)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->ColorEdit3(label, col);
    return false;
}

bool ColorEdit4(const TEString &label, float *col, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->ColorEdit4(label, col, flags);
    return false;
}

bool ColorPicker4(const TEString &label, float *col, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->ColorPicker4(label, col, flags);
    return false;
}

bool ColorButton(const TEString &desc_id, const TEVector4 &col, int flags, const TEVector2 &size)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->ColorButton(desc_id, col, flags, size);
    return false;
}

bool SmallButton(const TEString &label)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->SmallButton(label);
    return false;
}

// =========================================================================
// Combos & Selectables
// =========================================================================

static void DrawNineSliceComboChrome(const TEVector2 &rMin, const TEVector2 &rMax, float frameW, bool opened)
{
    if (!HasNineSliceSkin("InputBox"))
        return;

    float boxW = (frameW > 0.0f) ? Min(rMax.x - rMin.x, frameW) : (rMax.x - rMin.x);
    const char *skin = (opened || IsItemHovered() || IsItemActive()) ? "InputBoxFocused" : "InputBox";
    DrawNineSliceSkin(skin, rMin, TEVector2(boxW, rMax.y - rMin.y));
}

bool Combo(const TEString &label, int *currentItem, const char *const items[], int itemsCount,
           int popupMaxHeightInItems)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        float frameW = CalcItemWidth();
        bool changed = api->Combo(label, currentItem, items, itemsCount, popupMaxHeightInItems);
        DrawNineSliceComboChrome(GetItemRectMin(), GetItemRectMax(), frameW, false);
        return changed;
    }
    return false;
}

bool BeginCombo(const TEString &label, const TEString &previewValue, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        float frameW = CalcItemWidth();
        bool opened = api->BeginCombo(label, previewValue, flags);
        DrawNineSliceComboChrome(GetItemRectMin(), GetItemRectMax(), frameW, opened);
        return opened;
    }
    return false;
}

void EndCombo()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndCombo();
}

bool Selectable(const TEString &label, bool selected, int flags, const TEVector2 &size)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->Selectable(label, selected, flags, size);
    return false;
}

bool Selectable(const TEString &label, bool *selected, int flags, const TEVector2 &size)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->Selectable(label, selected, flags, size);
    return false;
}

// =========================================================================
// Input Fields
// =========================================================================

bool InputText(const TEString &label, TEString &value, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        float frameW = CalcItemWidth();
        bool changed = api->InputText(label, value, flags);
        if (HasNineSliceSkin("InputBox"))
        {
            const char *skin = (IsItemActive() || IsItemFocused()) ? "InputBoxFocused" : "InputBox";
            TEVector2 rMin = GetItemRectMin();
            TEVector2 rMax = GetItemRectMax();
            float boxW = (frameW > 0.0f) ? Min(rMax.x - rMin.x, frameW) : (rMax.x - rMin.x);
            DrawNineSliceSkin(skin, rMin, TEVector2(boxW, rMax.y - rMin.y));
        }
        return changed;
    }
    return false;
}

bool InputText(const TEString &label, char *buf, size_t bufSize)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->InputText(label, buf, bufSize, 0);
    return false;
}

bool InputText(const TEString &label, char *buf, size_t bufSize, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->InputText(label, buf, bufSize, flags);
    return false;
}

bool InputTextWithHint(const TEString &label, const TEString &hint, TEString &value, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        float frameW = CalcItemWidth();
        bool changed = api->InputTextWithHint(label, hint, value, flags);
        if (HasNineSliceSkin("InputBox"))
        {
            const char *skin = (IsItemActive() || IsItemFocused()) ? "InputBoxFocused" : "InputBox";
            TEVector2 rMin = GetItemRectMin();
            TEVector2 rMax = GetItemRectMax();
            float boxW = (frameW > 0.0f) ? Min(rMax.x - rMin.x, frameW) : (rMax.x - rMin.x);
            DrawNineSliceSkin(skin, rMin, TEVector2(boxW, rMax.y - rMin.y));
        }
        return changed;
    }
    return false;
}

bool InputTextWithHint(const TEString &label, const char *hint, char *buf, size_t bufSize, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->InputTextWithHint(label, hint, buf, bufSize, flags);
    return false;
}

bool InputTextMultiline(const TEString &label, TEString &value, const TEVector2 &size, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->InputTextMultiline(label, value, size, flags);
    return false;
}

bool InputTextMultiline(const TEString &label, char *buf, size_t bufSize, const TEVector2 &size, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->InputTextMultiline(label, buf, bufSize, size, flags);
    return false;
}

// =========================================================================
// Layout & Spacing
// =========================================================================

void Separator()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Separator();
}

void SeparatorEx(int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SeparatorEx(flags);
}

void Spacing()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Spacing();
}

void NewLine()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->NewLine();
}

void SameLine(float offset_from_start_x, float spacing)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SameLine(offset_from_start_x, spacing);
}

void Dummy(const TEVector2 &size)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Dummy(size);
}

void BeginGroup()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->BeginGroup();
}

void EndGroup()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndGroup();
}

void Indent(float indentW)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Indent(indentW);
}

void Unindent(float indentW)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Unindent(indentW);
}

void Columns(int count, const char *id, bool border)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Columns(count, id, border);
}

void NextColumn()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->NextColumn();
}

void SetColumnWidth(int columnIndex, float width)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetColumnWidth(columnIndex, width);
}

// =========================================================================
// ID & Item Width
// =========================================================================

void PushID(const TEString &strId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushID(strId);
}

void PushID(int intId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushID(intId);
}

void PushID(void *ptrId) { PushID(TEString::Format("%p", ptrId)); }

void PopID()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PopID();
}

unsigned int GetID(const TEString &strId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetID(strId);
    return 0;
}

void PushItemWidth(float itemWidth)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushItemWidth(itemWidth);
}

void PopItemWidth()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PopItemWidth();
}

void PushMultiItemsWidths(int components, float width_full)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushMultiItemsWidths(components, width_full);
}

float CalcItemWidth()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->CalcItemWidth();
    return 0.0f;
}

void BeginDisabled(bool disabled)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->BeginDisabled(disabled);
}

void EndDisabled()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndDisabled();
}

// =========================================================================
// Styling & Fonts
// =========================================================================

void PushStyleColor(TimeGUICol idx, const TEColor &color)
{
    s_StyleColorStack.Add({idx, color});
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushStyleColor(idx, color);
}

void PopStyleColor(int count)
{
    for (int i = 0; i < count && !s_StyleColorStack.IsEmpty(); ++i)
        s_StyleColorStack.PopBack();
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PopStyleColor(count);
}

void PushStyleVar(TimeGUIStyleVar idx, float val)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushStyleVar(idx, val);
}

void PushStyleVar(TimeGUIStyleVar idx, const TEVector2 &val)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushStyleVar(idx, val);
}

void PopStyleVar(int count)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PopStyleVar(count);
}

void PushFont(const TimeGUIFont &font)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PushFont(font.nativeFont);
}

void PopFont()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->PopFont();
}

TimeGUIFont GetDefaultFont()
{
    TimeGUIFont f;
    if (auto *api = UIEngine::Get().GetUIAPI())
        f.nativeFont = api->GetDefaultFont();
    return f;
}

TimeGUITextureID GetFontAtlasTextureID()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetFontAtlasTextureID();
    return nullptr;
}

// =========================================================================
// Tables
// =========================================================================

bool BeginTable(const TEString &strId, int column, int flags, const TEVector2 &outerSize, float innerWidth)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginTable(strId, column, flags, outerSize, innerWidth);
    return false;
}

void EndTable()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndTable();
}

void TableSetupColumn(const TEString &label, int flags, float initWidthOrWeight, unsigned int userId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TableSetupColumn(label, flags, initWidthOrWeight, userId);
}

void TableHeadersRow()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TableHeadersRow();
}

bool TableNextColumn()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->TableNextColumn();
    return false;
}

void TableNextRow(float rowMinHeight, int rowFlags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TableNextRow(rowMinHeight, rowFlags);
}

// =========================================================================
// Trees & Collapsing Headers
// =========================================================================

bool TreeNodeEx(const TEString &label, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->TreeNodeEx(label, flags);
    return false;
}

bool TreeNodeEx(void *ptrId, int flags, const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->TreeNodeEx(ptrId, flags, text);
    return false;
}

void TreePop()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->TreePop();
}

bool CollapsingHeader(const TEString &label, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->CollapsingHeader(label, flags);
    return false;
}

void SetNextItemOpen(bool isOpen)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextItemOpen(isOpen);
}

// =========================================================================
// Popups, Tooltips, Focus & Cursor
// =========================================================================

void OpenPopup(const TEString &strId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->OpenPopup(strId);
}

bool BeginPopup(const TEString &strId, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginPopup(strId, flags);
    return false;
}

bool BeginPopupContextWindow(const TEString &strId, int mouseButton, bool alsoOverItems)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginPopupContextWindow(strId, mouseButton, alsoOverItems);
    return false;
}

bool BeginPopupContextItem(const TEString &strId, int mouseButton)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginPopupContextItem(strId, mouseButton);
    return false;
}

bool BeginPopupModal(const TEString &name, bool *open, TimeGUIWindowFlags flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginPopupModal(name, open, flags);
    return false;
}

void EndPopup()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndPopup();
}

void CloseCurrentPopup()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->CloseCurrentPopup();
}

bool IsPopupOpen(const TEString &strId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsPopupOpen(strId);
    return false;
}

void BeginTooltip()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->BeginTooltip();
}

void EndTooltip()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndTooltip();
}

void SetTooltip(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetTooltip(text);
}

void SetItemTooltip(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetItemTooltip(text);
}

void SetItemDefaultFocus()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetItemDefaultFocus();
}

void SetMouseCursor(int cursorType)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetMouseCursor(cursorType);
}

// =========================================================================
// Drag & Drop
// =========================================================================

bool BeginDragDropSource(int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginDragDropSource(flags);
    return false;
}

bool SetDragDropPayload(const TEString &type, const void *data, size_t size, int cond)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->SetDragDropPayload(type, data, size, cond);
    return false;
}

void EndDragDropSource()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndDragDropSource();
}

bool BeginDragDropTarget()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginDragDropTarget();
    return false;
}

const TimeGUIPayload *AcceptDragDropPayload(const TEString &type, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->AcceptDragDropPayload(type, flags);
    return nullptr;
}

void EndDragDropTarget()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndDragDropTarget();
}

const TimeGUIPayload *GetDragDropPayload()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetDragDropPayload();
    return nullptr;
}

// =========================================================================
// Docking
// =========================================================================

unsigned int DockSpace(unsigned int id, const TEVector2 &size, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DockSpace(id, size, flags);
    return 0;
}

void DockBuilderRemoveNode(unsigned int nodeId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DockBuilderRemoveNode(nodeId);
}

void DockBuilderAddNode(unsigned int nodeId, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DockBuilderAddNode(nodeId, flags);
}

void DockBuilderSetNodeSize(unsigned int nodeId, const TEVector2 &size)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DockBuilderSetNodeSize(nodeId, size);
}

unsigned int DockBuilderSplitNode(unsigned int nodeId, int splitDir, float sizeRatio, unsigned int *outIdDir1,
                                  unsigned int *outIdDir2)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DockBuilderSplitNode(nodeId, splitDir, sizeRatio, outIdDir1, outIdDir2);
    return 0;
}

void DockBuilderDockWindow(const TEString &windowName, unsigned int nodeId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DockBuilderDockWindow(windowName, nodeId);
}

void DockBuilderFinish(unsigned int nodeId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DockBuilderFinish(nodeId);
}

// =========================================================================
// Tabs & Cards
// =========================================================================

bool BeginTabItem(const TEString &label, bool *open, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        bool active = api->BeginTabItem(label, open, flags);
        if (active && HasNineSliceSkin("TabActive"))
        {
            TEVector2 rMin = GetItemRectMin();
            TEVector2 rMax = GetItemRectMax();
            TEVector2 tabSize(rMax.x - rMin.x, rMax.y - rMin.y);
            if (tabSize.x > 0.0f && tabSize.y > 0.0f)
            {
                DrawNineSliceSkin("TabActive", rMin, tabSize, TEVector4(1.0f, 1.0f, 1.0f, 0.55f));
                TimeGUIDrawList dl = GetWindowDrawList();
                dl.AddRectFilled(rMin, TEVector2(rMax.x, rMin.y + 2.0f), 0xFFFEBE38);
            }
        }
        return active;
    }
    return false;
}

void EndTabItem()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndTabItem();
}

bool BeginTabBar(const TEString &strId, int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginTabBar(strId, flags);
    return false;
}

void EndTabBar()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndTabBar();
}

bool BeginProjectCard(const TEString &id, const TEVector2 &size, bool &hovered)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->BeginProjectCard(id, size, hovered);
    return false;
}

void EndProjectCard()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->EndProjectCard();
}

// =========================================================================
// Images
// =========================================================================

void Image(TimeGUITextureID userTextureId, const TEVector2 &size, const TEVector2 &uv0, const TEVector2 &uv1,
           const TEVector4 &tintCol)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->Image(userTextureId, size, uv0, uv1, tintCol);
}

bool ImageButton(const TEString &strId, TimeGUITextureID userTextureId, const TEVector2 &size, const TEVector2 &uv0,
                 const TEVector2 &uv1)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->ImageButton(strId, userTextureId, size, uv0, uv1);
    return false;
}

void InvalidateTexture(TimeGUITextureID userTextureId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->InvalidateTexture(userTextureId);
}

// =========================================================================
// Next Window & Item Controls
// =========================================================================

void SetNextWindowPos(const TEVector2 &pos, TimeGUICond cond, const TEVector2 &pivot)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextWindowPos(pos, cond, pivot);
}

void SetNextWindowSize(const TEVector2 &size, TimeGUICond cond)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextWindowSize(size, cond);
}

void SetNextWindowContentSize(const TEVector2 &size)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextWindowContentSize(size);
}

void SetNextWindowDockID(unsigned int dockId, TimeGUICond cond)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextWindowDockID(dockId, cond);
}

void SetNextWindowViewport(unsigned int viewportId)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextWindowViewport(viewportId);
}

void SetNextItemWidth(float itemWidth)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextItemWidth(itemWidth);
}

void SetNextItemAllowOverlap()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetNextItemAllowOverlap();
}

// =========================================================================
// State, Queries & Input
// =========================================================================

TEVector2 GetCursorPos()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetCursorPos();
    return {0, 0};
}

void SetCursorPos(const TEVector2 &pos)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetCursorPos(pos);
}

float GetCursorPosX()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetCursorPosX();
    return 0.0f;
}

float GetCursorPosY()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetCursorPosY();
    return 0.0f;
}

void SetCursorPosX(float x)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetCursorPosX(x);
}

void SetCursorPosY(float y)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetCursorPosY(y);
}

TEVector2 GetCursorScreenPos()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetCursorScreenPos();
    return {0, 0};
}

void SetCursorScreenPos(const TEVector2 &pos)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetCursorScreenPos(pos);
}

TEVector2 GetWindowSize()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetWindowSize();
    return {0, 0};
}

TEVector2 GetWindowPos()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetWindowPos();
    return {0, 0};
}

float GetWindowWidth()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetWindowWidth();
    return 0.0f;
}

float GetWindowHeight()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetWindowHeight();
    return 0.0f;
}

TEVector2 GetContentRegionAvail()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetContentRegionAvail();
    return {0, 0};
}

float GetFrameHeight()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetFrameHeight();
    return 20.0f;
}

TEVector2 GetWindowContentRegionMin()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetWindowContentRegionMin();
    return {0, 0};
}

TEVector2 GetWindowContentRegionMax()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetWindowContentRegionMax();
    return {0, 0};
}

void SetScrollHereY(float centerYRatio)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetScrollHereY(centerYRatio);
}

float GetScrollY()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetScrollY();
    return 0.0f;
}

float GetScrollMaxY()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetScrollMaxY();
    return 0.0f;
}

void SetScrollY(float scrollY)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetScrollY(scrollY);
}

TEArray<unsigned int> GetInputQueueCharacters()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetInputQueueCharacters();
    return {};
}

void ClearInputQueueCharacters()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->ClearInputQueueCharacters();
}

TEVector2 GetMousePos()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetMousePos();
    return {0, 0};
}

bool IsMouseDown(int button)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsMouseDown(button);
    return false;
}

bool IsMouseReleased(int button)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsMouseReleased(button);
    return false;
}

bool IsMouseClicked(int button, bool repeat)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsMouseClicked(button, repeat);
    return false;
}

bool IsMouseDoubleClicked(int button)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsMouseDoubleClicked(button);
    return false;
}

bool IsMouseDragging(int button, float lock_threshold)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsMouseDragging(button, lock_threshold);
    return false;
}

TEVector2 GetMouseDragDelta(int button, float lock_threshold)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetMouseDragDelta(button, lock_threshold);
    return {0, 0};
}

void ResetMouseDragDelta(int button)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->ResetMouseDragDelta(button);
}

bool IsAnyItemHovered()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsAnyItemHovered();
    return false;
}

bool IsKeyPressed(int key)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsKeyPressed(key);
    return false;
}

double GetTime()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetTime();
    return 0.0;
}

TEVector2 CalcTextSize(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->CalcTextSize(text);
    return {static_cast<float>(text.Length() * 7), 14.0f};
}

bool IsItemDeactivatedAfterEdit()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsItemDeactivatedAfterEdit();
    return false;
}

bool IsItemHovered(int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsItemHovered(flags);
    return false;
}

bool IsItemActive()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsItemActive();
    return false;
}

bool IsItemFocused()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsItemFocused();
    return false;
}

bool IsItemClicked(int mouseButton)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsItemClicked(mouseButton);
    return false;
}

bool IsWindowHovered(int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsWindowHovered(flags);
    return false;
}

bool IsWindowFocused(int flags)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsWindowFocused(flags);
    return false;
}

bool IsWindowAppearing()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->IsWindowAppearing();
    return false;
}

TEVector2 GetItemRectMin()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetItemRectMin();
    return {0, 0};
}

TEVector2 GetItemRectSize()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetItemRectSize();
    return {0, 0};
}

TEVector2 GetItemRectMax()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetItemRectMax();
    return {0, 0};
}

void SetKeyboardFocusHere(int offset)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetKeyboardFocusHere(offset);
}

void SetClipboardText(const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetClipboardText(text);
}

TEString GetClipboardText()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetClipboardText();
    return "";
}

void SetCaretColor(const TEVector4 &color)
{
    s_StyleInstance.Colors[TimeGUICol_InputTextCursor] = TEColor(color.x, color.y, color.z, color.w);
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SetCaretColor(color);
}

TEVector4 GetCaretColor()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->GetCaretColor();
    const TEColor &c = s_StyleInstance.Colors[TimeGUICol_InputTextCursor];
    return TEVector4(c.r, c.g, c.b, c.a);
}

TimeGUIViewport GetMainViewport()
{
    TimeGUIViewport tvp;
    if (auto *api = UIEngine::Get().GetUIAPI())
    {
        tvp.Pos = api->GetMainViewportPos();
        tvp.Size = api->GetMainViewportSize();
        tvp.ID = api->GetMainViewportID();
    }
    else
    {
        tvp.Pos = TEVector2(0.0f, 0.0f);
        tvp.Size = s_IOInstance.DisplaySize;
        tvp.ID = 0;
    }
    return tvp;
}

void PushSuspendedInput(const TEVector2 &stubMousePos) {}
void PopSuspendedInput() {}

void SaveIniSettingsToDisk(const char *ini_filename)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->SaveIniSettingsToDisk(ini_filename);
}

void LoadIniSettingsFromDisk(const char *ini_filename)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->LoadIniSettingsFromDisk(ini_filename);
}

// =========================================================================
// Color Conversions (Pure Math)
// =========================================================================

unsigned int GetColorU32(const TEColor &color)
{
    unsigned int r = (unsigned int)(Clamp01(color.r) * 255.0f + 0.5f);
    unsigned int g = (unsigned int)(Clamp01(color.g) * 255.0f + 0.5f);
    unsigned int b = (unsigned int)(Clamp01(color.b) * 255.0f + 0.5f);
    unsigned int a = (unsigned int)(Clamp01(color.a) * 255.0f + 0.5f);
    return (a << 24) | (b << 16) | (g << 8) | r;
}

unsigned int GetColorU32(TimeGUICol idx, float alpha_mul)
{
    for (int i = StaticCast<int>(s_StyleColorStack.Num()) - 1; i >= 0; --i)
    {
        if (s_StyleColorStack[i].Key == idx)
        {
            TEColor c = s_StyleColorStack[i].Value;
            c.a *= alpha_mul;
            return GetColorU32(c);
        }
    }
    if (idx >= 0 && idx < TimeGUICol_COUNT)
    {
        TEColor c = s_StyleInstance.Colors[idx];
        c.a *= alpha_mul;
        return GetColorU32(c);
    }
    return 0xFFFFFFFF;
}

TEVector4 ColorConvertU32ToFloat4(unsigned int in)
{
    float s = 1.0f / 255.0f;
    return TEVector4((float)(in & 0xFF) * s, (float)((in >> 8) & 0xFF) * s, (float)((in >> 16) & 0xFF) * s,
                     (float)((in >> 24) & 0xFF) * s);
}

unsigned int ColorConvertFloat4ToU32(const TEVector4 &in)
{
    unsigned int r = (unsigned int)(Clamp01(in.x) * 255.0f + 0.5f);
    unsigned int g = (unsigned int)(Clamp01(in.y) * 255.0f + 0.5f);
    unsigned int b = (unsigned int)(Clamp01(in.z) * 255.0f + 0.5f);
    unsigned int a = (unsigned int)(Clamp01(in.w) * 255.0f + 0.5f);
    return (a << 24) | (b << 16) | (g << 8) | r;
}

void ColorConvertHSVtoRGB(float h, float s, float v, float &out_r, float &out_g, float &out_b)
{
    if (s == 0.0f)
    {
        out_r = out_g = out_b = v;
        return;
    }

    h = Mod(h, 1.0f) / (60.0f / 360.0f);
    int i = (int)h;
    float f = h - (float)i;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));

    switch (i)
    {
    case 0:
        out_r = v;
        out_g = t;
        out_b = p;
        break;
    case 1:
        out_r = q;
        out_g = v;
        out_b = p;
        break;
    case 2:
        out_r = p;
        out_g = v;
        out_b = t;
        break;
    case 3:
        out_r = p;
        out_g = q;
        out_b = v;
        break;
    case 4:
        out_r = t;
        out_g = p;
        out_b = v;
        break;
    case 5:
    default:
        out_r = v;
        out_g = p;
        out_b = q;
        break;
    }
}

void ColorConvertRGBtoHSV(float r, float g, float b, float &out_h, float &out_s, float &out_v)
{
    float K = 0.f;
    if (g < b)
    {
        float tmp = g; g = b; b = tmp;
        K = -1.f;
    }
    if (r < g)
    {
        float tmp = r; r = g; g = tmp;
        K = -2.f / 6.f - K;
    }

    float chroma = r - (g < b ? g : b);
    out_h = Abs(K + (g - b) / (6.f * chroma + 1e-20f));
    out_s = chroma / (r + 1e-20f);
    out_v = r;
}

// =========================================================================
// DrawList Commands
// =========================================================================

TimeGUIDrawList CreateDrawList()
{
    TimeGUIDrawList dl;
    if (auto *api = UIEngine::Get().GetUIAPI())
        dl.nativeDrawList = api->DrawListCreate();
    return dl;
}

void DestroyDrawList(TimeGUIDrawList &dl)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListDestroy(dl.nativeDrawList);
    dl.nativeDrawList = nullptr;
}

void RenderDrawList(const TimeGUIDrawList &dl, const TEVector2 &displaySize)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListRender(dl.nativeDrawList, displaySize);
}

TimeGUIDrawList GetBackgroundDrawList()
{
    TimeGUIDrawList dl;
    if (auto *api = UIEngine::Get().GetUIAPI())
        dl.nativeDrawList = api->GetBackgroundDrawList();
    return dl;
}

TimeGUIDrawList GetForegroundDrawList()
{
    TimeGUIDrawList dl;
    if (auto *api = UIEngine::Get().GetUIAPI())
        dl.nativeDrawList = api->GetForegroundDrawList();
    return dl;
}

TimeGUIDrawList GetWindowDrawList()
{
    TimeGUIDrawList dl;
    if (auto *api = UIEngine::Get().GetUIAPI())
        dl.nativeDrawList = api->GetWindowDrawList();
    return dl;
}

void TimeGUIDrawList::AddLine(const TEVector2 &p1, const TEVector2 &p2, unsigned int color, float thickness)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddLine(nativeDrawList, p1, p2, color, thickness);
}

void TimeGUIDrawList::AddRectFilled(const TEVector2 &p1, const TEVector2 &p2, unsigned int color, float rounding)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddRectFilled(nativeDrawList, p1, p2, color, rounding);
}

void TimeGUIDrawList::AddText(const TEVector2 &pos, unsigned int color, const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddText(nativeDrawList, pos, color, text);
}

void TimeGUIDrawList::AddText(const TimeGUIFont &font, float fontSize, const TEVector2 &pos, unsigned int color,
                              const TEString &text)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddText(nativeDrawList, font.nativeFont, fontSize, pos, color, text);
}

void TimeGUIDrawList::AddRect(const TEVector2 &p1, const TEVector2 &p2, unsigned int color, float rounding, int flags,
                              float thickness)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddRect(nativeDrawList, p1, p2, color, rounding, flags, thickness);
}

void TimeGUIDrawList::AddPolyline(const TEVector2 *points, int num_points, unsigned int color, int flags,
                                  float thickness)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddPolyline(nativeDrawList, points, num_points, color, flags, thickness);
}

void TimeGUIDrawList::AddConvexPolyFilled(const TEVector2 *points, int num_points, unsigned int color)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddConvexPolyFilled(nativeDrawList, points, num_points, color);
}

void TimeGUIDrawList::AddTriangleFilled(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3,
                                        unsigned int color)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddTriangleFilled(nativeDrawList, p1, p2, p3, color);
}

void TimeGUIDrawList::AddBezierCubic(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEVector2 &p4,
                                     unsigned int color, float thickness, int num_segments)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddBezierCubic(nativeDrawList, p1, p2, p3, p4, color, thickness, num_segments);
}

void TimeGUIDrawList::AddCallback(void (*callback)(TimeGUIDrawList parent_list, const void *cmd), void *callback_data)
{
}

void TimeGUIDrawList::AddDrawCmd() {}

void TimeGUIDrawList::PushClipRect(const TEVector2 &clip_rect_min, const TEVector2 &clip_rect_max,
                                   bool intersect_with_current_clip_rect)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListPushClipRect(nativeDrawList, clip_rect_min, clip_rect_max, intersect_with_current_clip_rect);
}

void TimeGUIDrawList::PopClipRect()
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListPopClipRect(nativeDrawList);
}

void TimeGUIDrawList::PushTextureID(TimeGUITextureID texture_id)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListPushTextureID(nativeDrawList, texture_id);
}

void TimeGUIDrawList::ResetForNewFrame() {}

void TimeGUIDrawList::AddCircle(const TEVector2 &center, float radius, unsigned int color, int num_segments,
                                float thickness)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddCircle(nativeDrawList, center, radius, color, num_segments, thickness);
}

void TimeGUIDrawList::AddCircleFilled(const TEVector2 &center, float radius, unsigned int color, int num_segments)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddCircleFilled(nativeDrawList, center, radius, color, num_segments);
}

void TimeGUIDrawList::AddQuadFilled(const TEVector2 &p1, const TEVector2 &p2, const TEVector2 &p3, const TEVector2 &p4,
                                    unsigned int color)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddQuadFilled(nativeDrawList, p1, p2, p3, p4, color);
}

void TimeGUIDrawList::AddImage(TimeGUITextureID user_texture_id, const TEVector2 &p_min, const TEVector2 &p_max,
                               const TEVector2 &uv_min, const TEVector2 &uv_max, unsigned int col)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListAddImage(nativeDrawList, user_texture_id, p_min, p_max, uv_min, uv_max, col);
}

void TimeGUIDrawList::SetSamplerNearest(bool nearest)
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        api->DrawListSetSamplerNearest(nativeDrawList, nearest);
}

void DrawImageNineSlice(TimeGUITextureID userTextureId, const TEVector2 &pos, const TEVector2 &size,
                        const TEVector4 &margins, const TEVector2 &texSize, const TEVector4 &tintCol,
                        const TEVector2 &uv0, const TEVector2 &uv1)
{
    if (!userTextureId || size.x <= 0.0f || size.y <= 0.0f)
        return;

    auto drawList = GetWindowDrawList();
    unsigned int col = ColorConvertFloat4ToU32(tintCol);

    float tw = texSize.x > 0.0f ? texSize.x : 100.0f;
    float th = texSize.y > 0.0f ? texSize.y : 100.0f;

    if (size.x <= 0.0f || size.y <= 0.0f)
        return;

    float srcML = margins.x; // Left margin in source texels
    float srcMT = margins.y; // Top margin in source texels
    float srcMR = margins.z; // Right margin in source texels
    float srcMB = margins.w; // Bottom margin in source texels

    float dstML = srcML;
    float dstMT = srcMT;
    float dstMR = srcMR;
    float dstMB = srcMB;

    if (dstML + dstMR > size.x && (dstML + dstMR) > 0.0f)
    {
        float scaleX = size.x / (dstML + dstMR);
        dstML *= scaleX;
        dstMR *= scaleX;
    }
    if (dstMT + dstMB > size.y && (dstMT + dstMB) > 0.0f)
    {
        float scaleY = size.y / (dstMT + dstMB);
        dstMT *= scaleY;
        dstMB *= scaleY;
    }

    float x[4] = {pos.x, pos.x + dstML, pos.x + size.x - dstMR, pos.x + size.x};
    float y[4] = {pos.y, pos.y + dstMT, pos.y + size.y - dstMB, pos.y + size.y};

    float uvW = uv1.x - uv0.x;
    float uvH = uv1.y - uv0.y;
    float u[4] = {uv0.x, uv0.x + (srcML / tw) * uvW, uv1.x - (srcMR / tw) * uvW, uv1.x};
    float v[4] = {uv0.y, uv0.y + (srcMT / th) * uvH, uv1.y - (srcMB / th) * uvH, uv1.y};

    for (int row = 0; row < 3; ++row)
    {
        for (int colIdx = 0; colIdx < 3; ++colIdx)
        {
            TEVector2 pMin(x[colIdx], y[row]);
            TEVector2 pMax(x[colIdx + 1], y[row + 1]);
            TEVector2 uvMin(u[colIdx], v[row]);
            TEVector2 uvMax(u[colIdx + 1], v[row + 1]);

            if (pMax.x > pMin.x && pMax.y > pMin.y)
            {
                drawList.AddImage(userTextureId, pMin, pMax, uvMin, uvMax, col);
            }
        }
    }
}

int TimeGUIDrawList::GetVertexCount() const
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DrawListGetVertexCount(nativeDrawList);
    return 0;
}

int TimeGUIDrawList::GetCommandCount() const
{
    if (auto *api = UIEngine::Get().GetUIAPI())
        return api->DrawListGetCommandCount(nativeDrawList);
    return 0;
}

// =========================================================================
// Composite UI Controls (Clean Engine Facade Helpers)
// =========================================================================

TEString CleanLabel(const TEString &label)
{
    size_t hashPos = label.Find("##");
    if (hashPos != TEString::npos)
        return label.Substr(0, hashPos);
    return label;
}

bool DrawVec3Control(const TEString &label, TEVector &values, float resetValue, float columnWidth)
{
    bool changed = false;
    PushID(label);

    Columns(2);
    SetColumnWidth(0, columnWidth);
    Text(CleanLabel(label));
    NextColumn();

    PushMultiItemsWidths(3, CalcItemWidth());

    const TEVector4 axisX(0.88f, 0.24f, 0.24f, 1.0f);
    const TEVector4 axisY(0.24f, 0.72f, 0.28f, 1.0f);
    const TEVector4 axisZ(0.22f, 0.48f, 0.92f, 1.0f);

    PushButtonTint(axisX);
    PushStyleColor(TimeGUICol_Button, TEColor(0.85f, 0.22f, 0.22f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.95f, 0.30f, 0.30f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.75f, 0.16f, 0.16f, 1.0f));
    if (Button("X", TEVector2(0, 0)))
    {
        values.x = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##X", &values.x, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();
    SameLine();

    PushButtonTint(axisY);
    PushStyleColor(TimeGUICol_Button, TEColor(0.24f, 0.68f, 0.26f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.32f, 0.78f, 0.34f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.18f, 0.58f, 0.20f, 1.0f));
    if (Button("Y", TEVector2(0, 0)))
    {
        values.y = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##Y", &values.y, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();
    SameLine();

    PushButtonTint(axisZ);
    PushStyleColor(TimeGUICol_Button, TEColor(0.22f, 0.46f, 0.88f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.32f, 0.56f, 0.96f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.16f, 0.38f, 0.78f, 1.0f));
    if (Button("Z", TEVector2(0, 0)))
    {
        values.z = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##Z", &values.z, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();

    Columns(1);
    PopID();
    return changed;
}

bool DrawVec2Control(const TEString &label, TEVector2 &values, float resetValue, float columnWidth)
{
    bool changed = false;
    PushID(label);

    Columns(2);
    SetColumnWidth(0, columnWidth);
    Text(CleanLabel(label));
    NextColumn();

    PushMultiItemsWidths(2, CalcItemWidth());

    PushButtonTint(TEVector4(0.88f, 0.24f, 0.24f, 1.0f));
    PushStyleColor(TimeGUICol_Button, TEColor(0.85f, 0.22f, 0.22f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.95f, 0.30f, 0.30f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.75f, 0.16f, 0.16f, 1.0f));
    if (Button("X", TEVector2(0, 0)))
    {
        values.x = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##X", &values.x, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();
    SameLine();

    PushButtonTint(TEVector4(0.24f, 0.72f, 0.28f, 1.0f));
    PushStyleColor(TimeGUICol_Button, TEColor(0.24f, 0.68f, 0.26f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.32f, 0.78f, 0.34f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.18f, 0.58f, 0.20f, 1.0f));
    if (Button("Y", TEVector2(0, 0)))
    {
        values.y = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##Y", &values.y, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();

    Columns(1);
    PopID();
    return changed;
}

bool DrawVec4Control(const TEString &label, TEVector4 &values, float resetValue, float columnWidth)
{
    bool changed = false;
    PushID(label);

    Columns(2);
    SetColumnWidth(0, columnWidth);
    Text(CleanLabel(label));
    NextColumn();

    PushMultiItemsWidths(4, CalcItemWidth());

    PushButtonTint(TEVector4(0.88f, 0.24f, 0.24f, 1.0f));
    PushStyleColor(TimeGUICol_Button, TEColor(0.85f, 0.22f, 0.22f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.95f, 0.30f, 0.30f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.75f, 0.16f, 0.16f, 1.0f));
    if (Button("X", TEVector2(0, 0)))
    {
        values.x = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##X", &values.x, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();
    SameLine();

    PushButtonTint(TEVector4(0.24f, 0.72f, 0.28f, 1.0f));
    PushStyleColor(TimeGUICol_Button, TEColor(0.24f, 0.68f, 0.26f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.32f, 0.78f, 0.34f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.18f, 0.58f, 0.20f, 1.0f));
    if (Button("Y", TEVector2(0, 0)))
    {
        values.y = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##Y", &values.y, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();
    SameLine();

    PushButtonTint(TEVector4(0.22f, 0.48f, 0.92f, 1.0f));
    PushStyleColor(TimeGUICol_Button, TEColor(0.22f, 0.46f, 0.88f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.32f, 0.56f, 0.96f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.16f, 0.38f, 0.78f, 1.0f));
    if (Button("Z", TEVector2(0, 0)))
    {
        values.z = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##Z", &values.z, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();
    SameLine();

    PushButtonTint(TEVector4(0.58f, 0.42f, 0.88f, 1.0f));
    PushStyleColor(TimeGUICol_Button, TEColor(0.55f, 0.40f, 0.80f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.65f, 0.50f, 0.90f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.45f, 0.32f, 0.70f, 1.0f));
    if (Button("W", TEVector2(0, 0)))
    {
        values.w = resetValue;
        changed = true;
    }
    PopStyleColor(3);
    PopButtonTint();

    SameLine();
    if (DragFloat("##W", &values.w, 0.1f, 0.0f, 0.0f, "%.2f"))
        changed = true;
    PopItemWidth();

    Columns(1);
    PopID();
    return changed;
}

bool DrawColorControl(const TEString &label, TEColor &values, float columnWidth)
{
    bool changed = false;
    PushID(label);

    Columns(2);
    SetColumnWidth(0, columnWidth);
    Text(CleanLabel(label));
    NextColumn();

    float col[4] = {values.r, values.g, values.b, values.a};
    if (ColorEdit4("##Color", col))
    {
        values = TEColor(col[0], col[1], col[2], col[3]);
        changed = true;
    }

    Columns(1);
    PopID();
    return changed;
}

bool DrawDeleteButton(const TEString &id, float size, float fontScale)
{
    PushID(id);
    PushStyleColor(TimeGUICol_Button, TEColor(0.8f, 0.1f, 0.15f, 0.7f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.9f, 0.2f, 0.2f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.7f, 0.05f, 0.1f, 1.0f));

    bool clicked = Button("-", TEVector2(size, size));

    PopStyleColor(3);
    PopID();
    return clicked;
}

bool DrawPlusButton(const TEString &id, float size, float fontScale)
{
    PushID(id);
    PushStyleColor(TimeGUICol_Button, TEColor(0.2f, 0.7f, 0.2f, 0.7f));
    PushStyleColor(TimeGUICol_ButtonHovered, TEColor(0.3f, 0.8f, 0.3f, 1.0f));
    PushStyleColor(TimeGUICol_ButtonActive, TEColor(0.15f, 0.6f, 0.15f, 1.0f));

    bool clicked = Button("+", TEVector2(size, size));

    PopStyleColor(3);
    PopID();
    return clicked;
}

} // namespace TimeGUI

// ── Register TimeGUI Scripting Built-ins via T_REGISTER_FUNCTION ────────────
TE_FUNCTION("TimeGUI.Begin", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        return TScriptValue::Bool(TimeGUI::Begin(args[0].ToString()));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.End", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::End();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.BeginChild", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TEVector2 size = (args.size() >= 2) ? args[1].AsVec2() : TEVector2(0.0f, 0.0f);
        bool border = (args.size() >= 3) ? args[2].AsBool() : false;
        return TScriptValue::Bool(TimeGUI::BeginChild(args[0].ToString(), size, border));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.EndChild", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::EndChild();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Text", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::Text(args[0].ToString());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.TextUnformatted", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::TextUnformatted(args[0].ToString());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.TextDisabled", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::TextDisabled(args[0].ToString());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.TextWrapped", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::TextWrapped(args[0].ToString());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Button", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TEVector2 size = (args.size() >= 2) ? args[1].AsVec2() : TEVector2(0.0f, 0.0f);
        return TScriptValue::Bool(TimeGUI::Button(args[0].ToString(), size));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.SmallButton", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        return TScriptValue::Bool(TimeGUI::SmallButton(args[0].ToString()));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.InvisibleButton", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2) {
        return TScriptValue::Bool(TimeGUI::InvisibleButton(args[0].ToString(), args[1].AsVec2()));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.Checkbox", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        bool checked = (args.size() >= 2) ? args[1].AsBool() : false;
        TimeGUI::Checkbox(args[0].ToString(), &checked);
        return TScriptValue::Bool(checked);
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.RadioButton", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2) {
        return TScriptValue::Bool(TimeGUI::RadioButton(args[0].ToString(), args[1].AsBool()));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.InputText", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TEString val = (args.size() >= 2) ? args[1].ToString() : "";
        TimeGUI::InputText(args[0].ToString(), val);
        return TScriptValue::String(val);
    }
    return TScriptValue::String("");
});

TE_FUNCTION("TimeGUI.InputInt", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        int val = (args.size() >= 2) ? static_cast<int>(args[1].AsNumber()) : 0;
        TimeGUI::InputInt(args[0].ToString(), &val);
        return TScriptValue::Number(val);
    }
    return TScriptValue::Number(0);
});

TE_FUNCTION("TimeGUI.SliderFloat", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 3) {
        float val = static_cast<float>(args[1].AsNumber());
        float v_min = static_cast<float>(args[2].AsNumber());
        float v_max = (args.size() >= 4) ? static_cast<float>(args[3].AsNumber()) : 1.0f;
        TimeGUI::SliderFloat(args[0].ToString(), &val, v_min, v_max);
        return TScriptValue::Number(val);
    }
    return TScriptValue::Number(0.0);
});

TE_FUNCTION("TimeGUI.SliderInt", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 3) {
        int val = static_cast<int>(args[1].AsNumber());
        int v_min = static_cast<int>(args[2].AsNumber());
        int v_max = (args.size() >= 4) ? static_cast<int>(args[3].AsNumber()) : 100;
        TimeGUI::SliderInt(args[0].ToString(), &val, v_min, v_max);
        return TScriptValue::Number(val);
    }
    return TScriptValue::Number(0);
});

TE_FUNCTION("TimeGUI.DragFloat", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2) {
        float val = static_cast<float>(args[1].AsNumber());
        float speed = (args.size() >= 3) ? static_cast<float>(args[2].AsNumber()) : 1.0f;
        float v_min = (args.size() >= 4) ? static_cast<float>(args[3].AsNumber()) : 0.0f;
        float v_max = (args.size() >= 5) ? static_cast<float>(args[4].AsNumber()) : 0.0f;
        TimeGUI::DragFloat(args[0].ToString(), &val, speed, v_min, v_max);
        return TScriptValue::Number(val);
    }
    return TScriptValue::Number(0.0);
});

TE_FUNCTION("TimeGUI.DragInt", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2) {
        int val = static_cast<int>(args[1].AsNumber());
        float speed = (args.size() >= 3) ? static_cast<float>(args[2].AsNumber()) : 1.0f;
        int v_min = (args.size() >= 4) ? static_cast<int>(args[3].AsNumber()) : 0;
        int v_max = (args.size() >= 5) ? static_cast<int>(args[4].AsNumber()) : 0;
        TimeGUI::DragInt(args[0].ToString(), &val, speed, v_min, v_max);
        return TScriptValue::Number(val);
    }
    return TScriptValue::Number(0);
});

TE_FUNCTION("TimeGUI.SameLine", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    float offset = (args.size() >= 1) ? static_cast<float>(args[0].AsNumber()) : 0.0f;
    float spacing = (args.size() >= 2) ? static_cast<float>(args[1].AsNumber()) : -1.0f;
    TimeGUI::SameLine(offset, spacing);
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.NewLine", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::NewLine();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Separator", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::Separator();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Spacing", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::Spacing();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Dummy", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::Dummy(args[0].AsVec2());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.BeginGroup", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::BeginGroup();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.EndGroup", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::EndGroup();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Indent", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    float w = (args.size() >= 1) ? static_cast<float>(args[0].AsNumber()) : 0.0f;
    TimeGUI::Indent(w);
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Unindent", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    float w = (args.size() >= 1) ? static_cast<float>(args[0].AsNumber()) : 0.0f;
    TimeGUI::Unindent(w);
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.Columns", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    int count = (args.size() >= 1) ? static_cast<int>(args[0].AsNumber()) : 1;
    bool border = (args.size() >= 2) ? args[1].AsBool() : true;
    TimeGUI::Columns(count, nullptr, border);
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.NextColumn", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::NextColumn();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.SetColumnWidth", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 2) {
        TimeGUI::SetColumnWidth(static_cast<int>(args[0].AsNumber()), static_cast<float>(args[1].AsNumber()));
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.PushItemWidth", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::PushItemWidth(static_cast<float>(args[0].AsNumber()));
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.PopItemWidth", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::PopItemWidth();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.SetNextItemWidth", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::SetNextItemWidth(static_cast<float>(args[0].AsNumber()));
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.BeginDisabled", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    bool disabled = (args.size() >= 1) ? args[0].AsBool() : true;
    TimeGUI::BeginDisabled(disabled);
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.EndDisabled", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::EndDisabled();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.TreeNode", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        return TScriptValue::Bool(TimeGUI::TreeNodeEx(args[0].ToString()));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.TreePop", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::TreePop();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.CollapsingHeader", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        return TScriptValue::Bool(TimeGUI::CollapsingHeader(args[0].ToString()));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.OpenPopup", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::OpenPopup(args[0].ToString());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.BeginPopup", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        return TScriptValue::Bool(TimeGUI::BeginPopup(args[0].ToString()));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.EndPopup", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::EndPopup();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.CloseCurrentPopup", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::CloseCurrentPopup();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.GetWindowWidth", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Number(TimeGUI::GetWindowWidth());
});

TE_FUNCTION("TimeGUI.GetWindowHeight", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Number(TimeGUI::GetWindowHeight());
});

TE_FUNCTION("TimeGUI.GetWindowSize", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Vec2(TimeGUI::GetWindowSize());
});

TE_FUNCTION("TimeGUI.GetWindowPos", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Vec2(TimeGUI::GetWindowPos());
});

TE_FUNCTION("TimeGUI.GetCursorPosX", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Number(TimeGUI::GetCursorPosX());
});

TE_FUNCTION("TimeGUI.GetCursorPosY", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Number(TimeGUI::GetCursorPosY());
});

TE_FUNCTION("TimeGUI.SetCursorPos", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::SetCursorPos(args[0].AsVec2());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.GetMousePos", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Vec2(TimeGUI::GetMousePos());
});

TE_FUNCTION("TimeGUI.GetContentRegionAvail", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Vec2(TimeGUI::GetContentRegionAvail());
});

TE_FUNCTION("TimeGUI.IsItemHovered", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Bool(TimeGUI::IsItemHovered());
});

TE_FUNCTION("TimeGUI.IsItemActive", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Bool(TimeGUI::IsItemActive());
});

TE_FUNCTION("TimeGUI.IsItemClicked", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    int button = (args.size() >= 1) ? static_cast<int>(args[0].AsNumber()) : 0;
    return TScriptValue::Bool(TimeGUI::IsItemClicked(button));
});

TE_FUNCTION("TimeGUI.IsWindowHovered", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Bool(TimeGUI::IsWindowHovered());
});

TE_FUNCTION("TimeGUI.IsWindowFocused", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Bool(TimeGUI::IsWindowFocused());
});

TE_FUNCTION("TimeGUI.GetScrollY", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Number(TimeGUI::GetScrollY());
});

TE_FUNCTION("TimeGUI.GetScrollMaxY", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Number(TimeGUI::GetScrollMaxY());
});

TE_FUNCTION("TimeGUI.SetScrollY", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::SetScrollY(static_cast<float>(args[0].AsNumber()));
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.SetClipboardText", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TimeGUI::SetClipboardText(args[0].ToString());
    }
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.GetClipboardText", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::String(TimeGUI::GetClipboardText());
});

TE_FUNCTION("TimeGUI.BeginMenuBar", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    return TScriptValue::Bool(TimeGUI::BeginMenuBar());
});

TE_FUNCTION("TimeGUI.EndMenuBar", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::EndMenuBar();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.BeginMenu", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        bool enabled = (args.size() >= 2) ? args[1].AsBool() : true;
        return TScriptValue::Bool(TimeGUI::BeginMenu(args[0].ToString(), enabled));
    }
    return TScriptValue::Bool(false);
});

TE_FUNCTION("TimeGUI.EndMenu", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    (void)args;
    TimeGUI::EndMenu();
    return TScriptValue::Nil();
});

TE_FUNCTION("TimeGUI.MenuItem", [](const TEArray<TScriptValue> &args) -> TScriptValue {
    if (args.size() >= 1) {
        TEString shortcut = (args.size() >= 2) ? args[1].ToString() : "";
        bool selected = (args.size() >= 3) ? args[2].AsBool() : false;
        bool enabled = (args.size() >= 4) ? args[3].AsBool() : true;
        return TScriptValue::Bool(TimeGUI::MenuItem(args[0].ToString(), shortcut, selected, enabled));
    }
    return TScriptValue::Bool(false);
});
