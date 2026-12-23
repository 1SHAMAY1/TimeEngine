#pragma once
#include "UIWidget.hpp"

// =========================================================================
// UIScrollBox - Scrollable container
// =========================================================================
class TE_API UIScrollBox : public UIWidget
{
public:
    UIScrollBox(const TEVector2 &size = {0.0f, 0.0f}, const TEString &id = "##UIScrollBox") : UIWidget(id)
    {
        m_Size = size;
    }

    void Draw() override
    {
        if (!m_IsVisible)
            return;
        TimeGUI::BeginChild(m_ID, m_Size, false, TimeGUIWindowFlags_AlwaysVerticalScrollbar);
        DrawSelf();
        for (auto &child : m_Children)
        {
            if (child && child->IsVisible())
                child->Draw();
        }
        TimeGUI::EndChild();
    }

protected:
    void DrawSelf() override {}
};

// =========================================================================
// UIStackBox - Flow Stack container (Horizontal / Vertical)
// =========================================================================
enum class EUIStackOrientation
{
    Vertical,
    Horizontal
};

class TE_API UIStackBox : public UIWidget
{
public:
    UIStackBox(EUIStackOrientation orientation = EUIStackOrientation::Vertical, float spacing = 4.0f,
               const TEString &id = "##UIStackBox")
        : UIWidget(id), m_Orientation(orientation), m_Spacing(spacing)
    {
    }

    void SetOrientation(EUIStackOrientation orientation) { m_Orientation = orientation; }
    EUIStackOrientation GetOrientation() const { return m_Orientation; }

    void SetSpacing(float spacing) { m_Spacing = spacing; }
    float GetSpacing() const { return m_Spacing; }

    void Draw() override
    {
        if (!m_IsVisible)
            return;

        TimeGUI::BeginGroup();
        DrawSelf();
        for (size_t i = 0; i < m_Children.Num(); ++i)
        {
            auto &child = m_Children[i];
            if (child && child->IsVisible())
            {
                if (i > 0 && m_Orientation == EUIStackOrientation::Horizontal)
                {
                    TimeGUI::SameLine(0.0f, m_Spacing);
                }
                child->Draw();
            }
        }
        TimeGUI::EndGroup();
    }

protected:
    void DrawSelf() override {}

private:
    EUIStackOrientation m_Orientation = EUIStackOrientation::Vertical;
    float m_Spacing = 4.0f;
};

// =========================================================================
// UIBorder - Glass styled card container with Optional 9-Slice Support
// =========================================================================
TE_CLASS()
class TE_API UIBorder : public UIWidget
{
public:
    GENERATED_BODY(UIBorder)
    UIBorder(const TEOption<TEVector4> &bgColor = {}, const TEOption<TEVector4> &borderColor = {},
             const TEOption<float> &rounding = {}, const TEString &id = "##UIBorder")
        : UIWidget(id), m_BgColor(bgColor), m_BorderColor(borderColor), m_Rounding(rounding)
    {
    }

    void SetCustomBackgroundColor(const TEOption<TEVector4> &col) { m_BgColor = col; }
    const TEOption<TEVector4> &GetCustomBackgroundColor() const { return m_BgColor; }

    void SetCustomBorderColor(const TEOption<TEVector4> &col) { m_BorderColor = col; }
    const TEOption<TEVector4> &GetCustomBorderColor() const { return m_BorderColor; }

    void SetCustomRounding(const TEOption<float> &rounding) { m_Rounding = rounding; }
    const TEOption<float> &GetCustomRounding() const { return m_Rounding; }

    void SetPadding(const TEVector2 &pad)
    {
        m_Padding = pad;
        m_PaddingMargin = UIMargin(pad.x, pad.y, pad.x, pad.y);
    }
    const TEVector2 &GetPadding() const { return m_Padding; }

    void SetPaddingMargin(const UIMargin &pad)
    {
        m_PaddingMargin = pad;
        m_Padding = TEVector2(pad.Left, pad.Top);
    }
    const UIMargin &GetPaddingMargin() const { return m_PaddingMargin; }

    void SetNineSliceTexture(uint32_t textureId, const UIMargin &margins, const TEVector2 &texSize = {0.0f, 0.0f})
    {
        m_TextureID = textureId;
        m_NineSliceMargins = margins;
        m_TextureSize = texSize;
    }

    uint32_t GetNineSliceTexture() const { return m_TextureID; }
    const UIMargin &GetNineSliceMargins() const { return m_NineSliceMargins; }

    void Draw() override
    {
        if (!m_IsVisible)
            return;

        if (m_TextureID != 0)
        {
            TEVector2 screenPos = TimeGUI::GetCursorScreenPos();
            TEVector4 margins(m_NineSliceMargins.Left, m_NineSliceMargins.Top, m_NineSliceMargins.Right,
                              m_NineSliceMargins.Bottom);
            TimeGUI::DrawImageNineSlice(
                reinterpret_cast<TimeGUI::TimeGUITextureID>(static_cast<uintptr_t>(m_TextureID)), screenPos, m_Size,
                margins, m_TextureSize, m_BgColor.value_or(TEVector4(1.0f, 1.0f, 1.0f, 1.0f)));
        }

        int pushedVars = 0;
        int pushedCols = 0;

        if (m_Rounding.has_value())
        {
            TimeGUI::PushStyleVar(TimeGUIStyleVar_ChildRounding, m_Rounding.value());
            pushedVars++;
        }
        TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, m_Padding);
        pushedVars++;

        if (m_TextureID == 0 && m_BgColor.has_value())
        {
            TimeGUI::PushStyleColor(TimeGUICol_ChildBg, m_BgColor.value());
            pushedCols++;
        }
        if (m_BorderColor.has_value())
        {
            TimeGUI::PushStyleColor(TimeGUICol_Border, m_BorderColor.value());
            pushedCols++;
        }

        TimeGUI::BeginChild(m_ID, m_Size, m_TextureID == 0);
        TEVector2 childOrigin = TimeGUI::GetCursorScreenPos();
        TEVector2 parentSz = (m_Size.x > 0.0f && m_Size.y > 0.0f) ? m_Size : TimeGUI::GetContentRegionAvail();
        TEVector2 innerOrigin(childOrigin.x, childOrigin.y);
        TEVector2 innerSize(Max(0.0f, parentSz.x - m_PaddingMargin.Left - m_PaddingMargin.Right),
                            Max(0.0f, parentSz.y - m_PaddingMargin.Top - m_PaddingMargin.Bottom));

        DrawSelf();
        for (auto &child : m_Children)
        {
            if (!child || !child->IsVisible())
                continue;

            const UICanvasSlot &slot = child->GetCanvasSlot();
            bool hasStretchOrAnchor = (slot.Anchors.Minimum.x != 0.0f || slot.Anchors.Minimum.y != 0.0f ||
                                       slot.Anchors.Maximum.x != 0.0f || slot.Anchors.Maximum.y != 0.0f);
            TEVector2 drawPos = child->GetPosition();
            if (hasStretchOrAnchor)
            {
                UICanvasSlot eff = slot;
                if (eff.Anchors.Minimum.x == eff.Anchors.Maximum.x && child->GetSize().x > 0.0f)
                    eff.Offsets.Right = child->GetSize().x;
                if (eff.Anchors.Minimum.y == eff.Anchors.Maximum.y && child->GetSize().y > 0.0f)
                    eff.Offsets.Bottom = child->GetSize().y;
                TEVector4 rect = eff.ResolveRect(innerSize);
                drawPos = TEVector2(rect.x, rect.y);
                if (eff.Anchors.Minimum.x != eff.Anchors.Maximum.x || eff.Anchors.Minimum.y != eff.Anchors.Maximum.y)
                    child->SetSize(TEVector2(Max(1.0f, rect.z), Max(1.0f, rect.w)));
            }

            TEVector2 savedCursor = TimeGUI::GetCursorScreenPos();
            TimeGUI::SetCursorScreenPos(innerOrigin + drawPos);
            child->Draw();
            TimeGUI::SetCursorScreenPos(savedCursor);
            TimeGUI::Dummy(TEVector2(0.0f, 0.0f));
        }
        TimeGUI::EndChild();

        if (pushedCols > 0)
            TimeGUI::PopStyleColor(pushedCols);
        if (pushedVars > 0)
            TimeGUI::PopStyleVar(pushedVars);
    }

protected:
    void DrawSelf() override {}

private:
    TEOption<TEVector4> m_BgColor;
    TEOption<TEVector4> m_BorderColor;
    TEOption<float> m_Rounding;
    TEVector2 m_Padding = {8.0f, 8.0f};
    UIMargin m_PaddingMargin = {8.0f, 8.0f, 8.0f, 8.0f};

    uint32_t m_TextureID = 0;
    UIMargin m_NineSliceMargins;
    TEVector2 m_TextureSize = {0.0f, 0.0f};
};

// =========================================================================
// UISizeBox - Enforces explicit dimensions
// =========================================================================
class TE_API UISizeBox : public UIWidget
{
public:
    UISizeBox(const TEVector2 &explicitSize, const TEString &id = "##UISizeBox") : UIWidget(id)
    {
        m_Size = explicitSize;
    }

    void Draw() override
    {
        if (!m_IsVisible)
            return;
        TimeGUI::BeginChild(m_ID, m_Size, false);
        DrawSelf();
        for (auto &child : m_Children)
        {
            if (child && child->IsVisible())
                child->Draw();
        }
        TimeGUI::EndChild();
    }

protected:
    void DrawSelf() override {}
};

// =========================================================================
// UIButton - Modular Action Button with Per-Instance Customization & Input Glyph Badges
// =========================================================================
TE_CLASS()
class TE_API UIButton : public UIWidget
{
public:
    GENERATED_BODY(UIButton)
    UIButton(const TEString &label, const TEVector2 &size = {0.0f, 0.0f}, const TEString &id = "")
        : UIWidget(id.empty() ? label : id), m_Label(label)
    {
        m_Size = size;
    }

    void SetLabel(const TEString &label) { m_Label = label; }
    const TEString &GetLabel() const { return m_Label; }

    void SetInputActionName(const TEString &actionName) { m_InputActionName = actionName; }
    const TEString &GetInputActionName() const { return m_InputActionName; }

    void SetNineSliceTexture(uint32_t textureId, const UIMargin &margins = UIMargin(),
                             const TEVector2 &texSize = {0.0f, 0.0f})
    {
        m_TextureID = textureId;
        m_NineSliceMargins = margins;
        m_TextureSize = texSize;
    }
    void SetNineSliceMargins(const UIMargin &margins) { m_NineSliceMargins = margins; }
    const UIMargin &GetNineSliceMargins() const { return m_NineSliceMargins; }

    TEString GetWidgetTypeName() const override { return "UIButton"; }

    void SetReflectedProperty(const TEString &propName, const TScriptValue &val) override
    {
        if (propName == "Text" || propName == "Label")
            m_Label = val.ToString();
        else if (propName == "Color" && (val.IsVec4() || val.IsColor()))
            m_CustomNormalColor = val.AsVec4();
        else
            UIWidget::SetReflectedProperty(propName, val);
    }

    // Per-Instance Style Overrides
    void SetCustomNormalColor(const TEOption<TEVector4> &col) { m_CustomNormalColor = col; }
    const TEOption<TEVector4> &GetCustomNormalColor() const { return m_CustomNormalColor; }

    void SetCustomHoveredColor(const TEOption<TEVector4> &col) { m_CustomHoveredColor = col; }
    const TEOption<TEVector4> &GetCustomHoveredColor() const { return m_CustomHoveredColor; }

    void SetCustomActiveColor(const TEOption<TEVector4> &col) { m_CustomActiveColor = col; }
    const TEOption<TEVector4> &GetCustomActiveColor() const { return m_CustomActiveColor; }

    void SetCustomTextColor(const TEOption<TEVector4> &col) { m_CustomTextColor = col; }
    const TEOption<TEVector4> &GetCustomTextColor() const { return m_CustomTextColor; }

    void SetCustomRounding(const TEOption<float> &rounding) { m_CustomRounding = rounding; }
    const TEOption<float> &GetCustomRounding() const { return m_CustomRounding; }

protected:
    void DrawSelf() override
    {
        int pushedCols = 0;
        int pushedVars = 0;

        if (m_CustomNormalColor.has_value())
        {
            TimeGUI::PushStyleColor(TimeGUICol_Button, m_CustomNormalColor.value());
            pushedCols++;
        }
        if (m_CustomHoveredColor.has_value())
        {
            TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, m_CustomHoveredColor.value());
            pushedCols++;
        }
        if (m_CustomActiveColor.has_value())
        {
            TimeGUI::PushStyleColor(TimeGUICol_ButtonActive, m_CustomActiveColor.value());
            pushedCols++;
        }
        if (m_CustomTextColor.has_value())
        {
            TimeGUI::PushStyleColor(TimeGUICol_Text, m_CustomTextColor.value());
            pushedCols++;
        }
        if (m_CustomRounding.has_value())
        {
            TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, m_CustomRounding.value());
            pushedVars++;
        }

        TEString displayLabel = m_Label;
        if (!m_InputActionName.empty())
        {
            displayLabel = "[" + m_InputActionName + "] " + m_Label;
        }

        bool clicked = false;
        if (m_TextureID != 0)
        {
            TEVector2 pos = TimeGUI::GetCursorScreenPos();
            TEVector2 sz(m_Size.x > 0.0f ? m_Size.x : 120.0f, m_Size.y > 0.0f ? m_Size.y : 35.0f);
            clicked = TimeGUI::InvisibleButton(displayLabel + "##" + m_ID, sz, 0);
            float mul = TimeGUI::IsItemActive() ? 0.88f : (TimeGUI::IsItemHovered() ? 1.12f : 1.0f);
            TEVector4 baseCol =
                m_CustomNormalColor.has_value() ? m_CustomNormalColor.value() : TEVector4(1.0f, 1.0f, 1.0f, 1.0f);
            TEVector4 tint(Clamp(baseCol.x * mul, 0.0f, 1.0f), Clamp(baseCol.y * mul, 0.0f, 1.0f),
                           Clamp(baseCol.z * mul, 0.0f, 1.0f), baseCol.w);
            TEVector4 m(m_NineSliceMargins.Left, m_NineSliceMargins.Top, m_NineSliceMargins.Right,
                        m_NineSliceMargins.Bottom);
            TimeGUI::DrawImageNineSlice(
                reinterpret_cast<TimeGUI::TimeGUITextureID>(static_cast<uintptr_t>(m_TextureID)), pos, sz, m,
                m_TextureSize, tint);
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            TEVector2 tSz = TimeGUI::CalcTextSize(displayLabel);
            dl.AddText(TEVector2(pos.x + (sz.x - tSz.x) * 0.5f, pos.y + (sz.y - tSz.y) * 0.5f),
                       TIMEGUI_COL32(255, 255, 255, 255), displayLabel.c_str());
        }
        else
        {
            clicked = TimeGUI::Button(displayLabel + "##" + m_ID, m_Size);
        }

        if (clicked)
        {
            if (OnClicked)
                OnClicked(this);
            DispatchEvent("OnClicked");
        }
        if (TimeGUI::IsItemHovered())
        {
            if (OnHovered)
                OnHovered(this);
            DispatchEvent("OnHovered");
        }

        if (pushedCols > 0)
            TimeGUI::PopStyleColor(pushedCols);
        if (pushedVars > 0)
            TimeGUI::PopStyleVar(pushedVars);
    }

private:
    TE_PROPERTY()
    TEString m_Label;
    TEString m_InputActionName;
    TEOption<TEVector4> m_CustomNormalColor;
    TEOption<TEVector4> m_CustomHoveredColor;
    TEOption<TEVector4> m_CustomActiveColor;
    TEOption<TEVector4> m_CustomTextColor;
    TEOption<float> m_CustomRounding;
    uint32_t m_TextureID = 0;
    TEVector2 m_TextureSize = {0.0f, 0.0f};
    UIMargin m_NineSliceMargins;
};

// =========================================================================
// UISlider - Float / Value control with Per-Instance Customization
// =========================================================================
TE_CLASS()
class TE_API UISlider : public UIWidget
{
public:
    GENERATED_BODY(UISlider)
    UISlider(const TEString &label, float minVal = 0.0f, float maxVal = 1.0f, const TEString &id = "")
        : UIWidget(id.empty() ? label : id), m_Label(label), m_Min(minVal), m_Max(maxVal)
    {
    }

    void SetValue(float val) { m_Value = val; }
    float GetValue() const { return m_Value; }

    void SetRange(float minVal, float maxVal)
    {
        m_Min = minVal;
        m_Max = maxVal;
    }

    // Per-Instance Style Overrides
    void SetCustomFrameBg(const TEOption<TEVector4> &col) { m_CustomFrameBg = col; }
    const TEOption<TEVector4> &GetCustomFrameBg() const { return m_CustomFrameBg; }

    void SetCustomGrabColor(const TEOption<TEVector4> &col) { m_CustomGrabColor = col; }
    const TEOption<TEVector4> &GetCustomGrabColor() const { return m_CustomGrabColor; }

    void SetCustomGrabActiveColor(const TEOption<TEVector4> &col) { m_CustomGrabActiveColor = col; }
    const TEOption<TEVector4> &GetCustomGrabActiveColor() const { return m_CustomGrabActiveColor; }

    void SetCustomTextColor(const TEOption<TEVector4> &col) { m_CustomTextColor = col; }
    const TEOption<TEVector4> &GetCustomTextColor() const { return m_CustomTextColor; }

    void SetCustomRounding(const TEOption<float> &rounding) { m_CustomRounding = rounding; }
    const TEOption<float> &GetCustomRounding() const { return m_CustomRounding; }

    TEFunction<void(float)> OnValueChanged;

    TEString GetWidgetTypeName() const override { return "UISlider"; }

    void SetReflectedProperty(const TEString &propName, const TScriptValue &val) override
    {
        if (propName == "Value")
            m_Value = Clamp(static_cast<float>(val.AsNumber()), m_Min, m_Max);
        else
            UIWidget::SetReflectedProperty(propName, val);
    }

protected:
    void DrawSelf() override
    {
        int pushedCols = 0;
        int pushedVars = 0;

        if (m_CustomFrameBg.HasValue())
        {
            TimeGUI::PushStyleColor(TimeGUICol_FrameBg, TEColor(m_CustomFrameBg.Value()));
            pushedCols++;
        }
        if (m_CustomGrabColor.HasValue())
        {
            TimeGUI::PushStyleColor(TimeGUICol_SliderGrab, TEColor(m_CustomGrabColor.Value()));
            pushedCols++;
        }
        if (m_CustomGrabActiveColor.HasValue())
        {
            TimeGUI::PushStyleColor(TimeGUICol_SliderGrabActive, TEColor(m_CustomGrabActiveColor.Value()));
            pushedCols++;
        }
        if (m_CustomTextColor.HasValue())
        {
            TimeGUI::PushStyleColor(TimeGUICol_Text, TEColor(m_CustomTextColor.Value()));
            pushedCols++;
        }
        if (m_CustomRounding.HasValue())
        {
            TimeGUI::PushStyleVar(TimeGUIStyleVar_GrabRounding, m_CustomRounding.Value());
            pushedVars++;
        }

        if (m_Size.x > 0.0f)
            TimeGUI::SetNextItemWidth(m_Size.x);

        if (TimeGUI::SliderFloat(m_Label + "##" + m_ID, &m_Value, m_Min, m_Max))
        {
            if (OnValueChanged)
                OnValueChanged(m_Value);
            TEArray<TScriptValue> args;
            args.Add(TScriptValue::Number(static_cast<double>(m_Value)));
            DispatchEvent("OnValueChanged", args);
        }

        if (pushedCols > 0)
            TimeGUI::PopStyleColor(pushedCols);
        if (pushedVars > 0)
            TimeGUI::PopStyleVar(pushedVars);
    }

private:
    TE_PROPERTY()
    TEString m_Label;
    TE_PROPERTY()
    float m_Value = 0.0f;
    float m_Min = 0.0f;
    float m_Max = 1.0f;

    TEOption<TEVector4> m_CustomFrameBg;
    TEOption<TEVector4> m_CustomGrabColor;
    TEOption<TEVector4> m_CustomGrabActiveColor;
    TEOption<TEVector4> m_CustomTextColor;
    TEOption<float> m_CustomRounding;
    uint32_t m_TextureID = 0;
    TEVector2 m_TextureSize = {0.0f, 0.0f};
    UIMargin m_NineSliceMargins;
};
