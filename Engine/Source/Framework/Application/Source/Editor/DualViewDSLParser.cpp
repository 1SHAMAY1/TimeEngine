#include "PreRequisites.h"
#include "Editor/DualViewDSLParser.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"

TEString DualViewDSLParser::Unquote(const TEString &value)
{
    TEString trimmed = value.Trim();
    if (trimmed.Len() >= 2 && trimmed[0] == '"' && trimmed[trimmed.Len() - 1] == '"')
    {
        return trimmed.Mid(1, trimmed.Len() - 2);
    }
    return trimmed;
}

bool DualViewDSLParser::ParseFloatArray(const TEString &value, TEArray<float> &outValues)
{
    outValues.Clear();
    TEString trimmed = value.Trim();
    if (trimmed.Len() >= 2 && trimmed[0] == '[' && trimmed[trimmed.Len() - 1] == ']')
    {
        trimmed = trimmed.Mid(1, trimmed.Len() - 2);
    }
    auto parts = trimmed.Split(",");
    for (size_t i = 0; i < parts.Num(); ++i)
    {
        TEString p = parts[i].Trim();
        if (!p.IsEmpty())
        {
            outValues.Add(p.ToFloat());
        }
    }
    return !outValues.IsEmpty();
}

static bool ParseBlockHeader(const TEString &header, TEString &outLabel, TEString &outKeyword, TEString &outName)
{
    TEString h = header.Trim();
    if (h.IsEmpty())
        return false;

    int colonIdx = h.Find(":");
    int quoteIdx = h.Find("\"");
    if (colonIdx >= 0 && (quoteIdx < 0 || colonIdx < quoteIdx))
    {
        outLabel = h.Left(static_cast<size_t>(colonIdx)).Trim();
        h = h.Mid(static_cast<size_t>(colonIdx + 1)).Trim();
    }

    int firstQuote = h.Find("\"");
    if (firstQuote >= 0)
    {
        outKeyword = h.Left(static_cast<size_t>(firstQuote)).Trim();
        int secondQuote = h.Find("\"", static_cast<size_t>(firstQuote + 1));
        if (secondQuote > firstQuote)
        {
            outName = h.Mid(static_cast<size_t>(firstQuote + 1), static_cast<size_t>(secondQuote - firstQuote - 1));
        }
    }
    else
    {
        outKeyword = h;
    }

    return !outKeyword.IsEmpty();
}

bool DualViewDSLParser::ParseDSL(const TEString &script, DSLBlock &outRoot, TEString &outError)
{
    outRoot = DSLBlock{};
    outRoot.Keyword = "__root__";
    outError = "";

    TEArray<DSLBlock *> stack;
    stack.Add(&outRoot);

    int lineNum = 1;
    bool inString = false;
    bool escapeNext = false;
    int bracketDepth = 0;
    TEString buffer;

    auto flushProperty = [&](const TEString &stmt, int stmtLine) -> bool
    {
        TEString s = stmt.Trim();
        if (s.IsEmpty())
            return true;

        int eqIdx = s.Find("=");
        if (eqIdx > 0)
        {
            TEString key = s.Left(static_cast<size_t>(eqIdx)).Trim();
            TEString val = s.Mid(static_cast<size_t>(eqIdx + 1)).Trim();
            if (key.IsEmpty() || val.IsEmpty())
            {
                outError = "Line " + TEString::FromInt(stmtLine) + ": Invalid property assignment '" + s + "'";
                return false;
            }
            stack[stack.Num() - 1]->Properties[key] = val;
            return true;
        }
        return true;
    };

    for (size_t i = 0; i < script.Len(); ++i)
    {
        char c = script.c_str()[i];

        if (c == '\n')
        {
            if (inString)
            {
                outError = "Line " + TEString::FromInt(lineNum) + ": Unterminated string literal";
                return false;
            }
            if (!flushProperty(buffer, lineNum))
                return false;
            buffer = "";
            lineNum++;
            continue;
        }

        if (inString)
        {
            buffer += c;
            if (escapeNext)
            {
                escapeNext = false;
            }
            else if (c == '\\')
            {
                escapeNext = true;
            }
            else if (c == '"')
            {
                inString = false;
            }
            continue;
        }

        if (c == '/' && i + 1 < script.Len() && script.c_str()[i + 1] == '/')
        {
            while (i + 1 < script.Len() && script.c_str()[i + 1] != '\n')
                i++;
            continue;
        }

        if (c == '"')
        {
            inString = true;
            buffer += c;
            continue;
        }

        if (c == '[')
        {
            bracketDepth++;
            buffer += c;
            continue;
        }

        if (c == ']')
        {
            bracketDepth--;
            if (bracketDepth < 0)
            {
                outError = "Line " + TEString::FromInt(lineNum) + ": Unexpected closing bracket ']'";
                return false;
            }
            buffer += c;
            continue;
        }

        if (c == '{')
        {
            DSLBlock child;
            child.Line = lineNum;
            if (!ParseBlockHeader(buffer, child.Label, child.Keyword, child.Name))
            {
                outError = "Line " + TEString::FromInt(lineNum) + ": Expected block keyword before '{'";
                return false;
            }
            buffer = "";
            DSLBlock *parent = stack[stack.Num() - 1];
            parent->Children.Add(child);
            stack.Add(&parent->Children[parent->Children.Num() - 1]);
            continue;
        }

        if (c == '}')
        {
            if (!flushProperty(buffer, lineNum))
                return false;
            buffer = "";
            if (stack.Num() <= 1)
            {
                outError = "Line " + TEString::FromInt(lineNum) + ": Unexpected closing brace '}'";
                return false;
            }
            stack.PopBack();
            continue;
        }

        buffer += c;
    }

    if (inString)
    {
        outError = "Line " + TEString::FromInt(lineNum) + ": Unterminated string literal";
        return false;
    }
    if (bracketDepth != 0)
    {
        outError = "Line " + TEString::FromInt(lineNum) + ": Unclosed bracket '['";
        return false;
    }
    if (stack.Num() > 1)
    {
        outError = "Line " + TEString::FromInt(lineNum) + ": Missing closing brace '}'";
        return false;
    }

    return flushProperty(buffer, lineNum);
}

TEArray<CodeHighlightToken> DualViewDSLParser::HighlightLine(const TEString &lineText)
{
    TEArray<CodeHighlightToken> tokens;
    const size_t len = lineText.Len();
    size_t i = 0;

    auto isIdentStart = [](char c) -> bool {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    };
    auto isIdentChar = [&](char c) -> bool {
        return isIdentStart(c) || (c >= '0' && c <= '9');
    };
    auto isDigit = [](char c) -> bool { return c >= '0' && c <= '9'; };

    const uint32 colDefault = 0xFFDCDCDC;
    const uint32 colComment = 0xFF55996A; // ABGR green
    const uint32 colString  = 0xFF7891CE; // ABGR warm orange
    const uint32 colNumber  = 0xFFA8CEB5; // ABGR light green
    const uint32 colKeyword = 0xFFD69C56; // ABGR blue
    const uint32 colProp    = 0xFFFE9CDC; // ABGR light cyan
    const uint32 colBrace   = 0xFF00D7FF; // ABGR gold

    while (i < len)
    {
        char c = lineText[i];

        if (c == '/' && i + 1 < len && lineText[i + 1] == '/')
        {
            CodeHighlightToken tok;
            tok.Text = lineText.Mid(i, len - i);
            tok.Color = colComment;
            tokens.Add(tok);
            break;
        }

        if (c == '"')
        {
            size_t start = i++;
            while (i < len)
            {
                if (lineText[i] == '\\' && i + 1 < len)
                {
                    i += 2;
                    continue;
                }
                if (lineText[i] == '"')
                {
                    i++;
                    break;
                }
                i++;
            }
            CodeHighlightToken tok;
            tok.Text = lineText.Mid(start, i - start);
            tok.Color = colString;
            tokens.Add(tok);
            continue;
        }

        if (isDigit(c) || (c == '-' && i + 1 < len && isDigit(lineText[i + 1])))
        {
            size_t start = i++;
            while (i < len && (isDigit(lineText[i]) || lineText[i] == '.'))
                i++;
            if (i < len && (lineText[i] == 'f' || lineText[i] == 'F'))
                i++;
            CodeHighlightToken tok;
            tok.Text = lineText.Mid(start, i - start);
            tok.Color = colNumber;
            tokens.Add(tok);
            continue;
        }

        if (isIdentStart(c))
        {
            size_t start = i++;
            while (i < len && isIdentChar(lineText[i]))
                i++;
            TEString word = lineText.Mid(start, i - start);

            size_t look = i;
            while (look < len && (lineText[look] == ' ' || lineText[look] == '\t'))
                look++;

            uint32 color = colDefault;
            if (word == "true" || word == "false" || word == "null")
            {
                color = colKeyword;
            }
            else if (look < len && (lineText[look] == '=' || lineText[look] == ':'))
            {
                color = colProp;
            }
            else if (look < len && (lineText[look] == '{' || lineText[look] == '"'))
            {
                color = colKeyword;
            }

            CodeHighlightToken tok;
            tok.Text = word;
            tok.Color = color;
            tokens.Add(tok);
            continue;
        }

        if (c == '{' || c == '}' || c == '[' || c == ']')
        {
            CodeHighlightToken tok;
            tok.Text = lineText.Mid(i, 1);
            tok.Color = colBrace;
            tokens.Add(tok);
            i++;
            continue;
        }

        size_t start = i++;
        while (i < len && !isIdentStart(lineText[i]) && !isDigit(lineText[i]) &&
               lineText[i] != '"' && lineText[i] != '/' && lineText[i] != '{' &&
               lineText[i] != '}' && lineText[i] != '[' && lineText[i] != ']' && lineText[i] != '-')
        {
            i++;
        }
        CodeHighlightToken tok;
        tok.Text = lineText.Mid(start, i - start);
        tok.Color = colDefault;
        tokens.Add(tok);
    }

    return tokens;
}

void DualViewDSLParser::RegisterWithUICodeEdit()
{
    UICodeEdit::RegisterDefaultSyntaxHighlighter(
        ECodeLanguage::DSL,
        [](const TEString &lineText) -> TEArray<CodeHighlightToken>
        { return DualViewDSLParser::HighlightLine(lineText); });
}

namespace
{
    struct DSLUICodeEditAutoRegistrar
    {
        DSLUICodeEditAutoRegistrar() { DualViewDSLParser::RegisterWithUICodeEdit(); }
    };
    static DSLUICodeEditAutoRegistrar s_DSLUICodeEditAutoRegistrar;
}
