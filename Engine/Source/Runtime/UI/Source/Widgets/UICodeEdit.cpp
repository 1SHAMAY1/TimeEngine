#include "PreRequisites.h"
#include "Widgets/UICodeEdit.hpp"
#include "Input.hpp"
#include "KeyCodes.hpp"
#include "ShortcutManager.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

static TEMap<int, UICodeEdit::SyntaxHighlighterFn> &GetDefaultHighlighters()
{
    static TEMap<int, UICodeEdit::SyntaxHighlighterFn> s_Highlighters;
    return s_Highlighters;
}

static TEMap<int, UICodeEdit::CompletionProviderFn> &GetDefaultCompletionProviders()
{
    static TEMap<int, UICodeEdit::CompletionProviderFn> s_Providers;
    return s_Providers;
}

static TEString s_CodeEditClipboard;
static UICodeEdit *s_FocusedCodeEditor = nullptr;

static TEColor UnpackColorU32(uint32 col)
{
    const float r = TECast<float>(col & 0xFFu) / 255.0f;
    const float g = TECast<float>((col >> 8) & 0xFFu) / 255.0f;
    const float b = TECast<float>((col >> 16) & 0xFFu) / 255.0f;
    const float a = TECast<float>((col >> 24) & 0xFFu) / 255.0f;
    return TEColor(r, g, b, a);
}

static TEString ExpandCodeTabs(const TEString &text)
{
    if (text.Find("\t") == TEString::npos)
        return text;
    TEString out;
    for (size_t i = 0; i < text.Length(); ++i)
    {
        if (text[i] == '\t')
            out += "    ";
        else
            out.Append(text[i]);
    }
    return out;
}

static float MeasureCodeTextWidth(const TEString &text)
{
    if (text.IsEmpty())
        return 0.0f;
    const TEString expanded = ExpandCodeTabs(text);
    const TEVector2 sz = TimeGUI::CalcTextSize(expanded, 13.0f);
    if (sz.x > 0.0f)
        return sz.x;
    return TECast<float>(expanded.Length()) * 7.5f;
}

static bool IsCodeWordChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static TEString ResolveSnippetPlaceholders(TEString toInsert)
{
    while (true)
    {
        size_t pStart = toInsert.Find("${");
        if (pStart == TEString::npos)
            break;
        size_t pEnd = toInsert.Find("}", (int)pStart);
        if (pEnd == TEString::npos)
            break;
        size_t colonPos = toInsert.Find(":", (int)pStart);
        TEString inner;
        if (colonPos != TEString::npos && colonPos < pEnd)
            inner = toInsert.Substr(colonPos + 1, pEnd - colonPos - 1);
        toInsert = toInsert.Left(pStart) + inner + toInsert.Mid(pEnd + 1);
    }
    return toInsert;
}

UICodeEdit::UICodeEdit(const TEString &id)
    : m_ID(id), m_SearchBar("Find in script (fuzzy matching)...", "##CodeEditSearch")
{
    m_SearchBar.OnQueryChanged = [this](const TEString &query) { HandleSearchQuery(query); };
    m_SearchBar.OnSearchSubmitted = [this](const TEString &query) { HandleSearchQuery(query); };

    m_Lines.Add("");
    m_FullText = "";

    m_ListenerName = "UICodeEdit_" + m_ID;
    ShortcutManager::AddListener(m_ListenerName,
                                 [this](const TEString &shortcutId) -> bool { return OnShortcut(shortcutId); });
}

UICodeEdit::~UICodeEdit()
{
    if (s_FocusedCodeEditor == this)
        s_FocusedCodeEditor = nullptr;
    if (m_FocusWidgetId != 0u && TimeGUI::GetKeyboardFocusWidget() == m_FocusWidgetId)
        TimeGUI::SetKeyboardFocusWidget(0u);
    if (!m_ListenerName.empty())
    {
        ShortcutManager::RemoveListener(m_ListenerName);
    }
}

void UICodeEdit::SetFocused(bool focused)
{
    m_IsFocused = focused;
    if (m_FocusWidgetId == 0u)
        m_FocusWidgetId = TimeGUI::GetID("##UICodeEditFocus_" + m_ID);
    if (focused)
    {
        s_FocusedCodeEditor = this;
        TimeGUI::SetKeyboardFocusWidget(m_FocusWidgetId);
        m_BlinkTimer = 0.0f;
    }
    else
    {
        if (s_FocusedCodeEditor == this)
            s_FocusedCodeEditor = nullptr;
        if (TimeGUI::GetKeyboardFocusWidget() == m_FocusWidgetId)
            TimeGUI::SetKeyboardFocusWidget(0u);
    }
}

bool UICodeEdit::HasFocusedEditor()
{
    return s_FocusedCodeEditor != nullptr && s_FocusedCodeEditor->IsFocused();
}

bool UICodeEdit::DispatchFocusedShortcut(const TEString &shortcutId)
{
    if (!s_FocusedCodeEditor || !s_FocusedCodeEditor->IsFocused())
        return false;
    return s_FocusedCodeEditor->OnShortcut(shortcutId);
}

void UICodeEdit::SetScroll(float x, float y)
{
    m_ScrollX = x > 0.0f ? x : 0.0f;
    m_ScrollY = y > 0.0f ? y : 0.0f;
}

bool UICodeEdit::OnShortcut(const TEString &shortcutId)
{
    if (!m_IsFocused)
        return false;

    if (shortcutId == "Editor_SelectAll" || shortcutId == "Edit_SelectAll" || shortcutId == "SelectAll")
    {
        SelectAll();
        return true;
    }
    if (shortcutId == "Editor_Copy" || shortcutId == "Edit_Copy" || shortcutId == "Copy")
    {
        Copy();
        return true;
    }
    if (shortcutId == "Editor_Paste" || shortcutId == "Edit_Paste" || shortcutId == "Paste")
    {
        Paste();
        return true;
    }
    if (shortcutId == "Editor_Cut" || shortcutId == "Edit_Cut" || shortcutId == "Cut")
    {
        Cut();
        return true;
    }
    if (shortcutId == "Editor_Undo" || shortcutId == "Edit_Undo" || shortcutId == "Undo")
    {
        Undo();
        return true;
    }
    if (shortcutId == "Editor_Redo" || shortcutId == "Edit_Redo" || shortcutId == "Redo")
    {
        Redo();
        return true;
    }

    return false;
}

void UICodeEdit::SetText(const TEString &text)
{
    m_FullText = text;
    m_Lines = text.Split('\n');
    if (m_Lines.IsEmpty())
    {
        m_Lines.Add("");
    }

    for (auto &line : m_Lines)
    {
        if (!line.IsEmpty() && line[line.Length() - 1] == '\r')
        {
            line = line.Substr(0, line.Length() - 1);
        }
    }

    ClampCursor();
    ClearSelection();
    InvalidateHighlightCache();
}

void UICodeEdit::Clear()
{
    m_Lines.Clear();
    m_Lines.Add("");
    m_FullText = "";
    m_Cursor = {0, 0};
    ClearSelection();
    ClearErrorMarkers();
    ClearAllBreakpoints();
    InvalidateHighlightCache();
}

void UICodeEdit::SetLanguage(ECodeLanguage lang)
{
    if (m_Language != lang)
    {
        m_Language = lang;
        InvalidateHighlightCache();
    }
}

void UICodeEdit::RegisterDefaultSyntaxHighlighter(ECodeLanguage lang, SyntaxHighlighterFn fn)
{
    GetDefaultHighlighters()[(int)lang] = fn;
}

void UICodeEdit::RegisterDefaultCompletionProvider(ECodeLanguage lang, CompletionProviderFn fn)
{
    GetDefaultCompletionProviders()[(int)lang] = fn;
}

void UICodeEdit::SetSyntaxHighlighter(SyntaxHighlighterFn fn)
{
    m_SyntaxHighlighter = fn;
    InvalidateHighlightCache();
}

void UICodeEdit::SetCompletionProvider(CompletionProviderFn fn) { m_CompletionProvider = fn; }

void UICodeEdit::SetExtraCompletions(const TEArray<CodeCompletionItem> &items) { m_ExtraCompletions = items; }

void UICodeEdit::ClearExtraCompletions() { m_ExtraCompletions.Clear(); }

void UICodeEdit::SetDiagnostics(const TEArray<CodeDiagnostic> &diagnostics)
{
    m_Diagnostics = diagnostics;
    if (!m_Diagnostics.IsEmpty())
    {
        m_ErrorLine = m_Diagnostics[0].Line;
        m_ErrorMessage = m_Diagnostics[0].Message;
        if (!m_Diagnostics[0].Suggestion.IsEmpty())
        {
            m_ErrorMessage += " [Suggestion: " + m_Diagnostics[0].Suggestion + "]";
        }
    }
    else
    {
        m_ErrorLine = 0;
        m_ErrorMessage = "";
    }
}

void UICodeEdit::ClearDiagnostics()
{
    m_Diagnostics.Clear();
    m_ErrorLine = 0;
    m_ErrorMessage = "";
}

void UICodeEdit::SetErrorMarker(int line, const TEString &message)
{
    m_Diagnostics.Clear();
    m_ErrorLine = line;
    m_ErrorMessage = message;
    if (line > 0)
    {
        CodeDiagnostic diag;
        diag.Line = line;
        diag.Column = 1;
        diag.Length = 0;
        diag.Message = message;
        diag.IsWarning = false;
        m_Diagnostics.Add(diag);
    }
}

void UICodeEdit::ClearErrorMarkers() { ClearDiagnostics(); }

void UICodeEdit::ToggleBreakpoint(int line)
{
    if (line <= 0)
        return;

    bool newState = !m_Breakpoints[line];
    m_Breakpoints[line] = newState;

    if (OnBreakpointToggled)
    {
        OnBreakpointToggled(line, newState);
    }
}

void UICodeEdit::SetBreakpoint(int line, bool enabled)
{
    if (line <= 0)
        return;

    m_Breakpoints[line] = enabled;
    if (OnBreakpointToggled)
    {
        OnBreakpointToggled(line, enabled);
    }
}

bool UICodeEdit::HasBreakpoint(int line) const
{
    auto it = m_Breakpoints.find(line);
    if (it != m_Breakpoints.end())
    {
        return it->second;
    }
    return false;
}

void UICodeEdit::ClearAllBreakpoints() { m_Breakpoints.Clear(); }

void UICodeEdit::SetCursor(int line, int col)
{
    m_Cursor.Line = line;
    m_Cursor.Col = col;
    ClampCursor();
}

void UICodeEdit::JumpToLine(int oneBasedLine, int oneBasedCol)
{
    const int targetLine = oneBasedLine > 0 ? (oneBasedLine - 1) : 0;
    const int targetCol = oneBasedCol > 0 ? (oneBasedCol - 1) : 0;
    SetCursor(targetLine, targetCol);
    ClearSelection();
    SetFocused(true);
    const float lineHeight = 18.0f;
    const int scrollLine = m_Cursor.Line > 2 ? (m_Cursor.Line - 2) : 0;
    m_ScrollY = TECast<float>(scrollLine) * lineHeight;
    EnsureCursorVisible();
}

void UICodeEdit::EnsureCursorVisible()
{
    ClampCursor();
    const float lineHeight = 18.0f;
    const float gutterWidth = 58.0f;
    const float visW = Max(60.0f, m_LastViewportW - gutterWidth - 28.0f);
    const float visH = Max(36.0f, m_LastViewportH - 24.0f);

    const TEString &line = m_Lines[m_Cursor.Line];
    const size_t clampedCol =
        (m_Cursor.Col > 0 && static_cast<size_t>(m_Cursor.Col) <= line.Length()) ? static_cast<size_t>(m_Cursor.Col) : 0u;
    const float caretX = (clampedCol > 0u) ? MeasureCodeTextWidth(line.Substr(0, clampedCol)) : 0.0f;
    const float caretTopY = TECast<float>(m_Cursor.Line) * lineHeight;

    if (caretX < m_ScrollX + 16.0f)
        m_ScrollX = Max(0.0f, caretX - 16.0f);
    else if (caretX > m_ScrollX + visW - 24.0f)
        m_ScrollX = caretX - visW + 24.0f;

    if (caretTopY < m_ScrollY)
        m_ScrollY = Max(0.0f, caretTopY);
    else if (caretTopY + lineHeight > m_ScrollY + visH)
        m_ScrollY = caretTopY + lineHeight - visH;
}

void UICodeEdit::ClampCursor()
{
    if (m_Lines.IsEmpty())
    {
        m_Lines.Add("");
    }

    if (m_Cursor.Line < 0)
        m_Cursor.Line = 0;
    if (m_Cursor.Line >= (int)m_Lines.Num())
        m_Cursor.Line = (int)m_Lines.Num() - 1;

    int lineLen = (int)m_Lines[m_Cursor.Line].Length();
    if (m_Cursor.Col < 0)
        m_Cursor.Col = 0;
    if (m_Cursor.Col > lineLen)
        m_Cursor.Col = lineLen;
}

bool UICodeEdit::HasSelection() const
{
    return (m_SelectionStart.Line >= 0 && m_SelectionEnd.Line >= 0 && m_SelectionStart != m_SelectionEnd);
}

void UICodeEdit::ClearSelection()
{
    m_SelectionStart = {-1, -1};
    m_SelectionEnd = {-1, -1};
    m_IsSelecting = false;
}

void UICodeEdit::GetNormalizedSelection(TextCursorPos &outStart, TextCursorPos &outEnd) const
{
    if (!HasSelection())
    {
        outStart = m_Cursor;
        outEnd = m_Cursor;
        return;
    }

    if (m_SelectionStart < m_SelectionEnd)
    {
        outStart = m_SelectionStart;
        outEnd = m_SelectionEnd;
    }
    else
    {
        outStart = m_SelectionEnd;
        outEnd = m_SelectionStart;
    }
}

void UICodeEdit::SyncFullTextFromLines()
{
    m_FullText = "";
    for (size_t i = 0; i < m_Lines.Num(); i++)
    {
        if (i > 0)
            m_FullText += "\n";
        m_FullText += m_Lines[i];
    }

    InvalidateHighlightCache();
    if (OnValidateRequested)
    {
        m_ValidationDirty = true;
        m_ValidationTimer = 0.0f;
    }

    if (OnTextChanged)
    {
        OnTextChanged(m_FullText);
    }
}

void UICodeEdit::InvalidateHighlightCache()
{
    m_TokenCacheDirty = true;
    m_MaxLineWidthDirty = true;
}

void UICodeEdit::UpdateMaxLineWidthIfNeeded() const
{
    if (!m_MaxLineWidthDirty)
        return;
    float maxW = 0.0f;
    for (size_t i = 0; i < m_Lines.Num(); ++i)
    {
        const float w = MeasureCodeTextWidth(m_Lines[i]);
        if (w > maxW)
            maxW = w;
    }
    m_CachedMaxLineWidth = maxW;
    m_MaxLineWidthDirty = false;
}

void UICodeEdit::RebuildHighlightCacheIfNeeded() const
{
    if (!m_TokenCacheDirty)
        return;

    m_LineTokenCache.Clear();
    m_LineTokenCache.Resize(m_Lines.Num());

    if (m_Language != ECodeLanguage::Plain)
    {
        SyntaxHighlighterFn fn = m_SyntaxHighlighter;
        if (!fn)
        {
            auto &defaults = GetDefaultHighlighters();
            auto it = defaults.find((int)m_Language);
            if (it != defaults.end())
            {
                fn = it->second;
            }
        }

        if (fn)
        {
            for (size_t i = 0; i < m_Lines.Num(); ++i)
            {
                m_LineTokenCache[i] = fn(m_Lines[i]);
            }
        }
    }

    m_TokenCacheDirty = false;
}

TEArray<CodeCompletionItem> UICodeEdit::GetMergedCompletions(const TEString &prefix, const TEString &linePrefix) const
{
    TEArray<CodeCompletionItem> results;
    if (m_Language == ECodeLanguage::Plain)
        return results;

    CompletionProviderFn fn = m_CompletionProvider;
    if (!fn)
    {
        auto &defaults = GetDefaultCompletionProviders();
        auto it = defaults.find((int)m_Language);
        if (it != defaults.end())
        {
            fn = it->second;
        }
    }

    if (fn)
    {
        results = fn(prefix, linePrefix, m_FullText);
    }

    if (!m_ExtraCompletions.IsEmpty())
    {
        TEString lowerPrefix = prefix.ToLower();
        for (const auto &extra : m_ExtraCompletions)
        {
            if (!lowerPrefix.IsEmpty() && extra.Label.ToLower().Find(lowerPrefix) == TEString::npos)
                continue;

            bool duplicate = false;
            for (const auto &existing : results)
            {
                if (existing.Label == extra.Label)
                {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate)
            {
                results.Add(extra);
            }
        }
    }

    return results;
}

void UICodeEdit::HandleSearchQuery(const TEString &query)
{
    m_SearchMatchLine = -1;
    if (query.IsEmpty())
        return;

    for (size_t i = 0; i < m_Lines.Num(); i++)
    {
        if (UISearchBar::FuzzyMatch(query, m_Lines[i]))
        {
            m_SearchMatchLine = (int)i;
            m_Cursor.Line = (int)i;
            m_Cursor.Col = 0;
            break;
        }
    }
}

void UICodeEdit::UpdateAutoCompletePrefix(bool forceOpen)
{
    if (m_Language == ECodeLanguage::Plain || m_Lines.IsEmpty() || m_Cursor.Line >= (int)m_Lines.Num())
    {
        m_ShowAutoComplete = false;
        return;
    }

    const TEString &curLine = m_Lines[m_Cursor.Line];
    int startCol = m_Cursor.Col;
    while (startCol > 0)
    {
        char pc = curLine[startCol - 1];
        if ((pc >= 'a' && pc <= 'z') || (pc >= 'A' && pc <= 'Z') || (pc >= '0' && pc <= '9') || pc == '_' || pc == '.')
            startCol--;
        else
            break;
    }

    if (m_Cursor.Col > startCol)
    {
        m_CurrentWordPrefix = curLine.Substr((size_t)startCol, (size_t)(m_Cursor.Col - startCol));
    }
    else
    {
        m_CurrentWordPrefix = "";
    }

    TEString linePrefix = curLine.Substr(0, (size_t)m_Cursor.Col);
    auto completions = GetMergedCompletions(m_CurrentWordPrefix, linePrefix);
    if (!completions.IsEmpty() && (!m_CurrentWordPrefix.IsEmpty() || forceOpen))
    {
        m_ShowAutoComplete = true;
        m_AutoCompleteSelectedIndex = 0;
    }
    else
    {
        m_ShowAutoComplete = false;
    }
}

void UICodeEdit::InsertTextAtCursor(const TEString &text)
{
    PushUndoState();
    if (HasSelection())
    {
        DeleteSelection();
    }

    TEArray<TEString> insertLines = text.Split('\n');
    for (auto &l : insertLines)
    {
        if (!l.IsEmpty() && l[l.Length() - 1] == '\r')
            l = l.Substr(0, l.Length() - 1);
    }

    if (insertLines.IsEmpty())
        return;

    TEString &currLine = m_Lines[m_Cursor.Line];
    TEString prefix = currLine.Substr(0, m_Cursor.Col);
    TEString suffix = currLine.Substr(m_Cursor.Col);

    if (insertLines.Num() == 1)
    {
        currLine = prefix + insertLines[0] + suffix;
        m_Cursor.Col += (int)insertLines[0].Length();
    }
    else
    {
        currLine = prefix + insertLines[0];
        for (size_t i = 1; i < insertLines.Num() - 1; i++)
        {
            m_Lines.Insert((size_t)(m_Cursor.Line + (int)i), insertLines[i]);
        }
        size_t lastIdx = insertLines.Num() - 1;
        m_Lines.Insert((size_t)(m_Cursor.Line + (int)lastIdx), insertLines[lastIdx] + suffix);

        m_Cursor.Line += (int)lastIdx;
        m_Cursor.Col = (int)insertLines[lastIdx].Length();
    }

    ClampCursor();
    SyncFullTextFromLines();
}

void UICodeEdit::DeleteSelection()
{
    if (!HasSelection())
        return;

    PushUndoState();

    TextCursorPos start, end;
    GetNormalizedSelection(start, end);

    if (start.Line == end.Line)
    {
        TEString &line = m_Lines[start.Line];
        TEString prefix = line.Substr(0, start.Col);
        TEString suffix = line.Substr(end.Col);
        line = prefix + suffix;
    }
    else
    {
        TEString firstPrefix = m_Lines[start.Line].Substr(0, start.Col);
        TEString lastSuffix = m_Lines[end.Line].Substr(end.Col);

        m_Lines[start.Line] = firstPrefix + lastSuffix;
        for (int l = end.Line; l > start.Line; l--)
        {
            m_Lines.RemoveAt((size_t)l);
        }
    }

    m_Cursor = start;
    ClearSelection();
    ClampCursor();
    SyncFullTextFromLines();
}

void UICodeEdit::SelectAll()
{
    m_SelectionStart = {0, 0};
    int lastLine = (int)m_Lines.Num() - 1;
    m_SelectionEnd = {lastLine, (int)m_Lines[lastLine].Length()};
    m_Cursor = m_SelectionEnd;
}

void UICodeEdit::Copy()
{
    if (!HasSelection())
        return;

    TextCursorPos start, end;
    GetNormalizedSelection(start, end);

    TEString selectedText;
    if (start.Line == end.Line)
    {
        selectedText = m_Lines[start.Line].Substr(start.Col, end.Col - start.Col);
    }
    else
    {
        selectedText = m_Lines[start.Line].Substr(start.Col);
        for (int l = start.Line + 1; l < end.Line; l++)
        {
            selectedText += "\n" + m_Lines[l];
        }
        selectedText += "\n" + m_Lines[end.Line].Substr(0, end.Col);
    }

    s_CodeEditClipboard = selectedText;
}

void UICodeEdit::Cut()
{
    if (HasSelection())
    {
        Copy();
        DeleteSelection();
    }
}

void UICodeEdit::Paste()
{
    if (!s_CodeEditClipboard.IsEmpty())
    {
        InsertTextAtCursor(s_CodeEditClipboard);
    }
}

void UICodeEdit::PushUndoState()
{
    if (!m_UndoStack.IsEmpty() && m_UndoStack[m_UndoStack.Num() - 1].Text == m_FullText)
        return;

    CodeUndoState snap;
    snap.Text = m_FullText;
    snap.Cursor = m_Cursor;
    m_UndoStack.Add(snap);
    if (m_UndoStack.Num() > 64)
    {
        m_UndoStack.RemoveAt(0);
    }
    m_RedoStack.Clear();
}

void UICodeEdit::Undo()
{
    if (m_UndoStack.IsEmpty())
        return;

    CodeUndoState redoSnap;
    redoSnap.Text = m_FullText;
    redoSnap.Cursor = m_Cursor;
    m_RedoStack.Add(redoSnap);

    CodeUndoState snap = m_UndoStack[m_UndoStack.Num() - 1];
    m_UndoStack.RemoveAt(m_UndoStack.Num() - 1);
    SetText(snap.Text);
    m_Cursor = snap.Cursor;
    ClampCursor();
    if (OnTextChanged)
        OnTextChanged(m_FullText);
}

void UICodeEdit::Redo()
{
    if (m_RedoStack.IsEmpty())
        return;

    CodeUndoState undoSnap;
    undoSnap.Text = m_FullText;
    undoSnap.Cursor = m_Cursor;
    m_UndoStack.Add(undoSnap);

    CodeUndoState snap = m_RedoStack[m_RedoStack.Num() - 1];
    m_RedoStack.RemoveAt(m_RedoStack.Num() - 1);
    SetText(snap.Text);
    m_Cursor = snap.Cursor;
    ClampCursor();
    if (OnTextChanged)
        OnTextChanged(m_FullText);
}

void UICodeEdit::HandleKeyboardInput()
{
    if (!TimeGUI::IsCurrentWindowInputAllowed())
        return;

    const bool ctrl = Input::IsKeyPressed(Key::LeftControl) || Input::IsKeyPressed(Key::RightControl);
    const bool shift = Input::IsKeyPressed(Key::LeftShift) || Input::IsKeyPressed(Key::RightShift);

    // Shortcuts (edge/repeat gated via TimeGUI per-frame key queue)
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::A))
    {
        SelectAll();
        return;
    }
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::C))
    {
        Copy();
        return;
    }
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::V))
    {
        Paste();
        EnsureCursorVisible();
        return;
    }
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::X))
    {
        Cut();
        EnsureCursorVisible();
        return;
    }
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::Z))
    {
        if (shift)
            Redo();
        else
            Undo();
        EnsureCursorVisible();
        return;
    }
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::Y))
    {
        Redo();
        EnsureCursorVisible();
        return;
    }
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::F))
    {
        ToggleSearchBar();
        return;
    }
    if (ctrl && TimeGUI::WasKeyPressedThisFrame(Key::Space))
    {
        UpdateAutoCompletePrefix(true);
        return;
    }

    // Autocomplete Navigation Keys (takes priority over normal caret movement)
    if (m_ShowAutoComplete)
    {
        if (TimeGUI::WasKeyPressedThisFrame(Key::Up))
        {
            if (m_AutoCompleteSelectedIndex > 0)
                m_AutoCompleteSelectedIndex--;
            return;
        }
        if (TimeGUI::WasKeyPressedThisFrame(Key::Down))
        {
            m_AutoCompleteSelectedIndex++;
            return;
        }
        if (TimeGUI::WasKeyPressedThisFrame(Key::Escape))
        {
            m_ShowAutoComplete = false;
            return;
        }
    }

    // Navigation Keys
    auto updateSelection = [this, shift](TextCursorPos oldPos)
    {
        if (shift)
        {
            if (!HasSelection())
            {
                m_SelectionStart = oldPos;
            }
            m_SelectionEnd = m_Cursor;
        }
        else
        {
            ClearSelection();
        }
        m_BlinkTimer = 0.0f;
        EnsureCursorVisible();
    };

    TextCursorPos prevPos = m_Cursor;

    if (TimeGUI::WasKeyPressedThisFrame(Key::Left))
    {
        if (ctrl)
        {
            if (m_Cursor.Col == 0 && m_Cursor.Line > 0)
            {
                m_Cursor.Line--;
                m_Cursor.Col = (int)m_Lines[m_Cursor.Line].Length();
            }
            else
            {
                const TEString &line = m_Lines[m_Cursor.Line];
                while (m_Cursor.Col > 0 && !IsCodeWordChar(line[m_Cursor.Col - 1]))
                    m_Cursor.Col--;
                while (m_Cursor.Col > 0 && IsCodeWordChar(line[m_Cursor.Col - 1]))
                    m_Cursor.Col--;
            }
        }
        else if (m_Cursor.Col > 0)
        {
            m_Cursor.Col--;
        }
        else if (m_Cursor.Line > 0)
        {
            m_Cursor.Line--;
            m_Cursor.Col = (int)m_Lines[m_Cursor.Line].Length();
        }
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::WasKeyPressedThisFrame(Key::Right))
    {
        int lineLen = (int)m_Lines[m_Cursor.Line].Length();
        if (ctrl)
        {
            if (m_Cursor.Col >= lineLen && m_Cursor.Line + 1 < (int)m_Lines.Num())
            {
                m_Cursor.Line++;
                m_Cursor.Col = 0;
            }
            else
            {
                const TEString &line = m_Lines[m_Cursor.Line];
                while (m_Cursor.Col < lineLen && !IsCodeWordChar(line[m_Cursor.Col]))
                    m_Cursor.Col++;
                while (m_Cursor.Col < lineLen && IsCodeWordChar(line[m_Cursor.Col]))
                    m_Cursor.Col++;
            }
        }
        else if (m_Cursor.Col < lineLen)
        {
            m_Cursor.Col++;
        }
        else if (m_Cursor.Line + 1 < (int)m_Lines.Num())
        {
            m_Cursor.Line++;
            m_Cursor.Col = 0;
        }
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::WasKeyPressedThisFrame(Key::Up))
    {
        if (m_Cursor.Line > 0)
        {
            m_Cursor.Line--;
            ClampCursor();
        }
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::WasKeyPressedThisFrame(Key::Down))
    {
        if (m_Cursor.Line + 1 < (int)m_Lines.Num())
        {
            m_Cursor.Line++;
            ClampCursor();
        }
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::WasKeyPressedThisFrame(Key::PageUp))
    {
        const int pageLines = Max(1, TECast<int>(m_LastViewportH / 18.0f) - 2);
        m_Cursor.Line = Max(0, m_Cursor.Line - pageLines);
        ClampCursor();
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::WasKeyPressedThisFrame(Key::PageDown))
    {
        const int pageLines = Max(1, TECast<int>(m_LastViewportH / 18.0f) - 2);
        m_Cursor.Line = Min((int)m_Lines.Num() - 1, m_Cursor.Line + pageLines);
        ClampCursor();
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::WasKeyPressedThisFrame(Key::Home))
    {
        if (ctrl)
            m_Cursor = {0, 0};
        else
            m_Cursor.Col = 0;
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::WasKeyPressedThisFrame(Key::End))
    {
        if (ctrl)
        {
            m_Cursor.Line = (int)m_Lines.Num() - 1;
            m_Cursor.Col = (int)m_Lines[m_Cursor.Line].Length();
        }
        else
        {
            m_Cursor.Col = (int)m_Lines[m_Cursor.Line].Length();
        }
        updateSelection(prevPos);
        return;
    }

    const bool enterPressed =
        TimeGUI::WasKeyPressedThisFrame(Key::Enter) || TimeGUI::WasKeyPressedThisFrame(Key::KPEnter);
    if (enterPressed || (m_ShowAutoComplete && TimeGUI::WasKeyPressedThisFrame(Key::Tab)))
    {
        if (m_ShowAutoComplete)
        {
            TEString linePrefix =
                (m_Cursor.Line < (int)m_Lines.Num()) ? m_Lines[m_Cursor.Line].Substr(0, m_Cursor.Col) : "";
            auto completions = GetMergedCompletions(m_CurrentWordPrefix, linePrefix);
            if (!completions.IsEmpty())
            {
                if (m_AutoCompleteSelectedIndex >= (int)completions.Num())
                    m_AutoCompleteSelectedIndex = 0;

                const auto &chosen = completions[m_AutoCompleteSelectedIndex];
                int prefixLen = (int)m_CurrentWordPrefix.Length();
                for (int b = 0; b < prefixLen; ++b)
                {
                    if (m_Cursor.Col > 0)
                    {
                        TEString &line = m_Lines[m_Cursor.Line];
                        line = line.Substr(0, m_Cursor.Col - 1) + line.Substr(m_Cursor.Col);
                        m_Cursor.Col--;
                    }
                }
                TEString toInsert = chosen.InsertText.IsEmpty() ? chosen.Label : chosen.InsertText;
                InsertTextAtCursor(ResolveSnippetPlaceholders(toInsert));
                m_ShowAutoComplete = false;
                SyncFullTextFromLines();
                m_BlinkTimer = 0.0f;
                EnsureCursorVisible();
                return;
            }
            m_ShowAutoComplete = false;
        }

        PushUndoState();
        if (HasSelection())
        {
            DeleteSelection();
        }

        TEString &currLine = m_Lines[m_Cursor.Line];
        TEString prefix = currLine.Substr(0, m_Cursor.Col);
        TEString suffix = currLine.Substr(m_Cursor.Col);

        // Auto-indent: inherit whitespace
        TEString indent;
        for (size_t c = 0; c < prefix.Length(); c++)
        {
            if (prefix[c] == ' ' || prefix[c] == '\t')
                indent += prefix[c];
            else
                break;
        }

        currLine = prefix;
        m_Lines.Insert((size_t)(m_Cursor.Line + 1), indent + suffix);
        m_Cursor.Line++;
        m_Cursor.Col = (int)indent.Length();
        ClampCursor();
        SyncFullTextFromLines();
        m_BlinkTimer = 0.0f;
        EnsureCursorVisible();
        return;
    }

    if (TimeGUI::WasKeyPressedThisFrame(Key::Tab))
    {
        InsertTextAtCursor("    ");
        m_BlinkTimer = 0.0f;
        EnsureCursorVisible();
        return;
    }

    if (TimeGUI::WasKeyPressedThisFrame(Key::Backspace))
    {
        PushUndoState();
        if (HasSelection())
        {
            DeleteSelection();
        }
        else if (m_Cursor.Col > 0)
        {
            TEString &line = m_Lines[m_Cursor.Line];
            line = line.Substr(0, m_Cursor.Col - 1) + line.Substr(m_Cursor.Col);
            m_Cursor.Col--;
            SyncFullTextFromLines();
        }
        else if (m_Cursor.Line > 0)
        {
            int prevLen = (int)m_Lines[m_Cursor.Line - 1].Length();
            m_Lines[m_Cursor.Line - 1] += m_Lines[m_Cursor.Line];
            m_Lines.RemoveAt((size_t)m_Cursor.Line);
            m_Cursor.Line--;
            m_Cursor.Col = prevLen;
            SyncFullTextFromLines();
        }
        UpdateAutoCompletePrefix(false);
        m_BlinkTimer = 0.0f;
        EnsureCursorVisible();
        return;
    }

    if (TimeGUI::WasKeyPressedThisFrame(Key::Delete))
    {
        PushUndoState();
        if (HasSelection())
        {
            DeleteSelection();
        }
        else
        {
            TEString &line = m_Lines[m_Cursor.Line];
            int lineLen = (int)line.Length();
            if (m_Cursor.Col < lineLen)
            {
                line = line.Substr(0, m_Cursor.Col) + line.Substr(m_Cursor.Col + 1);
                SyncFullTextFromLines();
            }
            else if (m_Cursor.Line + 1 < (int)m_Lines.Num())
            {
                line += m_Lines[m_Cursor.Line + 1];
                m_Lines.RemoveAt((size_t)(m_Cursor.Line + 1));
                SyncFullTextFromLines();
            }
        }
        UpdateAutoCompletePrefix(false);
        m_BlinkTimer = 0.0f;
        EnsureCursorVisible();
        return;
    }

    // Real typed characters from OS / GLFW KeyTypedEvent queue
    if (!ctrl)
    {
        const TEString typed = TimeGUI::GetTextInputThisFrame();
        if (!typed.IsEmpty())
        {
            InsertTextAtCursor(typed);
            UpdateAutoCompletePrefix(false);
            m_BlinkTimer = 0.0f;
            EnsureCursorVisible();
        }
    }
}

static float MeasureLinePrefixX(const TEString &line, int col)
{
    if (col <= 0 || line.IsEmpty())
        return 0.0f;
    size_t clamped = (size_t)col < line.Length() ? (size_t)col : line.Length();
    return MeasureCodeTextWidth(line.Substr(0, clamped));
}

static int FindColumnAtX(const TEString &line, float relX)
{
    if (relX <= 0.0f || line.IsEmpty())
        return 0;
    float prevW = 0.0f;
    for (size_t c = 1; c <= line.Length(); ++c)
    {
        float currW = MeasureCodeTextWidth(line.Substr(0, c));
        if (relX < (prevW + currW) * 0.5f)
            return (int)(c - 1);
        prevW = currW;
    }
    return (int)line.Length();
}

void UICodeEdit::HandleMouseInput(const TEVector2 &canvasMin, const TEVector2 &textMin, float gutterScreenX,
                                  float charWidth, float lineHeight)
{
    (void)canvasMin;
    const bool inputAllowed = TimeGUI::IsCurrentWindowInputAllowed();
    const TEVector2 mousePos = TimeGUI::GetMousePos();
    const float gutterWidth = 58.0f;
    const float breakpointMargin = 18.0f;
    const bool canvasHovered = inputAllowed && TimeGUI::IsItemHovered();

    // Detect hovered gutter line for ghost breakpoint circle
    if (canvasHovered && mousePos.x >= gutterScreenX && mousePos.x <= gutterScreenX + gutterWidth)
    {
        float relY = mousePos.y - textMin.y;
        int hoverLine = (int)(relY / lineHeight) + 1;
        if (hoverLine >= 1 && hoverLine <= (int)m_Lines.Num())
        {
            m_HoveredGutterLine = hoverLine;
        }
        else
        {
            m_HoveredGutterLine = 0;
        }
    }
    else
    {
        m_HoveredGutterLine = 0;
    }

    if (TimeGUI::IsMouseClicked(0) && !canvasHovered)
    {
        if (m_IsFocused)
            SetFocused(false);
        m_ShowAutoComplete = false;
        return;
    }

    if (inputAllowed && TimeGUI::IsMouseClicked(0) && canvasHovered)
    {
        SetFocused(true);

        // Check if clicked inside sticky Breakpoint Gutter Margin (0 to 18px)
        if (mousePos.x >= gutterScreenX && mousePos.x <= gutterScreenX + breakpointMargin)
        {
            float relY = mousePos.y - textMin.y;
            int clickedLine = (int)(relY / lineHeight) + 1;
            if (clickedLine >= 1 && clickedLine <= (int)m_Lines.Num())
            {
                ToggleBreakpoint(clickedLine);
                return;
            }
        }

        // Clicked inside code editor text area
        float relY = mousePos.y - textMin.y;
        float relX = mousePos.x - textMin.x;

        int clickLine = (int)(relY / lineHeight);
        if (clickLine < 0)
            clickLine = 0;
        if (clickLine >= (int)m_Lines.Num())
            clickLine = (int)m_Lines.Num() - 1;

        int clickCol = FindColumnAtX(m_Lines[clickLine], relX);
        (void)charWidth;

        m_Cursor = {clickLine, clickCol};
        m_SelectionStart = m_Cursor;
        m_SelectionEnd = m_Cursor;
        m_IsSelecting = true;
        EnsureCursorVisible();

        if (OnLineClicked)
        {
            OnLineClicked(clickLine + 1);
        }
    }

    if (m_IsSelecting && TimeGUI::IsMouseDown(0))
    {
        float relY = mousePos.y - textMin.y;
        float relX = mousePos.x - textMin.x;

        int dragLine = (int)(relY / lineHeight);
        if (dragLine < 0)
            dragLine = 0;
        if (dragLine >= (int)m_Lines.Num())
            dragLine = (int)m_Lines.Num() - 1;

        int dragCol = FindColumnAtX(m_Lines[dragLine], relX);

        m_Cursor = {dragLine, dragCol};
        m_SelectionEnd = m_Cursor;
    }

    if (TimeGUI::IsMouseReleased(0))
    {
        m_IsSelecting = false;
        if (m_SelectionStart == m_SelectionEnd)
        {
            ClearSelection();
        }
    }
}

void UICodeEdit::DrawSelf()
{
    if (m_FocusWidgetId == 0u)
        m_FocusWidgetId = TimeGUI::GetID("##UICodeEditFocus_" + m_ID);
    if (m_IsFocused && TimeGUI::GetKeyboardFocusWidget() != m_FocusWidgetId)
    {
        // Reconcile if another custom or ForgeUI text widget stole keyboard focus
        if (TimeGUI::GetKeyboardFocusWidget() != 0u)
        {
            m_IsFocused = false;
            if (s_FocusedCodeEditor == this)
                s_FocusedCodeEditor = nullptr;
        }
        else
        {
            s_FocusedCodeEditor = this;
            TimeGUI::SetKeyboardFocusWidget(m_FocusWidgetId);
        }
    }

    // Search Bar (Ctrl+F)
    if (m_ShowSearchBar)
    {
        TimeGUI::BeginRow(6.0f);
        const float availW = TimeGUI::GetContentWidth();
        m_SearchBar.SetSize(TEVector2(Max(120.0f, availW - 84.0f), 26.0f));
        m_SearchBar.Draw();

        if (TimeGUI::Button("Close [X]", TimeGUIDimension::Px(74.0f), TimeGUIDimension::Px(24.0f)))
        {
            m_ShowSearchBar = false;
        }
        TimeGUI::EndRow();
        TimeGUI::Separator();
    }

    const TEVector2 availRegion = TimeGUI::GetAvailableRegion();
    m_LastViewportW = (m_Size.x > 0.0f) ? m_Size.x : (availRegion.x > 64.0f ? availRegion.x : 600.0f);
    m_LastViewportH = (m_Size.y > 0.0f) ? m_Size.y : (availRegion.y > 64.0f ? availRegion.y : 300.0f);

    const TimeGUIDimension widthDim = m_Size.x > 0.0f ? TimeGUIDimension::Px(m_Size.x) : TimeGUIDimension::Grow();
    const TimeGUIDimension heightDim = m_Size.y > 0.0f ? TimeGUIDimension::Px(m_Size.y) : TimeGUIDimension::Grow();
    TEVector2 caretScreenPos(0.0f, 0.0f);

    const float lineHeight = 18.0f;
    const float charWidth = MeasureCodeTextWidth("M");
    const float gutterWidth = 58.0f;
    UpdateMaxLineWidthIfNeeded();
    const float totalHeight = Max(m_LastViewportH, TECast<float>(m_Lines.Num()) * lineHeight + 24.0f);
    const float totalWidth = Max(m_LastViewportW, gutterWidth + m_CachedMaxLineWidth + 64.0f);

    {
        UITheme editorTheme = TimeGUI::GetTheme();
        editorTheme.PanelBg = editorTheme.Background;
        ScopedTheme editorThemeScope(editorTheme);

        if (TimeGUI::BeginScrollView2D(m_ID, widthDim, heightDim, &m_ScrollX, &m_ScrollY, totalWidth, totalHeight))
        {
            TimeGUI::InvisibleButton("##CodeCanvas_" + m_ID, TEVector2(totalWidth, totalHeight));
            const TimeGUIRect canvasRect = TimeGUI::GetItemRect();
            const TEVector2 canvasMin(canvasRect.X, canvasRect.Y);
            const float gutterScreenX = canvasMin.x + m_ScrollX;
            const TEVector2 textMin(canvasMin.x + gutterWidth + 8.0f, canvasMin.y + 4.0f);

            HandleMouseInput(canvasMin, textMin, gutterScreenX, charWidth, lineHeight);

            if (m_IsFocused)
            {
                HandleKeyboardInput();
            }

            // Blink Timer
            m_BlinkTimer += TimeGUI::GetDeltaTime();
            const bool showCaret = ((int)(m_BlinkTimer * 2.0f) % 2) == 0;

            // Debounced Live Validation
            if (m_ValidationDirty && OnValidateRequested)
            {
                m_ValidationTimer += TimeGUI::GetDeltaTime();
                if (m_ValidationTimer >= m_ValidationDebounceSeconds)
                {
                    m_ValidationDirty = false;
                    m_ValidationTimer = 0.0f;
                    OnValidateRequested(m_FullText);
                }
            }

            RebuildHighlightCacheIfNeeded();

            const TimeGUIDrawList dl = TimeGUI::GetDrawList();

            // Normalize Selection
            TextCursorPos selStart, selEnd;
            const bool hasSel = HasSelection();
            if (hasSel)
            {
                GetNormalizedSelection(selStart, selEnd);
            }

            // Pass 1: Render line highlights, selections, syntax-highlighted text, diagnostics & caret
            for (size_t i = 0; i < m_Lines.Num(); i++)
            {
                const int lineNum = (int)(i + 1);
                const float lineY = textMin.y + (float)i * lineHeight;

                const CodeDiagnostic *lineDiag = nullptr;
                for (const auto &d : m_Diagnostics)
                {
                    if (d.Line == lineNum)
                    {
                        lineDiag = &d;
                        break;
                    }
                }
                const bool isError = (lineDiag != nullptr) || (m_ErrorLine == lineNum);
                const bool isWarningOnly = (lineDiag != nullptr && lineDiag->IsWarning);
                const bool isCursorLine = (m_Cursor.Line == (int)i);

                if (isCursorLine)
                {
                    dl.AddRectFilled(TEVector2(gutterScreenX + gutterWidth, lineY - 2.0f),
                                     TEVector2(canvasMin.x + totalWidth, lineY + lineHeight - 2.0f),
                                     TEColor(0.141f, 0.165f, 0.220f, 0.63f));
                }

                if (isError)
                {
                    dl.AddRectFilled(TEVector2(gutterScreenX + gutterWidth, lineY - 2.0f),
                                     TEVector2(canvasMin.x + totalWidth, lineY + lineHeight - 2.0f),
                                     TEColor(0.431f, 0.118f, 0.157f, 0.55f));
                }

                if (hasSel && (int)i >= selStart.Line && (int)i <= selEnd.Line)
                {
                    int startCol = ((int)i == selStart.Line) ? selStart.Col : 0;
                    int endCol = ((int)i == selEnd.Line) ? selEnd.Col : (int)m_Lines[i].Length() + 1;

                    float selX1 = textMin.x + MeasureLinePrefixX(m_Lines[i], startCol);
                    float selX2 = (endCol > (int)m_Lines[i].Length())
                                      ? (textMin.x + MeasureLinePrefixX(m_Lines[i], (int)m_Lines[i].Length()) +
                                         charWidth * 0.5f)
                                      : (textMin.x + MeasureLinePrefixX(m_Lines[i], endCol));
                    dl.AddRectFilled(TEVector2(selX1, lineY - 1.0f), TEVector2(selX2, lineY + lineHeight - 1.0f),
                                     TEColor(0.176f, 0.333f, 0.569f, 0.71f));
                }

                const TEString &lineText = m_Lines[i];
                if (i < m_LineTokenCache.Num() && !m_LineTokenCache[i].IsEmpty())
                {
                    float currX = textMin.x;
                    for (const auto &tok : m_LineTokenCache[i])
                    {
                        if (tok.Text == "\n")
                            continue;
                        const TEString visTok = ExpandCodeTabs(tok.Text);
                        dl.AddText(TEVector2(currX, lineY), visTok, UnpackColorU32(tok.Color), 13.0f);
                        currX += MeasureCodeTextWidth(visTok);
                    }
                }
                else if (!lineText.IsEmpty())
                {
                    dl.AddText(TEVector2(textMin.x, lineY), ExpandCodeTabs(lineText),
                               TEColor(0.863f, 0.863f, 0.863f, 1.0f), 13.0f);
                }

                if (isError && lineText.Length() > 0)
                {
                    size_t startCol = 0;
                    size_t endCol = lineText.Length();
                    if (lineDiag != nullptr && lineDiag->Column >= 1 && lineDiag->Length > 0)
                    {
                        startCol = (size_t)Min(lineDiag->Column - 1, (int)lineText.Length());
                        endCol = (size_t)Min((int)startCol + lineDiag->Length, (int)lineText.Length());
                        if (endCol <= startCol && startCol < lineText.Length())
                            endCol = startCol + 1;
                    }
                    else
                    {
                        while (startCol < lineText.Length() &&
                               (lineText[startCol] == ' ' || lineText[startCol] == '\t'))
                            startCol++;
                    }

                    if (startCol < endCol)
                    {
                        float uX1 = textMin.x + MeasureLinePrefixX(lineText, (int)startCol);
                        float uX2 = textMin.x + MeasureLinePrefixX(lineText, (int)endCol);
                        float uY = lineY + lineHeight - 3.0f;
                        TEColor uCol = isWarningOnly ? TEColor(0.961f, 0.765f, 0.255f, 1.0f)
                                                     : TEColor(1.0f, 0.255f, 0.255f, 1.0f);
                        dl.AddLine(TEVector2(uX1, uY), TEVector2(uX2, uY), uCol, 2.0f);
                    }

                    TEString tipText = lineDiag ? lineDiag->Message : m_ErrorMessage;
                    if (lineDiag && !lineDiag->Suggestion.IsEmpty())
                    {
                        if (!tipText.IsEmpty())
                            tipText += "\n";
                        tipText += "Suggestion: " + lineDiag->Suggestion;
                    }

                    TEVector2 mPos = TimeGUI::GetMousePos();
                    if (!tipText.IsEmpty() && mPos.x >= gutterScreenX && mPos.x <= canvasMin.x + totalWidth &&
                        mPos.y >= lineY - 2.0f && mPos.y <= lineY + lineHeight - 2.0f)
                    {
                        TimeGUI::SetTooltip(tipText);
                    }
                }

                if (isCursorLine && m_IsFocused)
                {
                    float caretX = textMin.x + MeasureLinePrefixX(lineText, m_Cursor.Col);
                    caretScreenPos = TEVector2(caretX, lineY + lineHeight + 2.0f);
                    if (showCaret && caretX >= gutterScreenX + gutterWidth)
                    {
                        dl.AddLine(TEVector2(caretX, lineY - 1.0f), TEVector2(caretX, lineY + lineHeight - 3.0f),
                                   TEColor(1.0f, 1.0f, 1.0f, 1.0f), 1.8f);
                    }
                }
            }

            // Pass 2: Sticky left gutter (stays pinned when scrolled horizontally so line numbers stay visible)
            dl.AddRectFilled(TEVector2(gutterScreenX, canvasMin.y),
                             TEVector2(gutterScreenX + gutterWidth, canvasMin.y + totalHeight),
                             TEColor(0.078f, 0.094f, 0.129f, 1.0f));
            dl.AddLine(TEVector2(gutterScreenX + gutterWidth, canvasMin.y),
                       TEVector2(gutterScreenX + gutterWidth, canvasMin.y + totalHeight),
                       TEColor(0.157f, 0.180f, 0.235f, 1.0f), 1.0f);

            for (size_t i = 0; i < m_Lines.Num(); i++)
            {
                const int lineNum = (int)(i + 1);
                const float lineY = textMin.y + (float)i * lineHeight;
                bool isError = (m_ErrorLine == lineNum);
                if (!isError)
                {
                    for (const auto &d : m_Diagnostics)
                    {
                        if (d.Line == lineNum)
                        {
                            isError = true;
                            break;
                        }
                    }
                }
                const bool hasBreakpoint = HasBreakpoint(lineNum);
                const bool isHoveredGutter = (m_HoveredGutterLine == lineNum);

                const float circleCenterY = lineY + lineHeight * 0.4f;
                if (hasBreakpoint)
                {
                    dl.AddCircleFilled(TEVector2(gutterScreenX + 9.0f, circleCenterY), 5.0f,
                                       TEColor(0.922f, 0.235f, 0.235f, 1.0f));
                }
                else if (isHoveredGutter)
                {
                    dl.AddRect(TEVector2(gutterScreenX + 4.0f, circleCenterY - 5.0f),
                               TEVector2(gutterScreenX + 14.0f, circleCenterY + 5.0f),
                               TEColor(0.922f, 0.235f, 0.235f, 0.39f), 5.0f, 1.5f);
                }

                if (isError)
                {
                    const TEColor errCol(1.0f, 0.294f, 0.294f, 1.0f);
                    dl.AddText(TEVector2(gutterScreenX + 18.0f, lineY), ">>", errCol, 13.0f);
                    dl.AddText(TEVector2(gutterScreenX + 32.0f, lineY), TEString::FromInt(lineNum), errCol, 13.0f);
                }
                else
                {
                    dl.AddText(TEVector2(gutterScreenX + 20.0f, lineY), TEString::FromInt(lineNum),
                               TEColor(0.431f, 0.471f, 0.529f, 1.0f), 13.0f);
                }
            }

            TimeGUI::EndScrollView2D();
        }
    }

    // Autocomplete Floating Recommendation Overlay
    if (m_ShowAutoComplete && m_IsFocused && caretScreenPos.x > 0.0f)
    {
        TEString linePrefix =
            (m_Cursor.Line < (int)m_Lines.Num()) ? m_Lines[m_Cursor.Line].Substr(0, m_Cursor.Col) : "";
        auto completions = GetMergedCompletions(m_CurrentWordPrefix, linePrefix);
        if (!completions.IsEmpty())
        {
            const TimeGUIDrawList fdl = TimeGUI::GetDrawList();
            const TEVector2 mousePos = TimeGUI::GetMousePos();

            const float itemHeight = 22.0f;
            const int maxShow = Min((int)completions.Num(), 8);
            float maxLabelW = 120.0f;
            for (int ci = 0; ci < maxShow; ++ci)
            {
                float lw = MeasureCodeTextWidth(completions[ci].Label);
                if (lw > maxLabelW)
                    maxLabelW = lw;
            }
            const float detailX = 56.0f + maxLabelW + 16.0f;
            const float popupWidth = Max(360.0f, detailX + 175.0f);
            const float popupHeight = (float)maxShow * itemHeight + 8.0f;

            TEVector2 pMin = caretScreenPos;
            const TEVector2 displaySize = TimeGUI::GetDisplaySize();
            if (displaySize.x > 0.0f && pMin.x + popupWidth > displaySize.x - 20.0f)
            {
                pMin.x = displaySize.x - popupWidth - 20.0f;
            }
            if (displaySize.y > 0.0f && pMin.y + popupHeight > displaySize.y - 20.0f)
            {
                pMin.y = caretScreenPos.y - 18.0f - popupHeight - 4.0f;
            }

            const TEVector2 pMax = pMin + TEVector2(popupWidth, popupHeight);

            // Soft drop shadow
            fdl.AddRectFilled(pMin + TEVector2(3.0f, 3.0f), pMax + TEVector2(5.0f, 5.0f),
                              TEColor(0.0f, 0.0f, 0.0f, 0.43f), 6.0f);

            // Background card with sleek border
            fdl.AddRectFilled(pMin, pMax, TEColor(0.071f, 0.086f, 0.118f, 0.96f), 6.0f);
            fdl.AddRect(pMin, pMax, TEColor(0.196f, 0.333f, 0.569f, 0.90f), 6.0f, 1.2f);

            // Render items
            for (int ci = 0; ci < maxShow; ++ci)
            {
                const auto &comp = completions[ci];
                bool isSel = (ci == m_AutoCompleteSelectedIndex);

                const float itemY = pMin.y + 4.0f + (float)ci * itemHeight;
                const TEVector2 rowMin(pMin.x + 3.0f, itemY);
                const TEVector2 rowMax(pMax.x - 3.0f, itemY + itemHeight);

                const bool isHovered = (mousePos.x >= rowMin.x && mousePos.x <= rowMax.x && mousePos.y >= rowMin.y &&
                                        mousePos.y <= rowMax.y);

                if (isHovered)
                {
                    m_AutoCompleteSelectedIndex = ci;
                    isSel = true;
                    if (TimeGUI::IsMouseClicked(0))
                    {
                        int prefixLen = (int)m_CurrentWordPrefix.Length();
                        for (int b = 0; b < prefixLen; ++b)
                        {
                            if (m_Cursor.Col > 0)
                            {
                                TEString &line = m_Lines[m_Cursor.Line];
                                line = line.Substr(0, m_Cursor.Col - 1) + line.Substr(m_Cursor.Col);
                                m_Cursor.Col--;
                            }
                        }
                        TEString toInsert = comp.InsertText.IsEmpty() ? comp.Label : comp.InsertText;
                        InsertTextAtCursor(ResolveSnippetPlaceholders(toInsert));
                        m_ShowAutoComplete = false;
                        SyncFullTextFromLines();
                        break;
                    }
                }

                if (isSel)
                {
                    fdl.AddRectFilled(rowMin, rowMax, TEColor(0.157f, 0.333f, 0.627f, 0.86f), 4.0f);
                }

                // Symbol Kind Badge
                TEString badgeText = "[fn]";
                TEColor badgeCol(0.235f, 0.706f, 1.0f, 1.0f);
                if (comp.Kind == ECodeCompletionKind::Type)
                {
                    badgeText = "[type]";
                    badgeCol = TEColor(0.235f, 0.863f, 0.549f, 1.0f);
                }
                else if (comp.Kind == ECodeCompletionKind::Property)
                {
                    badgeText = "[prop]";
                    badgeCol = TEColor(1.0f, 0.627f, 0.235f, 1.0f);
                }
                else if (comp.Kind == ECodeCompletionKind::Keyword)
                {
                    badgeText = "[kw]";
                    badgeCol = TEColor(0.745f, 0.510f, 1.0f, 1.0f);
                }
                else if (comp.Kind == ECodeCompletionKind::Snippet)
                {
                    badgeText = "[snip]";
                    badgeCol = TEColor(1.0f, 0.392f, 0.667f, 1.0f);
                }
                else if (comp.Kind == ECodeCompletionKind::Global)
                {
                    badgeText = "[glob]";
                    badgeCol = TEColor(1.0f, 0.843f, 0.235f, 1.0f);
                }
                else if (comp.Kind == ECodeCompletionKind::Hook)
                {
                    badgeText = "[hook]";
                    badgeCol = TEColor(0.392f, 0.863f, 0.941f, 1.0f);
                }

                fdl.AddText(rowMin + TEVector2(6.0f, 3.0f), badgeText, badgeCol, 12.0f);

                // Label Text
                fdl.AddText(rowMin + TEVector2(56.0f, 3.0f), comp.Label, TEColor(0.961f, 0.961f, 0.961f, 1.0f), 13.0f);

                // Right-aligned Detail text
                if (!comp.Detail.IsEmpty())
                {
                    TEString cleanDetail = comp.Detail;
                    if (cleanDetail.Length() > 22)
                    {
                        cleanDetail = cleanDetail.Substr(0, 20) + "..";
                    }
                    fdl.AddText(rowMin + TEVector2(detailX, 3.0f), cleanDetail, TEColor(0.510f, 0.549f, 0.608f, 0.86f),
                                12.0f);
                    if (isHovered && comp.Detail.Length() > 22)
                    {
                        TEVector2 tipSize(MeasureCodeTextWidth(comp.Detail) + 16.0f, 24.0f);
                        TEVector2 tipMin(pMax.x + 6.0f, rowMin.y);
                        if (displaySize.x > 0.0f && tipMin.x + tipSize.x > displaySize.x - 10.0f)
                        {
                            tipMin.x = pMin.x - tipSize.x - 6.0f;
                        }
                        TEVector2 tipMax = tipMin + tipSize;
                        fdl.AddRectFilled(tipMin, tipMax, TEColor(0.086f, 0.102f, 0.141f, 0.98f), 4.0f);
                        fdl.AddRect(tipMin, tipMax, TEColor(0.275f, 0.431f, 0.706f, 0.90f), 4.0f, 1.0f);
                        fdl.AddText(tipMin + TEVector2(8.0f, 5.0f), comp.Detail, TEColor(0.902f, 0.922f, 0.961f, 1.0f),
                                    12.0f);
                    }
                }
            }
        }
    }
}
