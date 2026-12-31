#include "PreRequisites.h"
#include "TScriptSyntaxHighlighter.hpp"
#include "Reflection/TEReflection.hpp"
#include "ComponentRegistry.hpp"
#include "TScriptAutoComplete.hpp"

static inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }
static inline bool IsAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static inline bool IsAlNum(char c) { return IsAlpha(c) || IsDigit(c); }

static constexpr unsigned int PackRGBA(unsigned int r, unsigned int g, unsigned int b, unsigned int a)
{
    return (a << 24) | (b << 16) | (g << 8) | r;
}

unsigned int TScriptSyntaxHighlighter::GetColorForTokenType(TScriptSyntaxTokenType type)
{
    switch (type)
    {
    case TScriptSyntaxTokenType::ControlKeyword:
        return PackRGBA(255, 123, 114, 255); // #FF7B72 Vivid coral-rose
    case TScriptSyntaxTokenType::DeclarationKeyword:
        return PackRGBA(121, 192, 255, 255); // #79C0FF Crisp indigo-blue
    case TScriptSyntaxTokenType::BoolNilConstant:
        return PackRGBA(210, 168, 255, 255); // #D2A8FF Bright magenta
    case TScriptSyntaxTokenType::Type:
        return PackRGBA(57, 208, 184, 255); // #39D0B8 Crisp teal-cyan
    case TScriptSyntaxTokenType::FunctionCall:
        return PackRGBA(242, 204, 96, 255); // #F2CC60 Warm bright gold
    case TScriptSyntaxTokenType::Hook:
        return PackRGBA(255, 166, 87, 255); // #FFA657 Luminous amber
    case TScriptSyntaxTokenType::PropertyField:
        return PackRGBA(124, 232, 255, 255); // #7CE8FF Sky aqua
    case TScriptSyntaxTokenType::GlobalAPI:
        return PackRGBA(165, 180, 252, 255); // #A5B4FC Periwinkle
    case TScriptSyntaxTokenType::Macro:
        return PackRGBA(244, 114, 182, 255); // #F472B6 Electric orchid
    case TScriptSyntaxTokenType::Number:
        return PackRGBA(163, 230, 53, 255); // #A3E635 Bright lime-mint
    case TScriptSyntaxTokenType::String:
        return PackRGBA(134, 239, 172, 255); // #86EFAC Mint-emerald
    case TScriptSyntaxTokenType::Comment:
        return PackRGBA(125, 133, 144, 255); // #7D8590 Cool muted slate
    case TScriptSyntaxTokenType::Operator:
        return PackRGBA(229, 231, 235, 255); // #E5E7EB Crisp white-silver
    case TScriptSyntaxTokenType::Punctuation:
        return PackRGBA(156, 163, 175, 255); // #9CA3AF Muted cool gray
    case TScriptSyntaxTokenType::Error:
        return PackRGBA(255, 85, 85, 255); // #FF5555 Vivid crimson
    case TScriptSyntaxTokenType::Default:
    default:
        return PackRGBA(243, 244, 246, 255); // #F3F4F6 Crisp off-white identifier
    }
}

static TScriptSyntaxTokenType ClassifyKeyword(const TEString &word)
{
    static const char *kControl[] = {"if",     "else",    "switch", "case",   "default",
                                     "break",  "parallel", "branch", "while", "for",     "return"};
    for (const char *kw : kControl)
    {
        if (word == kw)
            return TScriptSyntaxTokenType::ControlKeyword;
    }
    static const char *kDecl[] = {"class", "let", "var", "public"};
    for (const char *kw : kDecl)
    {
        if (word == kw)
            return TScriptSyntaxTokenType::DeclarationKeyword;
    }
    static const char *kBoolNil[] = {"and", "or", "not", "true", "false", "nil"};
    for (const char *kw : kBoolNil)
    {
        if (word == kw)
            return TScriptSyntaxTokenType::BoolNilConstant;
    }
    return TScriptSyntaxTokenType::Default;
}

bool TScriptSyntaxHighlighter::IsKeyword(const TEString &word)
{
    return ClassifyKeyword(word) != TScriptSyntaxTokenType::Default;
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
           word == "TE_FUNCTION" || word == "GENERATED_BODY";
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
            const char *lookahead = p;
            while (*lookahead == ' ' || *lookahead == '\t')
                ++lookahead;
            const bool followedByParen = (*lookahead == '(');

            TScriptSyntaxTokenType type = TScriptSyntaxTokenType::Default;
            if (IsMacro(word))
                type = TScriptSyntaxTokenType::Macro;
            else if (IsHook(word))
                type = TScriptSyntaxTokenType::Hook;
            else if (IsType(word))
                type = TScriptSyntaxTokenType::Type;
            else
            {
                const TScriptSyntaxTokenType kwType = ClassifyKeyword(word);
                if (kwType != TScriptSyntaxTokenType::Default)
                    type = kwType;
                else if (IsGlobalAPI(word))
                    type = TScriptSyntaxTokenType::GlobalAPI;
                else if (followedByParen)
                    type = TScriptSyntaxTokenType::FunctionCall;
            }

            TScriptHighlightedToken tok;
            tok.type = type;
            tok.text = word;
            tok.color = GetColorForTokenType(type);
            tok.line = line;
            tok.column = startCol;
            tokens.push_back(tok);

            // Support dotted API calls & member property access like Camera2D.AddTrauma or player.speed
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
                const char *mLook = p;
                while (*mLook == ' ' || *mLook == '\t')
                    ++mLook;
                const bool memberIsCall = (*mLook == '(');
                TEString member(mStart, p - mStart);
                TEString fullName = word + "." + member;
                TScriptSyntaxTokenType mType = TScriptSyntaxTokenType::PropertyField;
                if (TEReflectionRegistry::Get().FindFunction(fullName) != nullptr || IsGlobalAPI(fullName))
                {
                    mType = memberIsCall ? TScriptSyntaxTokenType::FunctionCall : TScriptSyntaxTokenType::GlobalAPI;
                }
                else if (IsHook(member))
                {
                    mType = TScriptSyntaxTokenType::Hook;
                }
                else if (memberIsCall)
                {
                    mType = TScriptSyntaxTokenType::FunctionCall;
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
