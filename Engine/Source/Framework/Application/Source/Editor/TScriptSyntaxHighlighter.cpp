#include "PreRequisites.h"
#include "TScriptSyntaxHighlighter.hpp"
#include "Reflection/TEReflection.hpp"
#include "ComponentRegistry.hpp"
#include "TScriptAutoComplete.hpp"

namespace
{
inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }
inline bool IsAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool IsAlNum(char c) { return IsAlpha(c) || IsDigit(c); }
} // namespace

unsigned int TScriptSyntaxHighlighter::GetColorForTokenType(TScriptSyntaxTokenType type)
{
    switch (type)
    {
    case TScriptSyntaxTokenType::Keyword:
        return TIMEGUI_COL32(255, 121, 198, 255); // Pink / Purple keyword (Godot/VSCode)
    case TScriptSyntaxTokenType::Type:
        return TIMEGUI_COL32(78, 201, 176, 255); // Teal type
    case TScriptSyntaxTokenType::Hook:
        return TIMEGUI_COL32(220, 220, 170, 255); // Gold / Yellow lifecycle hook
    case TScriptSyntaxTokenType::GlobalAPI:
        return TIMEGUI_COL32(156, 220, 254, 255); // Light Blue API / Global
    case TScriptSyntaxTokenType::Macro:
        return TIMEGUI_COL32(186, 134, 240, 255); // Violet macro / annotation
    case TScriptSyntaxTokenType::Number:
        return TIMEGUI_COL32(181, 206, 168, 255); // Light green number
    case TScriptSyntaxTokenType::String:
        return TIMEGUI_COL32(206, 145, 120, 255); // Coral / Orange string
    case TScriptSyntaxTokenType::Comment:
        return TIMEGUI_COL32(106, 153, 85, 255); // Green comment
    case TScriptSyntaxTokenType::Operator:
        return TIMEGUI_COL32(218, 112, 214, 255); // Operator
    case TScriptSyntaxTokenType::Punctuation:
        return TIMEGUI_COL32(200, 200, 200, 255); // Light gray
    case TScriptSyntaxTokenType::Error:
        return TIMEGUI_COL32(244, 71, 71, 255); // Red error
    case TScriptSyntaxTokenType::Default:
    default:
        return TIMEGUI_COL32(220, 220, 220, 255); // Default off-white text
    }
}

bool TScriptSyntaxHighlighter::IsKeyword(const TEString &word)
{
    static const TEArray<TEString> keywords = {"class", "let",      "var",    "if",     "else",   "switch",
                                               "case",  "default",  "break",  "parallel", "branch", "while",
                                               "for",   "return",   "public", "private", "protected", "and",
                                               "or",    "not",      "true",   "false",  "nil"};
    for (const auto &kw : keywords)
    {
        if (word == kw)
            return true;
    }
    return false;
}

bool TScriptSyntaxHighlighter::IsType(const TEString &word)
{
    // Check reflected classes in engine reflection registry
    if (TEReflectionRegistry::Get().FindClass(word) != nullptr)
        return true;

    // Check registered engine components
    if (ComponentRegistry::Get().GetMetadata(word) != nullptr)
        return true;

    // Check types registered in TScriptAutoComplete registry
    for (const auto &item : TScriptAutoComplete::GetAllBuiltins())
    {
        if (item.Kind == TScriptCompletionKind::Type && item.Label == word)
            return true;
    }

    return false;
}

bool TScriptSyntaxHighlighter::IsHook(const TEString &word)
{
    // Dynamic: Check lifecycle hooks registered in TScriptAutoComplete
    for (const auto &item : TScriptAutoComplete::GetAllBuiltins())
    {
        if (item.Kind == TScriptCompletionKind::Hook && item.Label == word)
            return true;
    }
    return false;
}

bool TScriptSyntaxHighlighter::IsGlobalAPI(const TEString &word)
{
    // Check reflected global functions in engine reflection registry
    if (TEReflectionRegistry::Get().FindFunction(word) != nullptr)
        return true;

    // Check if word is a dotted namespace prefix in TEReflectionRegistry (e.g. Camera2D, TimeGUI)
    const TEString nsPrefix = word + ".";
    bool foundNamespace = false;
    TEReflectionRegistry::Get().GetAllFunctionIds().ForEach(
        [&](const TEString &fnName, const TEFuncId &)
        {
            if (!foundNamespace && fnName.StartsWith(nsPrefix))
            {
                foundNamespace = true;
            }
        });
    if (foundNamespace)
        return true;

    // Check global APIs and functions in TScriptAutoComplete registry
    for (const auto &item : TScriptAutoComplete::GetAllBuiltins())
    {
        if ((item.Kind == TScriptCompletionKind::Global || item.Kind == TScriptCompletionKind::Function) &&
            (item.Label == word || item.Label.StartsWith(word + "(") || item.Label.StartsWith(word + ".")))
        {
            return true;
        }
    }

    return false;
}

bool TScriptSyntaxHighlighter::IsMacro(const TEString &word)
{
    return word == "TE_CLASS" || word == "TE_STRUCT" || word == "TE_ENUM" || word == "TE_PROPERTY" ||
           word == "TE_FUNCTION" || word == "GENERATED_BODY" || word == "GENERATED_STRUCT_BODY";
}

TEArray<TScriptHighlightedToken> TScriptSyntaxHighlighter::Highlight(const TEString &source)
{
    TEArray<TScriptHighlightedToken> tokens;
    const char *p = source.c_str();
    int line = 1;
    int col = 1;

    while (*p)
    {
        // Newline
        if (*p == '\n')
        {
            TScriptHighlightedToken tok;
            tok.type = TScriptSyntaxTokenType::Punctuation;
            tok.text = "\n";
            tok.color = GetColorForTokenType(tok.type);
            tok.line = line;
            tok.column = col;
            tokens.push_back(tok);
            p++;
            line++;
            col = 1;
            continue;
        }

        // Whitespace (excluding newline)
        if (isspace((unsigned char)*p))
        {
            const char *start = p;
            int startCol = col;
            while (*p && isspace((unsigned char)*p) && *p != '\n')
            {
                p++;
                col++;
            }
            TScriptHighlightedToken tok;
            tok.type = TScriptSyntaxTokenType::Default;
            tok.text = TEString(start, p - start);
            tok.color = GetColorForTokenType(tok.type);
            tok.line = line;
            tok.column = startCol;
            tokens.push_back(tok);
            continue;
        }

        // Single-line comment
        if (p[0] == '/' && p[1] == '/')
        {
            const char *start = p;
            int startCol = col;
            while (*p && *p != '\n')
            {
                p++;
                col++;
            }
            TScriptHighlightedToken tok;
            tok.type = TScriptSyntaxTokenType::Comment;
            tok.text = TEString(start, p - start);
            tok.color = GetColorForTokenType(tok.type);
            tok.line = line;
            tok.column = startCol;
            tokens.push_back(tok);
            continue;
        }

        // String literal
        if (*p == '"' || *p == '\'')
        {
            char quote = *p;
            const char *start = p;
            int startCol = col;
            p++;
            col++;
            while (*p && *p != quote && *p != '\n')
            {
                if (*p == '\\' && *(p + 1))
                {
                    p += 2;
                    col += 2;
                }
                else
                {
                    p++;
                    col++;
                }
            }
            if (*p == quote)
            {
                p++;
                col++;
            }
            TScriptHighlightedToken tok;
            tok.type = TScriptSyntaxTokenType::String;
            tok.text = TEString(start, p - start);
            tok.color = GetColorForTokenType(tok.type);
            tok.line = line;
            tok.column = startCol;
            tokens.push_back(tok);
            continue;
        }

        // Number literal
        if (IsDigit(*p) || (*p == '.' && IsDigit(*(p + 1))))
        {
            const char *start = p;
            int startCol = col;
            bool hasDot = false;
            while (IsDigit(*p) || (*p == '.' && !hasDot))
            {
                if (*p == '.')
                    hasDot = true;
                p++;
                col++;
            }
            if (*p == 'f' || *p == 'F')
            {
                p++;
                col++;
            }
            TScriptHighlightedToken tok;
            tok.type = TScriptSyntaxTokenType::Number;
            tok.text = TEString(start, p - start);
            tok.color = GetColorForTokenType(tok.type);
            tok.line = line;
            tok.column = startCol;
            tokens.push_back(tok);
            continue;
        }

        // Identifier, Keyword, Hook, Type, Macro
        if (IsAlpha(*p) || *p == '_')
        {
            const char *start = p;
            int startCol = col;
            while (IsAlNum(*p) || *p == '_')
            {
                p++;
                col++;
            }
            TEString word(start, p - start);
            TScriptSyntaxTokenType type = TScriptSyntaxTokenType::Default;
            if (IsMacro(word))
                type = TScriptSyntaxTokenType::Macro;
            else if (IsHook(word))
                type = TScriptSyntaxTokenType::Hook;
            else if (IsType(word))
                type = TScriptSyntaxTokenType::Type;
            else if (IsKeyword(word))
                type = TScriptSyntaxTokenType::Keyword;
            else if (IsGlobalAPI(word))
                type = TScriptSyntaxTokenType::GlobalAPI;

            TScriptHighlightedToken tok;
            tok.type = type;
            tok.text = word;
            tok.color = GetColorForTokenType(type);
            tok.line = line;
            tok.column = startCol;
            tokens.push_back(tok);

            // Support dotted API calls like Camera2D.AddTrauma or TimeGUI.Button
            if (*p == '.' && (IsAlpha(*(p + 1)) || *(p + 1) == '_'))
            {
                TScriptHighlightedToken dotTok;
                dotTok.type = TScriptSyntaxTokenType::Punctuation;
                dotTok.text = ".";
                dotTok.color = GetColorForTokenType(dotTok.type);
                dotTok.line = line;
                dotTok.column = col;
                tokens.push_back(dotTok);
                p++;
                col++;

                const char *mStart = p;
                int mStartCol = col;
                while (IsAlNum(*p) || *p == '_')
                {
                    p++;
                    col++;
                }
                TEString member(mStart, p - mStart);
                TEString fullName = word + "." + member;
                TScriptSyntaxTokenType mType = TScriptSyntaxTokenType::Default;
                if (TEReflectionRegistry::Get().FindFunction(fullName) != nullptr || IsGlobalAPI(fullName))
                {
                    mType = TScriptSyntaxTokenType::GlobalAPI;
                }
                else if (IsHook(member))
                {
                    mType = TScriptSyntaxTokenType::Hook;
                }

                TScriptHighlightedToken mTok;
                mTok.type = mType;
                mTok.text = member;
                mTok.color = GetColorForTokenType(mType);
                mTok.line = line;
                mTok.column = mStartCol;
                tokens.push_back(mTok);
            }
            continue;
        }

        // Operators & Punctuation
        char ch = *p;
        const char *start = p;
        int startCol = col;
        p++;
        col++;
        TScriptSyntaxTokenType type = TScriptSyntaxTokenType::Punctuation;
        if (ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '%' || ch == '=' || ch == '<' || ch == '>' ||
            ch == '!')
        {
            if (*p == '=' || (*start == '+' && *p == '+') || (*start == '-' && *p == '-') ||
                (*start == '&' && *p == '&') || (*start == '|' && *p == '|'))
            {
                p++;
                col++;
            }
            type = TScriptSyntaxTokenType::Operator;
        }

        TScriptHighlightedToken tok;
        tok.type = type;
        tok.text = TEString(start, p - start);
        tok.color = GetColorForTokenType(type);
        tok.line = line;
        tok.column = startCol;
        tokens.push_back(tok);
    }

    return tokens;
}

TEArray<CodeHighlightToken> TScriptSyntaxHighlighter::HighlightLine(const TEString &lineText)
{
    TEArray<TScriptHighlightedToken> raw = Highlight(lineText);
    TEArray<CodeHighlightToken> out;
    out.Reserve(raw.Num());
    for (const auto &tok : raw)
    {
        CodeHighlightToken item;
        item.Text = tok.text;
        item.Color = tok.color;
        out.Add(item);
    }
    return out;
}
