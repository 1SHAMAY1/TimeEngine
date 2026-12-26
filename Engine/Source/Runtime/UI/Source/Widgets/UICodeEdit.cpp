#include "PreRequisites.h"
#include "Widgets/UICodeEdit.hpp"
#include "ShortcutManager.hpp"
#include "TimeGUI.hpp"

namespace
{
TEMap<int, UICodeEdit::SyntaxHighlighterFn> &GetDefaultHighlighters()
{
    static TEMap<int, UICodeEdit::SyntaxHighlighterFn> s_Highlighters;
    return s_Highlighters;
}

TEMap<int, UICodeEdit::CompletionProviderFn> &GetDefaultCompletionProviders()
{
    static TEMap<int, UICodeEdit::CompletionProviderFn> s_Providers;
    return s_Providers;
}
} // namespace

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
    : UIWidget(id), m_SearchBar("Find in script (fuzzy matching)...", "##CodeEditSearch")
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
    if (!m_ListenerName.empty())
    {
        ShortcutManager::RemoveListener(m_ListenerName);
    }
}

bool UICodeEdit::OnShortcut(const TEString &shortcutId)
{
    if (!m_IsFocused)
        return false;

    if (shortcutId == "Editor_SelectAll")
    {
        SelectAll();
        return true;
    }
    if (shortcutId == "Editor_Copy")
    {
        Copy();
        return true;
    }
    if (shortcutId == "Editor_Paste")
    {
        Paste();
        return true;
    }
    if (shortcutId == "Editor_Cut")
    {
        Cut();
        return true;
    }
    if (shortcutId == "Editor_Undo")
    {
        Undo();
        return true;
    }
    if (shortcutId == "Editor_Redo")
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

void UICodeEdit::InvalidateHighlightCache() { m_TokenCacheDirty = true; }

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

    TimeGUI::SetClipboardText(selectedText);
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
    TEString clip = TimeGUI::GetClipboardText();
    if (!clip.IsEmpty())
    {
        InsertTextAtCursor(clip);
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
    auto &io = TimeGUI::GetIO();
    bool ctrl = io.KeyCtrl;
    bool shift = io.KeyShift;

    // Shortcuts
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_A))
    {
        SelectAll();
        return;
    }
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_C))
    {
        Copy();
        return;
    }
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_V))
    {
        Paste();
        return;
    }
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_X))
    {
        Cut();
        return;
    }
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_Z))
    {
        if (shift)
            Redo();
        else
            Undo();
        return;
    }
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_Y))
    {
        Redo();
        return;
    }
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_F))
    {
        ToggleSearchBar();
        return;
    }
    if (ctrl && TimeGUI::IsKeyPressed(TimeGUIKey_Space))
    {
        UpdateAutoCompletePrefix(true);
        return;
    }

    // Autocomplete Navigation Keys (takes priority over normal caret movement)
    if (m_ShowAutoComplete)
    {
        if (TimeGUI::IsKeyPressed(TimeGUIKey_UpArrow))
        {
            if (m_AutoCompleteSelectedIndex > 0)
                m_AutoCompleteSelectedIndex--;
            return;
        }
        if (TimeGUI::IsKeyPressed(TimeGUIKey_DownArrow))
        {
            m_AutoCompleteSelectedIndex++;
            return;
        }
        if (TimeGUI::IsKeyPressed(TimeGUIKey_Escape))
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
    };

    TextCursorPos prevPos = m_Cursor;

    if (TimeGUI::IsKeyPressed(TimeGUIKey_LeftArrow))
    {
        if (m_Cursor.Col > 0)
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
    if (TimeGUI::IsKeyPressed(TimeGUIKey_RightArrow))
    {
        int lineLen = (int)m_Lines[m_Cursor.Line].Length();
        if (m_Cursor.Col < lineLen)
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
    if (TimeGUI::IsKeyPressed(TimeGUIKey_UpArrow))
    {
        if (m_Cursor.Line > 0)
        {
            m_Cursor.Line--;
            ClampCursor();
        }
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::IsKeyPressed(TimeGUIKey_DownArrow))
    {
        if (m_Cursor.Line + 1 < (int)m_Lines.Num())
        {
            m_Cursor.Line++;
            ClampCursor();
        }
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::IsKeyPressed(TimeGUIKey_Home))
    {
        m_Cursor.Col = 0;
        updateSelection(prevPos);
        return;
    }
    if (TimeGUI::IsKeyPressed(TimeGUIKey_End))
    {
        m_Cursor.Col = (int)m_Lines[m_Cursor.Line].Length();
        updateSelection(prevPos);
        return;
    }

    if (TimeGUI::IsKeyPressed(TimeGUIKey_Enter) || (m_ShowAutoComplete && TimeGUI::IsKeyPressed(TimeGUIKey_Tab)))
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
                // Replace prefix with chosen insert text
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
        return;
    }

    if (TimeGUI::IsKeyPressed(TimeGUIKey_Tab))
    {
        InsertTextAtCursor("    ");
        return;
    }

    if (TimeGUI::IsKeyPressed(TimeGUIKey_Backspace))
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
        return;
    }

    if (TimeGUI::IsKeyPressed(TimeGUIKey_Delete))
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
        return;
    }

    // Direct Character Typing
    auto queue = TimeGUI::GetInputQueueCharacters();
    if (!queue.IsEmpty())
    {
        for (unsigned int c : queue)
        {
            if (c >= 32 && c != 127)
            {
                char ch = (char)c;
                if (m_Language != ECodeLanguage::Plain && ch == '(')
                {
                    InsertTextAtCursor("()");
                    if (m_Cursor.Col > 0)
                        m_Cursor.Col--;
                }
                else if (m_Language != ECodeLanguage::Plain && ch == '{')
                {
                    const TEString &curLine = m_Lines[m_Cursor.Line];
                    char prevCh =
                        (m_Cursor.Col > 0 && m_Cursor.Col <= (int)curLine.Length()) ? curLine[m_Cursor.Col - 1] : '\0';
                    char nextCh = (m_Cursor.Col < (int)curLine.Length()) ? curLine[m_Cursor.Col] : '\0';
                    if (prevCh != '{' && nextCh != '}')
                    {
                        InsertTextAtCursor("{}");
                        if (m_Cursor.Col > 0)
                            m_Cursor.Col--;
                    }
                    else
                    {
                        InsertTextAtCursor("{");
                    }
                }
                else if (m_Language != ECodeLanguage::Plain && ch == '"')
                {
                    InsertTextAtCursor("\"\"");
                    if (m_Cursor.Col > 0)
                        m_Cursor.Col--;
                }
                else
                {
                    InsertTextAtCursor(TEString(&ch, 1));
                }
            }
        }
        TimeGUI::ClearInputQueueCharacters();
        UpdateAutoCompletePrefix(false);
    }
}

static float MeasureLinePrefixX(const TEString &line, int col)
{
    if (col <= 0 || line.IsEmpty())
        return 0.0f;
    size_t clamped = (size_t)col < line.Length() ? (size_t)col : line.Length();
    return TimeGUI::CalcTextSize(line.Substr(0, clamped)).x;
}

static int FindColumnAtX(const TEString &line, float relX)
{
    if (relX <= 0.0f || line.IsEmpty())
        return 0;
    float prevW = 0.0f;
    for (size_t c = 1; c <= line.Length(); ++c)
    {
        float currW = TimeGUI::CalcTextSize(line.Substr(0, c)).x;
        if (relX < (prevW + currW) * 0.5f)
            return (int)(c - 1);
        prevW = currW;
    }
    return (int)line.Length();
}

void UICodeEdit::HandleMouseInput(const TEVector2 &canvasMin, const TEVector2 &textMin, float charWidth,
                                  float lineHeight, float scrollY)
{
    TEVector2 mousePos = TimeGUI::GetMousePos();
    float gutterWidth = 58.0f;
    float breakpointMargin = 18.0f;

    // Detect hovered gutter line for ghost breakpoint circle
    if (mousePos.x >= canvasMin.x && mousePos.x <= canvasMin.x + gutterWidth)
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

    if (TimeGUI::IsMouseClicked(0) && !TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_None))
    {
        m_IsFocused = false;
        m_ShowAutoComplete = false;
        return;
    }

    if (TimeGUI::IsMouseClicked(0) && TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_None))
    {
        m_IsFocused = true;

        // Check if clicked inside Breakpoint Gutter Margin (0 to 18px)
        if (mousePos.x >= canvasMin.x && mousePos.x <= canvasMin.x + breakpointMargin)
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

        if (OnLineClicked)
        {
            OnLineClicked(clickLine + 1);
        }
    }

    if (m_IsSelecting && TimeGUI::IsMouseDragging(0))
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
    // Search Bar (Ctrl+F)
    if (m_ShowSearchBar)
    {
        TimeGUI::BeginChild("##CodeSearchHeader", TEVector2(0, 36.0f), false);
        {
            float availW = TimeGUI::GetContentRegionAvail().x;
            m_SearchBar.SetSize(TEVector2(availW - 80.0f, 26.0f));
            m_SearchBar.Draw();

            TimeGUI::SameLine();
            if (TimeGUI::Button("Close [X]", TEVector2(70.0f, 24.0f)))
            {
                m_ShowSearchBar = false;
            }
        }
        TimeGUI::EndChild();
        TimeGUI::Separator();
    }

    TEVector2 canvasSize = TEVector2(m_Size.x > 0 ? m_Size.x : 0, m_Size.y > 0 ? m_Size.y : 0);
    TEVector2 caretScreenPos(0.0f, 0.0f);

    TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEColor(0.08f, 0.09f, 0.12f, 1.0f));
    TimeGUI::BeginChild(m_ID.c_str(), canvasSize, true, TimeGUIWindowFlags_HorizontalScrollbar);
    {
        TEVector2 canvasMin = TimeGUI::GetCursorScreenPos();
        TEVector2 avail = TimeGUI::GetContentRegionAvail();

        float lineHeight = TimeGUI::CalcTextSize("A").y + 4.0f;
        float charWidth = TimeGUI::CalcTextSize("M").x;
        float gutterWidth = 58.0f;
        TEVector2 textMin(canvasMin.x + gutterWidth + 8.0f, canvasMin.y + 4.0f);

        // Input Handling: only process keyboard input when this code editor child window itself is focused
        if (TimeGUI::IsMouseClicked(0) && !TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_None))
        {
            m_IsFocused = false;
            m_ShowAutoComplete = false;
        }

        bool isCodeWindowFocused = TimeGUI::IsWindowFocused(TimeGUIFocusedFlags_None);
        if (m_IsFocused && isCodeWindowFocused)
        {
            TimeGUI::GetIO().WantTextInput = true;
            HandleKeyboardInput();
        }

        HandleMouseInput(canvasMin, textMin, charWidth, lineHeight, TimeGUI::GetScrollY());

        // Blink Timer
        m_BlinkTimer += TimeGUI::GetIO().DeltaTime;
        bool showCaret = ((int)(m_BlinkTimer * 2.0f) % 2) == 0;

        // Debounced Live Validation
        if (m_ValidationDirty && OnValidateRequested)
        {
            m_ValidationTimer += TimeGUI::GetIO().DeltaTime;
            if (m_ValidationTimer >= m_ValidationDebounceSeconds)
            {
                m_ValidationDirty = false;
                m_ValidationTimer = 0.0f;
                OnValidateRequested(m_FullText);
            }
        }

        RebuildHighlightCacheIfNeeded();

        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

        // Background Dimensions
        float totalHeight = (float)m_Lines.Num() * lineHeight + 20.0f;
        float totalWidth = avail.x > 800.0f ? avail.x : 800.0f;

        // Draw Gutter Background
        dl.AddRectFilled(canvasMin, TEVector2(canvasMin.x + gutterWidth, canvasMin.y + totalHeight),
                         TIMEGUI_COL32(20, 24, 33, 255));
        dl.AddLine(TEVector2(canvasMin.x + gutterWidth, canvasMin.y),
                   TEVector2(canvasMin.x + gutterWidth, canvasMin.y + totalHeight), TIMEGUI_COL32(40, 46, 60, 255),
                   1.0f);

        // Normalize Selection
        TextCursorPos selStart, selEnd;
        bool hasSel = HasSelection();
        if (hasSel)
        {
            GetNormalizedSelection(selStart, selEnd);
        }

        // Render Lines
        for (size_t i = 0; i < m_Lines.Num(); i++)
        {
            int lineNum = (int)(i + 1);
            float lineY = textMin.y + (float)i * lineHeight;

            const CodeDiagnostic *lineDiag = nullptr;
            for (const auto &d : m_Diagnostics)
            {
                if (d.Line == lineNum)
                {
                    lineDiag = &d;
                    break;
                }
            }
            bool isError = (lineDiag != nullptr) || (m_ErrorLine == lineNum);
            bool isWarningOnly = (lineDiag != nullptr && lineDiag->IsWarning);
            bool isCursorLine = (m_Cursor.Line == (int)i);
            bool hasBreakpoint = HasBreakpoint(lineNum);
            bool isHoveredGutter = (m_HoveredGutterLine == lineNum);

            // Active Line Highlight
            if (isCursorLine)
            {
                dl.AddRectFilled(TEVector2(canvasMin.x + gutterWidth, lineY - 2.0f),
                                 TEVector2(canvasMin.x + totalWidth, lineY + lineHeight - 2.0f),
                                 TIMEGUI_COL32(36, 42, 56, 160));
            }

            // Error Line Highlight
            if (isError)
            {
                dl.AddRectFilled(TEVector2(canvasMin.x + gutterWidth, lineY - 2.0f),
                                 TEVector2(canvasMin.x + totalWidth, lineY + lineHeight - 2.0f),
                                 TIMEGUI_COL32(110, 30, 40, 140));
            }

            // Breakpoint Dot (🔴 Solid Red Circle)
            float circleCenterY = lineY + lineHeight * 0.4f;
            if (hasBreakpoint)
            {
                dl.AddCircleFilled(TEVector2(canvasMin.x + 9.0f, circleCenterY), 5.0f, TIMEGUI_COL32(235, 60, 60, 255));
            }
            else if (isHoveredGutter)
            {
                // Ghost Hover Circle
                dl.AddCircle(TEVector2(canvasMin.x + 9.0f, circleCenterY), 5.0f, TIMEGUI_COL32(235, 60, 60, 100), 12,
                             1.5f);
            }

            // Gutter Line Numbers / Error Marker
            if (isError)
            {
                dl.AddText(TEVector2(canvasMin.x + 18.0f, lineY), TIMEGUI_COL32(255, 75, 75, 255), ">>");
                dl.AddText(TEVector2(canvasMin.x + 32.0f, lineY), TIMEGUI_COL32(255, 75, 75, 255),
                           TEString::FromInt(lineNum).c_str());
            }
            else
            {
                dl.AddText(TEVector2(canvasMin.x + 20.0f, lineY), TIMEGUI_COL32(110, 120, 135, 255),
                           TEString::FromInt(lineNum).c_str());
            }

            // Selection Background on this line
            if (hasSel && (int)i >= selStart.Line && (int)i <= selEnd.Line)
            {
                int startCol = ((int)i == selStart.Line) ? selStart.Col : 0;
                int endCol = ((int)i == selEnd.Line) ? selEnd.Col : (int)m_Lines[i].Length() + 1;

                float selX1 = textMin.x + MeasureLinePrefixX(m_Lines[i], startCol);
                float selX2 = (endCol > (int)m_Lines[i].Length())
                                  ? (textMin.x + MeasureLinePrefixX(m_Lines[i], (int)m_Lines[i].Length()) + charWidth * 0.5f)
                                  : (textMin.x + MeasureLinePrefixX(m_Lines[i], endCol));
                dl.AddRectFilled(TEVector2(selX1, lineY - 1.0f), TEVector2(selX2, lineY + lineHeight - 1.0f),
                                 TIMEGUI_COL32(45, 85, 145, 180));
            }

            // Syntax Highlighted Text
            const TEString &lineText = m_Lines[i];
            if (i < m_LineTokenCache.Num() && !m_LineTokenCache[i].IsEmpty())
            {
                float currX = textMin.x;
                for (const auto &tok : m_LineTokenCache[i])
                {
                    if (tok.Text == "\n")
                        continue;

                    dl.AddText(TEVector2(currX, lineY), tok.Color, tok.Text);
                    currX += TimeGUI::CalcTextSize(tok.Text).x;
                }
            }
            else if (!lineText.IsEmpty())
            {
                dl.AddText(TEVector2(textMin.x, lineY), TIMEGUI_COL32(220, 220, 220, 255), lineText);
            }

            // Diagnostic Underline (Column + Length accurate)
            if (isError && lineText.Length() > 0)
            {
                size_t startCol = 0;
                size_t endCol = lineText.Length();
                if (lineDiag != nullptr && lineDiag->Column >= 1 && lineDiag->Length > 0)
                {
                    startCol = (size_t)Min(lineDiag->Column - 1, (int)lineText.Length());
                    endCol = (size_t)Min((int)startCol + lineDiag->Length, (int)lineText.Length());
                    if (endCol <= startCol && startCol < lineText.Length())
                    {
                        endCol = startCol + 1;
                    }
                }
                else
                {
                    while (startCol < lineText.Length() && (lineText[startCol] == ' ' || lineText[startCol] == '\t'))
                        startCol++;
                }

                if (startCol < endCol)
                {
                    float uX1 = textMin.x + MeasureLinePrefixX(lineText, (int)startCol);
                    float uX2 = textMin.x + MeasureLinePrefixX(lineText, (int)endCol);
                    float uY = lineY + lineHeight - 3.0f;
                    uint32 uCol = isWarningOnly ? TIMEGUI_COL32(245, 195, 65, 255) : TIMEGUI_COL32(255, 65, 65, 255);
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
                if (!tipText.IsEmpty() && mPos.x >= canvasMin.x && mPos.x <= canvasMin.x + totalWidth &&
                    mPos.y >= lineY - 2.0f && mPos.y <= lineY + lineHeight - 2.0f)
                {
                    TimeGUI::SetTooltip(tipText.c_str());
                }
            }

            // Caret on Cursor Line
            if (isCursorLine && m_IsFocused)
            {
                float caretX = textMin.x + MeasureLinePrefixX(lineText, m_Cursor.Col);
                caretScreenPos = TEVector2(caretX, lineY + lineHeight + 2.0f);
                if (showCaret)
                {
                    dl.AddLine(TEVector2(caretX, lineY - 1.0f), TEVector2(caretX, lineY + lineHeight - 3.0f),
                               TIMEGUI_COL32(255, 255, 255, 255), 1.8f);
                }
            }
        }

        // Invisible Item to reserve scroll area
        TimeGUI::Dummy(TEVector2(totalWidth, totalHeight));
    }
    TimeGUI::EndChild();
    TimeGUI::PopStyleColor(1);

    // Autocomplete Floating Recommendation Overlay (Drawn on ForegroundDrawList so it never clips or steals focus)
    if (m_ShowAutoComplete && m_IsFocused && caretScreenPos.x > 0.0f)
    {
        TEString linePrefix =
            (m_Cursor.Line < (int)m_Lines.Num()) ? m_Lines[m_Cursor.Line].Substr(0, m_Cursor.Col) : "";
        auto completions = GetMergedCompletions(m_CurrentWordPrefix, linePrefix);
        if (!completions.IsEmpty())
        {
            TimeGUIDrawList fdl = TimeGUI::GetForegroundDrawList();
            TEVector2 mousePos = TimeGUI::GetMousePos();

            float itemHeight = 22.0f;
            int maxShow = Min((int)completions.Num(), 8);
            float maxLabelW = 120.0f;
            for (int ci = 0; ci < maxShow; ++ci)
            {
                float lw = TimeGUI::CalcTextSize(completions[ci].Label.c_str()).x;
                if (lw > maxLabelW)
                    maxLabelW = lw;
            }
            float detailX = 56.0f + maxLabelW + 16.0f;
            float popupWidth = Max(360.0f, detailX + 175.0f);
            float popupHeight = (float)maxShow * itemHeight + 8.0f;

            TEVector2 pMin = caretScreenPos;
            TEVector2 displaySize = TimeGUI::GetIO().DisplaySize;
            if (displaySize.x > 0.0f && pMin.x + popupWidth > displaySize.x - 20.0f)
            {
                pMin.x = displaySize.x - popupWidth - 20.0f;
            }
            if (displaySize.y > 0.0f && pMin.y + popupHeight > displaySize.y - 20.0f)
            {
                pMin.y = caretScreenPos.y - (TimeGUI::CalcTextSize("A").y + 4.0f) - popupHeight - 4.0f;
            }

            TEVector2 pMax = pMin + TEVector2(popupWidth, popupHeight);

            // Soft drop shadow
            fdl.AddRectFilled(pMin + TEVector2(3.0f, 3.0f), pMax + TEVector2(5.0f, 5.0f), TIMEGUI_COL32(0, 0, 0, 110),
                              6.0f);

            // Background card with sleek border
            fdl.AddRectFilled(pMin, pMax, TIMEGUI_COL32(18, 22, 30, 245), 6.0f);
            fdl.AddRect(pMin, pMax, TIMEGUI_COL32(50, 85, 145, 230), 6.0f, 0, 1.2f);

            // Render items
            for (int ci = 0; ci < maxShow; ++ci)
            {
                const auto &comp = completions[ci];
                bool isSel = (ci == m_AutoCompleteSelectedIndex);

                float itemY = pMin.y + 4.0f + (float)ci * itemHeight;
                TEVector2 rowMin(pMin.x + 3.0f, itemY);
                TEVector2 rowMax(pMax.x - 3.0f, itemY + itemHeight);

                bool isHovered = (mousePos.x >= rowMin.x && mousePos.x <= rowMax.x && mousePos.y >= rowMin.y &&
                                  mousePos.y <= rowMax.y);

                if (isHovered)
                {
                    m_AutoCompleteSelectedIndex = ci;
                    isSel = true;
                    if (TimeGUI::IsMouseClicked(0))
                    {
                        // Commit selection via click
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
                    fdl.AddRectFilled(rowMin, rowMax, TIMEGUI_COL32(40, 85, 160, 220), 4.0f);
                }

                // Symbol Kind Badge
                TEString badgeText = "[fn]";
                unsigned int badgeCol = TIMEGUI_COL32(60, 180, 255, 255);
                if (comp.Kind == ECodeCompletionKind::Type)
                {
                    badgeText = "[type]";
                    badgeCol = TIMEGUI_COL32(60, 220, 140, 255);
                }
                else if (comp.Kind == ECodeCompletionKind::Property)
                {
                    badgeText = "[prop]";
                    badgeCol = TIMEGUI_COL32(255, 160, 60, 255);
                }
                else if (comp.Kind == ECodeCompletionKind::Keyword)
                {
                    badgeText = "[kw]";
                    badgeCol = TIMEGUI_COL32(190, 130, 255, 255);
                }
                else if (comp.Kind == ECodeCompletionKind::Snippet)
                {
                    badgeText = "[snip]";
                    badgeCol = TIMEGUI_COL32(255, 100, 170, 255);
                }
                else if (comp.Kind == ECodeCompletionKind::Global)
                {
                    badgeText = "[glob]";
                    badgeCol = TIMEGUI_COL32(255, 215, 60, 255);
                }
                else if (comp.Kind == ECodeCompletionKind::Hook)
                {
                    badgeText = "[hook]";
                    badgeCol = TIMEGUI_COL32(100, 220, 240, 255);
                }

                fdl.AddText(rowMin + TEVector2(6.0f, 3.0f), badgeCol, badgeText);

                // Label Text
                fdl.AddText(rowMin + TEVector2(56.0f, 3.0f), TIMEGUI_COL32(245, 245, 245, 255), comp.Label);

                // Right-aligned Detail text
                if (!comp.Detail.IsEmpty())
                {
                    TEString cleanDetail = comp.Detail;
                    if (cleanDetail.Length() > 22)
                    {
                        cleanDetail = cleanDetail.Substr(0, 20) + "..";
                    }
                    fdl.AddText(rowMin + TEVector2(detailX, 3.0f), TIMEGUI_COL32(130, 140, 155, 220), cleanDetail);
                    if (isHovered && comp.Detail.Length() > 22)
                    {
                        TEVector2 tipSize = TimeGUI::CalcTextSize(comp.Detail.c_str()) + TEVector2(16.0f, 10.0f);
                        TEVector2 tipMin(pMax.x + 6.0f, rowMin.y);
                        if (displaySize.x > 0.0f && tipMin.x + tipSize.x > displaySize.x - 10.0f)
                        {
                            tipMin.x = pMin.x - tipSize.x - 6.0f;
                        }
                        TEVector2 tipMax = tipMin + tipSize;
                        fdl.AddRectFilled(tipMin, tipMax, TIMEGUI_COL32(22, 26, 36, 250), 4.0f);
                        fdl.AddRect(tipMin, tipMax, TIMEGUI_COL32(70, 110, 180, 230), 4.0f, 0, 1.0f);
                        fdl.AddText(tipMin + TEVector2(8.0f, 5.0f), TIMEGUI_COL32(230, 235, 245, 255), comp.Detail);
                    }
                }
            }
        }
    }

    if (m_ShowDiagnosticsPanel)
    {
        DrawDiagnosticsPanel();
    }
}

void UICodeEdit::DrawDiagnosticsPanel()
{
    TEString panelId = m_ID + "_Diagnostics";
    TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEColor(0.06f, 0.07f, 0.09f, 1.0f));
    if (TimeGUI::BeginChild(panelId.c_str(), TEVector2(0.0f, 68.0f), true))
    {
        if (m_Diagnostics.IsEmpty() && m_ErrorLine <= 0)
        {
            TimeGUI::TextColored(TEColor(0.35f, 0.90f, 0.45f, 1.0f), "[OK] No syntax errors.");
        }
        else if (m_Diagnostics.IsEmpty() && m_ErrorLine > 0)
        {
            TimeGUI::TextColored(TEColor(0.95f, 0.35f, 0.35f, 1.0f),
                                 ("[Error] Line " + TEString::FromInt(m_ErrorLine) + ": " + m_ErrorMessage).c_str());
        }
        else
        {
            for (const auto &d : m_Diagnostics)
            {
                TEColor col = d.IsWarning ? TEColor(0.96f, 0.78f, 0.25f, 1.0f) : TEColor(0.95f, 0.35f, 0.35f, 1.0f);
                TEString prefix = d.IsWarning ? "[Warning] Line " : "[Error] Line ";
                TEString text =
                    prefix + TEString::FromInt(d.Line) + ":" + TEString::FromInt(d.Column) + ": " + d.Message;
                if (!d.Suggestion.IsEmpty())
                {
                    text += " [Suggestion: " + d.Suggestion + "]";
                }
                TimeGUI::TextColored(col, text.c_str());
            }
        }
    }
    TimeGUI::EndChild();
    TimeGUI::PopStyleColor(1);
}
