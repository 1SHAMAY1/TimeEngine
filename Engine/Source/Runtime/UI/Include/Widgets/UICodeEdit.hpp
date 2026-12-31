#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEMap.hpp"
#include "Widgets/UISearchBar.hpp"

enum class ECodeLanguage
{
    TScript,
    Plain
};

enum class ECodeCompletionKind
{
    Keyword,
    Type,
    Hook,
    Function,
    Property,
    Global,
    Snippet
};

struct CodeCompletionItem
{
    TEString Label;
    TEString InsertText;
    TEString Detail;
    ECodeCompletionKind Kind = ECodeCompletionKind::Keyword;
};

struct CodeHighlightToken
{
    TEString Text;
    uint32 Color = 0xFFDCDCDC;
};

struct CodeDiagnostic
{
    int Line = 1;
    int Column = 1;
    int Length = 1;
    TEString Message;
    TEString Suggestion;
    bool IsWarning = false;
};

struct TextCursorPos
{
    int Line = 0;
    int Col = 0;

    bool operator==(const TextCursorPos &o) const { return Line == o.Line && Col == o.Col; }
    bool operator!=(const TextCursorPos &o) const { return !(*this == o); }
    bool operator<(const TextCursorPos &o) const
    {
        if (Line != o.Line)
            return Line < o.Line;
        return Col < o.Col;
    }
};

class TE_API UICodeEdit
{
public:
    UICodeEdit(const TEString &id = "##UICodeEdit");
    ~UICodeEdit();

    void Draw()
    {
        if (m_Visible)
            DrawSelf();
    }
    void DrawSelf();

    const TEString &GetID() const { return m_ID; }
    void SetSize(const TEVector2 &size) { m_Size = size; }
    const TEVector2 &GetSize() const { return m_Size; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsVisible() const { return m_Visible; }

    // Text & Content Management
    const TEString &GetText() const { return m_FullText; }
    void SetText(const TEString &text);
    void Clear();

    // Language & Theme
    void SetLanguage(ECodeLanguage lang);
    ECodeLanguage GetLanguage() const { return m_Language; }

    // Language Providers & Extensibility
    using SyntaxHighlighterFn = TEFunction<TEArray<CodeHighlightToken>(const TEString &lineText)>;
    using CompletionProviderFn = TEFunction<TEArray<CodeCompletionItem>(
        const TEString &prefix, const TEString &linePrefix, const TEString &fullSource)>;
    using ValidationCallbackFn = TEFunction<void(const TEString &fullSource)>;

    static void RegisterDefaultSyntaxHighlighter(ECodeLanguage lang, SyntaxHighlighterFn fn);
    static void RegisterDefaultCompletionProvider(ECodeLanguage lang, CompletionProviderFn fn);

    void SetSyntaxHighlighter(SyntaxHighlighterFn fn);
    void SetCompletionProvider(CompletionProviderFn fn);
    void SetExtraCompletions(const TEArray<CodeCompletionItem> &items);
    void ClearExtraCompletions();

    // Error & Diagnostic Markers
    void SetDiagnostics(const TEArray<CodeDiagnostic> &diagnostics);
    void ClearDiagnostics();
    const TEArray<CodeDiagnostic> &GetDiagnostics() const { return m_Diagnostics; }

    void SetErrorMarker(int line, const TEString &message = "");
    void ClearErrorMarkers();
    int GetErrorLine() const { return m_ErrorLine; }
    const TEString &GetErrorMessage() const { return m_ErrorMessage; }

    // Live Validation
    void SetValidationDebounceSeconds(float seconds) { m_ValidationDebounceSeconds = seconds; }
    float GetValidationDebounceSeconds() const { return m_ValidationDebounceSeconds; }

    // Breakpoint Management (Godot-Style)
    void ToggleBreakpoint(int line);
    void SetBreakpoint(int line, bool enabled);
    bool HasBreakpoint(int line) const;
    void ClearAllBreakpoints();
    const TEMap<int, bool> &GetBreakpoints() const { return m_Breakpoints; }

    // Search Bar Controls
    void SetShowSearchBar(bool show) { m_ShowSearchBar = show; }
    bool IsShowSearchBar() const { return m_ShowSearchBar; }
    void ToggleSearchBar() { m_ShowSearchBar = !m_ShowSearchBar; }

    // Text Editing Operations
    void InsertTextAtCursor(const TEString &text);
    void DeleteSelection();
    void SelectAll();
    void Copy();
    void Cut();
    void Paste();
    void Undo();
    void Redo();
    void PushUndoState();

    // Focus & Shortcuts
    bool IsFocused() const { return m_IsFocused; }
    void SetFocused(bool focused);
    bool OnShortcut(const TEString &shortcutId);
    static bool HasFocusedEditor();
    static bool DispatchFocusedShortcut(const TEString &shortcutId);

    // Cursor Navigation & 2D Scroll
    void SetCursor(int line, int col);
    void JumpToLine(int oneBasedLine, int oneBasedCol = 1);
    TextCursorPos GetCursor() const { return m_Cursor; }
    float GetScrollX() const { return m_ScrollX; }
    float GetScrollY() const { return m_ScrollY; }
    void SetScroll(float x, float y);
    void EnsureCursorVisible();

    // Event Delegates
    TEFunction<void(const TEString &)> OnTextChanged;
    ValidationCallbackFn OnValidateRequested;
    TEFunction<void(int line)> OnLineClicked;
    TEFunction<void(int line, bool enabled)> OnBreakpointToggled;

private:
    void SyncFullTextFromLines();
    void InvalidateHighlightCache();
    void RebuildHighlightCacheIfNeeded() const;
    void UpdateMaxLineWidthIfNeeded() const;
    TEArray<CodeCompletionItem> GetMergedCompletions(const TEString &prefix, const TEString &linePrefix) const;
    void UpdateAutoCompletePrefix(bool forceOpen = false);
    void HandleSearchQuery(const TEString &query);
    void HandleKeyboardInput();
    void HandleMouseInput(const TEVector2 &canvasMin, const TEVector2 &textMin, float gutterScreenX, float charWidth,
                          float lineHeight);
    void ClampCursor();
    bool HasSelection() const;
    void ClearSelection();
    void GetNormalizedSelection(TextCursorPos &outStart, TextCursorPos &outEnd) const;

    TEString m_ID;
    TEVector2 m_Size = {0.0f, 0.0f};
    bool m_Visible = true;
    TEString m_FullText;
    TEArray<TEString> m_Lines;
    TextCursorPos m_Cursor;
    TextCursorPos m_SelectionStart;
    TextCursorPos m_SelectionEnd;
    bool m_IsSelecting = false;

    // Breakpoints
    TEMap<int, bool> m_Breakpoints;
    int m_HoveredGutterLine = 0;

    // Error diagnostic
    int m_ErrorLine = 0;
    TEString m_ErrorMessage;
    TEArray<CodeDiagnostic> m_Diagnostics;
    ECodeLanguage m_Language = ECodeLanguage::TScript;

    // Language Provider Overrides & Cache
    SyntaxHighlighterFn m_SyntaxHighlighter;
    CompletionProviderFn m_CompletionProvider;
    TEArray<CodeCompletionItem> m_ExtraCompletions;
    mutable TEArray<TEArray<CodeHighlightToken>> m_LineTokenCache;
    mutable bool m_TokenCacheDirty = true;

    // Debounced Live Validation
    bool m_ValidationDirty = false;
    float m_ValidationTimer = 0.0f;
    float m_ValidationDebounceSeconds = 0.25f;

    UISearchBar m_SearchBar;
    bool m_ShowSearchBar = false;
    int m_SearchMatchLine = -1;

    float m_BlinkTimer = 0.0f;
    bool m_IsFocused = false;
    uint64_t m_FocusWidgetId = 0u;
    float m_ScrollX = 0.0f;
    float m_ScrollY = 0.0f;
    float m_LastViewportW = 600.0f;
    float m_LastViewportH = 300.0f;
    mutable float m_CachedMaxLineWidth = 0.0f;
    mutable bool m_MaxLineWidthDirty = true;
    TEString m_ListenerName;

    // Undo / Redo History
    struct CodeUndoState
    {
        TEString Text;
        TextCursorPos Cursor;
    };
    TEArray<CodeUndoState> m_UndoStack;
    TEArray<CodeUndoState> m_RedoStack;

    // Autocomplete State
    bool m_ShowAutoComplete = false;
    int m_AutoCompleteSelectedIndex = 0;
    TEString m_CurrentWordPrefix;
};
