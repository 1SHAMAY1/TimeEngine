#include "PreRequisites.h"
#include "Widgets/UITextBox.hpp"
#include "ShortcutManager.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

UITextBox::UITextBox(const TEString &placeholder, const TEString &id) : m_ID(id), m_Placeholder(placeholder)
{
    m_Text.Reserve(256);
    SetupShortcutListener();
}

UITextBox::~UITextBox() { RemoveShortcutListener(); }

void UITextBox::SetupShortcutListener()
{
    m_ListenerName = "UITextBox_" + m_ID;
    ShortcutManager::AddListener(m_ListenerName,
                                 [this](const TEString &shortcutId) -> bool
                                 {
                                     if (!m_IsFocused)
                                         return false;

                                     if (shortcutId == "Editor_SelectAll")
                                     {
                                         SelectAll();
                                         return true;
                                     }
                                     else if (shortcutId == "Editor_Copy")
                                     {
                                         Copy();
                                         return true;
                                     }
                                     else if (shortcutId == "Editor_Cut")
                                     {
                                         Cut();
                                         return true;
                                     }
                                     else if (shortcutId == "Editor_Paste")
                                     {
                                         Paste();
                                         return true;
                                     }
                                     else if (shortcutId == "Editor_Undo")
                                     {
                                         Undo();
                                         return true;
                                     }
                                     else if (shortcutId == "Editor_Redo")
                                     {
                                         Redo();
                                         return true;
                                     }
                                     return false;
                                 });
}

void UITextBox::RemoveShortcutListener() { ShortcutManager::RemoveListener(m_ListenerName); }

void UITextBox::SetText(const TEString &text)
{
    if (m_Text != text)
    {
        m_Text = text;
        if (m_Text.Capacity() < 256)
            m_Text.Reserve(256);
        if (OnTextChanged)
            OnTextChanged(m_Text);
    }
}

void UITextBox::Clear() { SetText(""); }

void UITextBox::Focus() { m_FocusRequested = true; }

void UITextBox::SelectAll() { m_SelectAllRequested = true; }

static TEString s_InternalClipboard;

void UITextBox::Copy()
{
    if (!m_Text.empty())
    {
        s_InternalClipboard = m_Text;
    }
}

void UITextBox::Cut()
{
    if (!m_ReadOnly && !m_Text.empty())
    {
        s_InternalClipboard = m_Text;
        Clear();
    }
}

void UITextBox::Paste()
{
    if (!m_ReadOnly && !s_InternalClipboard.empty())
    {
        SetText(s_InternalClipboard);
    }
}

void UITextBox::Undo()
{
    // Handled by native text input layer
}

void UITextBox::Redo()
{
    // Handled by native text input layer
}

void UITextBox::DrawSelf()
{
    if (m_Text.Capacity() < 256)
        m_Text.Reserve(256);

    const bool hasCustomStyle = m_CustomBgColor.has_value() || m_CustomBorderColor.has_value() ||
                                m_CustomTextColor.has_value() || m_CustomRounding.has_value();

    if (m_FocusRequested)
    {
        TimeGUI::SetKeyboardFocusHere();
        m_FocusRequested = false;
    }

    if (m_SelectAllRequested)
    {
        m_SelectAllRequested = false;
    }

    const TimeGUIDimension width = m_Size.x > 0.0f ? TimeGUIDimension::Px(m_Size.x) : TimeGUIDimension::Grow();
    bool entered = false;
    TEString prevText = m_Text;

    auto drawInput = [&]()
    {
        ScopedDisabled disabledScope(m_ReadOnly);
        if (m_Mode == ETextBoxMode::MultiLine)
        {
            const TEVector2 multilineSize(m_Size.x > 0.0f ? m_Size.x : 260.0f, m_Size.y > 0.0f ? m_Size.y : 100.0f);
            entered = TimeGUI::InputTextMultiline(m_ID, m_Text, multilineSize);
        }
        else if (!m_Placeholder.empty())
        {
            entered = TimeGUI::InputTextWithHint(m_ID, m_Placeholder, m_Text, width);
        }
        else
        {
            entered = TimeGUI::InputText(m_ID, m_Text, width);
        }
    };

    if (hasCustomStyle)
    {
        UITheme customTheme = TimeGUI::GetTheme();
        if (m_CustomBgColor.has_value())
        {
            const TEVector4 &c = m_CustomBgColor.value();
            customTheme.WidgetBase = TEColor(c.x, c.y, c.z, c.w);
        }
        if (m_CustomBorderColor.has_value())
        {
            const TEVector4 &c = m_CustomBorderColor.value();
            customTheme.Border = TEColor(c.x, c.y, c.z, c.w);
        }
        if (m_CustomTextColor.has_value())
        {
            const TEVector4 &c = m_CustomTextColor.value();
            customTheme.TextPrimary = TEColor(c.x, c.y, c.z, c.w);
        }
        if (m_CustomRounding.has_value())
        {
            customTheme.WidgetRounding = m_CustomRounding.value();
        }
        ScopedTheme themeScope(customTheme);
        drawInput();
    }
    else
    {
        drawInput();
    }

    // Focus state tracking
    m_IsFocused = TimeGUI::IsItemActive() || TimeGUI::IsItemFocused();
    if (m_IsFocused && !m_WasFocused)
    {
        if (OnFocusGained)
            OnFocusGained();
    }
    else if (!m_IsFocused && m_WasFocused)
    {
        if (OnFocusLost)
            OnFocusLost();
        m_Text.AutoCompact();
    }
    m_WasFocused = m_IsFocused;

    // Text mutation & Enter event delegates
    if (m_Text != prevText && OnTextChanged)
    {
        OnTextChanged(m_Text);
    }

    if (entered && OnEnterPressed)
    {
        OnEnterPressed(m_Text);
    }
}
