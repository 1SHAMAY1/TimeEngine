#pragma once

#include "PreRequisites.h"
#include "UIWidget.hpp"
#include "UIWidgetRegistry.hpp"
#include "Widgets/UIContainers.hpp"
#include "Widgets/UITextBox.hpp"
#include "Widgets/UIToggleSwitch.hpp"
#include "Widgets/UISearchBar.hpp"
#include "Widgets/UITileView.hpp"
#include "Widgets/UITreeView.hpp"
#include "Widgets/UICodeEdit.hpp"
#include "TimeGUI.hpp"

// Helper: always renders textured widgets through 9-slice (default [0,0,0,0] acts as full image).
inline void TEUIDrawTexturedNineSlice(uint32_t textureID, const TEVector2 &pos, const TEVector2 &size,
                                      const UIMargin &margins, const TEVector2 &texSize, const TEVector4 &tint)
{
    if (textureID == 0)
        return;
    TEVector4 m(margins.Left, margins.Top, margins.Right, margins.Bottom);
    TimeGUI::DrawImageNineSlice(reinterpret_cast<TimeGUI::TimeGUITextureID>(static_cast<uintptr_t>(textureID)), pos,
                                size, m, texSize, tint);
}

// =========================================================================
// COMMON: UIText, UIImage (UIButton lives in UIContainers.hpp with 9-slice)
// =========================================================================
TE_CLASS()
class TE_API UIText : public UIWidget
{
    friend struct UIText_Reflector;
public:
    UIText(const TEString &id = "Text") : UIWidget(id), m_Text(id)
    {
        m_Size = {140.0f, 24.0f};
    }

    TEString GetWidgetTypeName() const override { return "UIText"; }

    void SetText(const TEString &text) { m_Text = text; }
    const TEString &GetText() const { return m_Text; }

    void SetColor(const TEVector4 &col) { m_Color = col; }
    const TEVector4 &GetColor() const { return m_Color; }

    void SetReflectedProperty(const TEString &propName, const TScriptValue &val) override
    {
        if (propName == "Text")
            m_Text = val.ToString();
        else if (propName == "Color" && (val.IsVec4() || val.IsColor()))
            m_Color = val.AsVec4();
        else if (propName == "FontSize")
            m_FontSize = Max(8.0f, static_cast<float>(val.AsNumber()));
        else if (propName == "FontPath")
            m_FontPath = val.ToString();
        else
            UIWidget::SetReflectedProperty(propName, val);
    }

    void SetFontSize(float size) { m_FontSize = Max(8.0f, size); }
    float GetFontSize() const { return m_FontSize; }
    void SetFontPath(const TEString &path) { m_FontPath = path; }
    const TEString &GetFontPath() const { return m_FontPath; }

protected:
    void DrawSelf() override
    {
        TimeGUI::TextColored(TEColor(m_Color.x, m_Color.y, m_Color.z, m_Color.w), "%s", m_Text.c_str());
    }

private:
    TE_PROPERTY()
    TEString m_Text;
    TE_PROPERTY()
    TEVector4 m_Color = {0.94f, 0.96f, 0.98f, 1.0f};
    TE_PROPERTY()
    float m_FontSize = 15.0f;
    TE_PROPERTY()
    TEString m_FontPath;
};

TE_CLASS()
class TE_API UIImage : public UIWidget
{
    friend struct UIImage_Reflector;
public:
    UIImage(const TEString &id = "Image") : UIWidget(id)
    {
        m_Size = {120.0f, 120.0f};
    }

    TEString GetWidgetTypeName() const override { return "UIImage"; }

    void SetTexture(uint32_t texId, const UIMargin &margins = UIMargin(), const TEVector2 &texSize = {0.0f, 0.0f})
    {
        m_TextureID = texId;
        m_NineSliceMargins = margins;
        m_TextureSize = texSize;
    }
    void SetTintColor(const TEVector4 &col) { m_Tint = col; }
    const TEVector4 &GetTintColor() const { return m_Tint; }
    void SetNineSliceMargins(const UIMargin &margins) { m_NineSliceMargins = margins; }
    const UIMargin &GetNineSliceMargins() const { return m_NineSliceMargins; }

    void SetReflectedProperty(const TEString &propName, const TScriptValue &val) override
    {
        if (propName == "Color" && (val.IsVec4() || val.IsColor()))
            m_Tint = val.AsVec4();
        else
            UIWidget::SetReflectedProperty(propName, val);
    }

protected:
    void DrawSelf() override
    {
        TEVector2 pos = TimeGUI::GetCursorScreenPos();
        TEVector2 sz(m_Size.x > 0.0f ? m_Size.x : 120.0f, m_Size.y > 0.0f ? m_Size.y : 120.0f);
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        if (m_TextureID != 0)
        {
            TEUIDrawTexturedNineSlice(m_TextureID, pos, sz, m_NineSliceMargins, m_TextureSize, m_Tint);
        }
        else
        {
            dl.AddRectFilled(pos, TEVector2(pos.x + sz.x, pos.y + sz.y),
                             TIMEGUI_COL32(36, 44, 58, 220), 4.0f);
            dl.AddRect(pos, TEVector2(pos.x + sz.x, pos.y + sz.y),
                       TIMEGUI_COL32(90, 130, 180, 180), 4.0f);
            dl.AddText(TEVector2(pos.x + 8.0f, pos.y + sz.y * 0.5f - 7.0f),
                       TIMEGUI_COL32(180, 200, 225, 210), "UIImage");
        }
        TimeGUI::Dummy(sz);
    }

private:
    uint32_t m_TextureID = 0;
    TEVector2 m_TextureSize = {0.0f, 0.0f};
    TE_PROPERTY()
    TEVector4 m_Tint = {1.0f, 1.0f, 1.0f, 1.0f};
    UIMargin m_NineSliceMargins;
};

// =========================================================================
// LAYOUT: UICanvasPanel, UIGridPanel, UISpacer
// =========================================================================
class TE_API UICanvasPanel : public UIWidget
{
public:
    UICanvasPanel(const TEString &id = "CanvasPanel") : UIWidget(id)
    {
        m_Size = {480.0f, 320.0f};
    }
    TEString GetWidgetTypeName() const override { return "UICanvasPanel"; }

    void Draw() override
    {
        if (!m_IsVisible)
            return;
        TEVector2 sz(m_Size.x > 0.0f ? m_Size.x : 480.0f, m_Size.y > 0.0f ? m_Size.y : 320.0f);
        TimeGUI::BeginChild(m_ID, sz, false);
        TEVector2 origin = TimeGUI::GetCursorScreenPos();
        for (size_t i = 0; i < m_Children.Num(); ++i)
        {
            if (m_Children[i] && m_Children[i]->IsVisible())
            {
                const TEVector2 &cp = m_Children[i]->GetPosition();
                TimeGUI::SetCursorScreenPos(TEVector2(origin.x + cp.x, origin.y + cp.y));
                m_Children[i]->Draw();
            }
        }
        TimeGUI::EndChild();
    }
};

class TE_API UIGridPanel : public UIWidget
{
public:
    UIGridPanel(const TEString &id = "GridPanel") : UIWidget(id) {}
    TEString GetWidgetTypeName() const override { return "UIGridPanel"; }

    void SetColumns(int cols) { m_Columns = Max(1, cols); }
    int GetColumns() const { return m_Columns; }

    void Draw() override
    {
        if (!m_IsVisible)
            return;
        if (TimeGUI::BeginTable(("##Grid_" + m_ID).c_str(), Max(1, m_Columns)))
        {
            for (size_t i = 0; i < m_Children.Num(); ++i)
            {
                if (!m_Children[i] || !m_Children[i]->IsVisible())
                    continue;
                TimeGUI::TableNextColumn();
                m_Children[i]->Draw();
            }
            TimeGUI::EndTable();
        }
    }

private:
    int m_Columns = 2;
};

class TE_API UISpacer : public UIWidget
{
public:
    UISpacer(const TEString &id = "Spacer") : UIWidget(id)
    {
        m_Size = {16.0f, 16.0f};
    }
    TEString GetWidgetTypeName() const override { return "UISpacer"; }

protected:
    void DrawSelf() override { TimeGUI::Dummy(m_Size); }
};

// =========================================================================
// INPUT: UICheckBox, UIComboBox (UISlider lives in UIContainers.hpp)
// =========================================================================
TE_CLASS()
class TE_API UICheckBox : public UIWidget
{
    friend struct UICheckBox_Reflector;
public:
    UICheckBox(const TEString &id = "CheckBox") : UIWidget(id), m_Label(id)
    {
        m_Size = {140.0f, 24.0f};
    }
    TEString GetWidgetTypeName() const override { return "UICheckBox"; }

    void SetLabel(const TEString &label) { m_Label = label; }
    const TEString &GetLabel() const { return m_Label; }
    void SetChecked(bool checked) { m_Checked = checked; }
    bool IsChecked() const { return m_Checked; }

    void SetReflectedProperty(const TEString &propName, const TScriptValue &val) override
    {
        if (propName == "Checked")
            m_Checked = val.IsBool() ? val.AsBool() : (val.AsNumber() != 0.0);
        else if (propName == "Text" || propName == "Label")
            m_Label = val.ToString();
        else
            UIWidget::SetReflectedProperty(propName, val);
    }

protected:
    void DrawSelf() override
    {
        if (TimeGUI::Checkbox((m_Label + "##" + m_ID).c_str(), &m_Checked))
        {
            TEArray<TScriptValue> args;
            args.Add(TScriptValue::Bool(m_Checked));
            DispatchEvent("OnToggled", args);
        }
    }

private:
    TE_PROPERTY()
    TEString m_Label;
    TE_PROPERTY()
    bool m_Checked = false;
};

class TE_API UIComboBox : public UIWidget
{
public:
    UIComboBox(const TEString &id = "ComboBox") : UIWidget(id)
    {
        m_Size = {160.0f, 26.0f};
        m_Items.Add("Option A");
        m_Items.Add("Option B");
    }
    TEString GetWidgetTypeName() const override { return "UIComboBox"; }

    void SetItems(const TEArray<TEString> &items) { m_Items = items; }
    const TEArray<TEString> &GetItems() const { return m_Items; }
    void SetSelectedIndex(int idx) { m_SelectedIndex = idx; }
    int GetSelectedIndex() const { return m_SelectedIndex; }

protected:
    void DrawSelf() override
    {
        const char *preview =
            (m_SelectedIndex >= 0 && m_SelectedIndex < static_cast<int>(m_Items.Num()))
                ? m_Items[static_cast<size_t>(m_SelectedIndex)].c_str()
                : "(None)";
        TimeGUI::PushItemWidth(m_Size.x > 0.0f ? m_Size.x : 160.0f);
        if (TimeGUI::BeginCombo(("##" + m_ID).c_str(), preview))
        {
            for (size_t i = 0; i < m_Items.Num(); ++i)
            {
                bool sel = (m_SelectedIndex == static_cast<int>(i));
                if (TimeGUI::Selectable(m_Items[i].c_str(), sel))
                {
                    m_SelectedIndex = static_cast<int>(i);
                    TEArray<TScriptValue> args;
                    args.Add(TScriptValue::Number(static_cast<double>(m_SelectedIndex)));
                    DispatchEvent("OnSelectionChanged", args);
                }
            }
            TimeGUI::EndCombo();
        }
        TimeGUI::PopItemWidth();
    }

private:
    TEArray<TEString> m_Items;
    int m_SelectedIndex = 0;
};

// =========================================================================
// DISPLAY: UIProgressBar
// =========================================================================
TE_CLASS()
class TE_API UIProgressBar : public UIWidget
{
    friend struct UIProgressBar_Reflector;
public:
    UIProgressBar(const TEString &id = "ProgressBar") : UIWidget(id)
    {
        m_Size = {200.0f, 18.0f};
    }
    TEString GetWidgetTypeName() const override { return "UIProgressBar"; }

    void SetPercent(float p) { m_Percent = Clamp(p, 0.0f, 1.0f); }
    float GetPercent() const { return m_Percent; }
    void SetFillColor(const TEVector4 &col) { m_FillColor = col; }
    const TEVector4 &GetFillColor() const { return m_FillColor; }

    void SetReflectedProperty(const TEString &propName, const TScriptValue &val) override
    {
        if (propName == "Percent" || propName == "Value")
            SetPercent(static_cast<float>(val.AsNumber()));
        else if (propName == "Color" && (val.IsVec4() || val.IsColor()))
            m_FillColor = val.AsVec4();
        else
            UIWidget::SetReflectedProperty(propName, val);
    }

protected:
    void DrawSelf() override
    {
        TEVector2 pos = TimeGUI::GetCursorScreenPos();
        TEVector2 sz(m_Size.x > 0.0f ? m_Size.x : 200.0f, m_Size.y > 0.0f ? m_Size.y : 18.0f);
        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 pMax(pos.x + sz.x, pos.y + sz.y);
        dl.AddRectFilled(pos, pMax, TIMEGUI_COL32(28, 34, 46, 235), 4.0f);
        if (m_Percent > 0.001f)
        {
            uint32_t fCol = TIMEGUI_COL32(static_cast<uint8_t>(m_FillColor.x * 255.0f),
                                          static_cast<uint8_t>(m_FillColor.y * 255.0f),
                                          static_cast<uint8_t>(m_FillColor.z * 255.0f),
                                          static_cast<uint8_t>(m_FillColor.w * 255.0f));
            dl.AddRectFilled(TEVector2(pos.x + 1.0f, pos.y + 1.0f),
                             TEVector2(pos.x + Max(4.0f, (sz.x - 2.0f) * m_Percent), pMax.y - 1.0f), fCol, 3.0f);
        }
        dl.AddRect(pos, pMax, TIMEGUI_COL32(78, 96, 128, 190), 4.0f);
        TimeGUI::Dummy(sz);
    }

private:
    TE_PROPERTY()
    float m_Percent = 0.65f;
    TE_PROPERTY()
    TEVector4 m_FillColor = {0.20f, 0.78f, 0.52f, 1.0f};
};

// Self-register organized UE5-style Palette entries
TE_REGISTER_UI_WIDGET(UIText, "Text Block", "Common")
TE_REGISTER_UI_WIDGET(UIImage, "Image (9-Slice)", "Common")
TE_REGISTER_UI_WIDGET(UICanvasPanel, "Canvas Panel", "Layout")
TE_REGISTER_UI_WIDGET(UIGridPanel, "Grid Panel", "Layout")
TE_REGISTER_UI_WIDGET(UISpacer, "Spacer", "Layout")
TE_REGISTER_UI_WIDGET(UICheckBox, "Check Box", "Input")
TE_REGISTER_UI_WIDGET(UIComboBox, "Combo Box", "Input")
TE_REGISTER_UI_WIDGET(UIProgressBar, "Progress Bar", "Display")

inline static bool s_UIContainerWidgets_Reg = []() {
    auto &reg = UIWidgetRegistry::Get();
    reg.Register("UIButton", "Button (9-Slice)", "Common",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UIButton>(id, TEVector2(140.0f, 36.0f), id); });
    reg.Register("UISlider", "Slider", "Input",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UISlider>(id, 0.0f, 1.0f, id); });
    reg.Register("UIBorder", "Border (9-Slice)", "Layout",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UIBorder>(TEOption<TEVector4>(), TEOption<TEVector4>(), TEOption<float>(), id); });
    reg.Register("UIScrollBox", "Scroll Box", "Layout",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UIScrollBox>(TEVector2(240.0f, 160.0f), id); });
    reg.Register("UIStackBox", "Stack Box", "Layout",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UIStackBox>(EUIStackOrientation::Vertical, 4.0f, id); });
    reg.Register("UISizeBox", "Size Box", "Layout",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UISizeBox>(TEVector2(180.0f, 120.0f), id); });
    reg.Register("UITextBox", "Text Box", "Input",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UITextBox>("Enter text...", id); });
    reg.Register("UIToggleSwitch", "Toggle Switch", "Input",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UIToggleSwitch>(false, TEVector2(52.0f, 28.0f), id); });
    reg.Register("UISearchBar", "Search Bar", "Input",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UISearchBar>("Search...", id); });
    reg.Register("UITileView", "Tile View", "Display",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UITileView>(TEVector2(96.0f, 110.0f), id); });
    reg.Register("UITreeView", "Tree View", "Display",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UITreeView>(id); });
    reg.Register("UICodeEdit", "Code Editor", "Advanced",
                 [](const TEString &id) -> TERef<UIWidget> { return CreateRef<UICodeEdit>(id); });
    return true;
}();

// True TimeEngine reflection registration using TE_REGISTER_CLASS_* / TE_REGISTER_CLASS_PROPERTY
// (zero hardcoded metadata structs; works for Bool, Float, Int, String, Vec2, Vec4, Color, Texture, Material, Enum, Struct, AssetRef)
TE_REGISTER_CLASS_BEGIN(UIWidget)
    TE_REGISTER_CLASS_PROPERTY(UIWidget, m_IsVisible, bool)
    TE_REGISTER_CLASS_PROPERTY(UIWidget, m_IsEnabled, bool)
    TE_REGISTER_CLASS_PROPERTY(UIWidget, m_Position, TEVector2)
    TE_REGISTER_CLASS_PROPERTY(UIWidget, m_Size, TEVector2)
TE_REGISTER_CLASS_END(UIWidget)

TE_REGISTER_CLASS_BEGIN_DERIVED(UIText, UIWidget)
    TE_REGISTER_CLASS_PROPERTY(UIText, m_Text, TEString)
    TE_REGISTER_CLASS_PROPERTY(UIText, m_Color, TEVector4)
    TE_REGISTER_CLASS_PROPERTY(UIText, m_FontSize, float)
    TE_REGISTER_CLASS_PROPERTY(UIText, m_FontPath, TEString)
TE_REGISTER_CLASS_END(UIText)

TE_REGISTER_CLASS_BEGIN_DERIVED(UIImage, UIWidget)
    TE_REGISTER_CLASS_PROPERTY(UIImage, m_Tint, TEVector4)
TE_REGISTER_CLASS_END(UIImage)

TE_REGISTER_CLASS_BEGIN_DERIVED(UICheckBox, UIWidget)
    TE_REGISTER_CLASS_PROPERTY(UICheckBox, m_Checked, bool)
    TE_REGISTER_CLASS_PROPERTY(UICheckBox, m_Label, TEString)
TE_REGISTER_CLASS_END(UICheckBox)

TE_REGISTER_CLASS_BEGIN_DERIVED(UIProgressBar, UIWidget)
    TE_REGISTER_CLASS_PROPERTY(UIProgressBar, m_Percent, float)
    TE_REGISTER_CLASS_PROPERTY(UIProgressBar, m_FillColor, TEVector4)
TE_REGISTER_CLASS_END(UIProgressBar)

TE_REGISTER_CLASS_BEGIN_DERIVED(UIButton, UIWidget)
    TE_REGISTER_CLASS_PROPERTY(UIButton, m_Label, TEString)
TE_REGISTER_CLASS_END(UIButton)

TE_REGISTER_CLASS_BEGIN_DERIVED(UISlider, UIWidget)
    TE_REGISTER_CLASS_PROPERTY(UISlider, m_Value, float)
TE_REGISTER_CLASS_END(UISlider)

TE_REGISTER_CLASS_BEGIN_DERIVED(UIBorder, UIWidget)
TE_REGISTER_CLASS_END(UIBorder)
