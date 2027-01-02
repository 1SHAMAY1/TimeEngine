#include "TEHTParser.hpp"
#include "TEHTValidator.hpp"

#include <cctype>

namespace TEHT
{
namespace
{
std::string Trim(const std::string &s)
{
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
        ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
        --end;
    return s.substr(start, end - start);
}

std::string StripComments(const std::string &src)
{
    std::string out;
    out.reserve(src.size());
    size_t i = 0;
    const size_t n = src.size();
    bool inString = false;
    bool inChar = false;
    while (i < n)
    {
        char c = src[i];
        char next = (i + 1 < n) ? src[i + 1] : '\0';
        if (inString)
        {
            out.push_back(c);
            if (c == '\\' && i + 1 < n)
            {
                out.push_back(next);
                i += 2;
                continue;
            }
            if (c == '"')
                inString = false;
            ++i;
            continue;
        }
        if (inChar)
        {
            out.push_back(c);
            if (c == '\\' && i + 1 < n)
            {
                out.push_back(next);
                i += 2;
                continue;
            }
            if (c == '\'')
                inChar = false;
            ++i;
            continue;
        }
        if (c == '"')
        {
            inString = true;
            out.push_back(c);
            ++i;
            continue;
        }
        if (c == '\'')
        {
            inChar = true;
            out.push_back(c);
            ++i;
            continue;
        }
        if (c == '/' && next == '/')
        {
            while (i < n && src[i] != '\n')
                ++i;
            continue;
        }
        if (c == '/' && next == '*')
        {
            i += 2;
            while (i + 1 < n && !(src[i] == '*' && src[i + 1] == '/'))
            {
                if (src[i] == '\n')
                    out.push_back('\n');
                ++i;
            }
            i += 2;
            continue;
        }
        out.push_back(c);
        ++i;
    }
    return out;
}

bool IsIdentStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }

bool IsIdentChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

bool MatchKeyword(const std::string &s, size_t pos, const char *kw)
{
    const size_t len = std::char_traits<char>::length(kw);
    if (pos + len > s.size())
        return false;
    if (pos > 0 && IsIdentChar(s[pos - 1]))
        return false;
    if (s.compare(pos, len, kw) != 0)
        return false;
    if (pos + len < s.size() && IsIdentChar(s[pos + len]))
        return false;
    return true;
}

void SkipWS(const std::string &s, size_t &i)
{
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i])))
        ++i;
}

std::string ReadIdent(const std::string &s, size_t &i)
{
    SkipWS(s, i);
    size_t start = i;
    if (i < s.size() && IsIdentStart(s[i]))
    {
        ++i;
        while (i < s.size() && IsIdentChar(s[i]))
            ++i;
    }
    return s.substr(start, i - start);
}

std::string ReadParenArgs(const std::string &s, size_t &i)
{
    SkipWS(s, i);
    if (i >= s.size() || s[i] != '(')
        return "";
    ++i;
    const size_t start = i;
    int depth = 1;
    bool inStr = false;
    while (i < s.size() && depth > 0)
    {
        char c = s[i];
        if (inStr)
        {
            if (c == '\\' && i + 1 < s.size())
            {
                i += 2;
                continue;
            }
            if (c == '"')
                inStr = false;
            ++i;
            continue;
        }
        if (c == '"')
            inStr = true;
        else if (c == '(')
            ++depth;
        else if (c == ')')
            --depth;
        ++i;
    }
    if (depth == 0)
        return s.substr(start, i - start - 1);
    return "";
}

std::vector<std::string> SplitTopLevelArgs(const std::string &args)
{
    std::vector<std::string> result;
    std::string cur;
    int angle = 0;
    int paren = 0;
    int brace = 0;
    bool inStr = false;
    for (size_t i = 0; i < args.size(); ++i)
    {
        char c = args[i];
        if (inStr)
        {
            cur.push_back(c);
            if (c == '\\' && i + 1 < args.size())
            {
                cur.push_back(args[++i]);
                continue;
            }
            if (c == '"')
                inStr = false;
            continue;
        }
        if (c == '"')
        {
            inStr = true;
            cur.push_back(c);
        }
        else if (c == '<')
        {
            ++angle;
            cur.push_back(c);
        }
        else if (c == '>' && angle > 0)
        {
            --angle;
            cur.push_back(c);
        }
        else if (c == '(')
        {
            ++paren;
            cur.push_back(c);
        }
        else if (c == ')' && paren > 0)
        {
            --paren;
            cur.push_back(c);
        }
        else if (c == '{')
        {
            ++brace;
            cur.push_back(c);
        }
        else if (c == '}' && brace > 0)
        {
            --brace;
            cur.push_back(c);
        }
        else if (c == ',' && angle == 0 && paren == 0 && brace == 0)
        {
            std::string t = Trim(cur);
            if (!t.empty())
                result.push_back(t);
            cur.clear();
        }
        else
        {
            cur.push_back(c);
        }
    }
    std::string t = Trim(cur);
    if (!t.empty())
        result.push_back(t);
    return result;
}

std::string Unquote(const std::string &s)
{
    std::string t = Trim(s);
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"')
        return t.substr(1, t.size() - 2);
    return t;
}

void ParseClassMetadata(const std::string &metaArgs, ReflectedClass &cls)
{
    for (const auto &raw : SplitTopLevelArgs(metaArgs))
    {
        std::string p = Trim(raw);
        if (p == "Component")
            cls.IsComponent = true;
        else if (p == "Internal")
            cls.IsInternal = true;
        else if (p.rfind("DisplayName", 0) == 0)
        {
            size_t eq = p.find('=');
            if (eq != std::string::npos)
                cls.DisplayName = Unquote(p.substr(eq + 1));
        }
        else if (p.rfind("Category", 0) == 0)
        {
            size_t eq = p.find('=');
            if (eq != std::string::npos)
                cls.Category = Unquote(p.substr(eq + 1));
        }
        else if (p.rfind("IconKey", 0) == 0)
        {
            size_t eq = p.find('=');
            if (eq != std::string::npos)
                cls.IconKey = Unquote(p.substr(eq + 1));
        }
    }
}

int CountLineNumber(const std::string &s, size_t pos)
{
    int line = 1;
    const size_t limit = (pos < s.size()) ? pos : s.size();
    for (size_t k = 0; k < limit; ++k)
    {
        if (s[k] == '\n')
            ++line;
    }
    return line;
}

bool ContainsStandaloneKeyword(const std::string &s, const char *kw)
{
    const size_t len = std::char_traits<char>::length(kw);
    for (size_t pos = 0; pos + len <= s.size(); ++pos)
    {
        if (MatchKeyword(s, pos, kw))
            return true;
    }
    return false;
}

bool ParseMemberDeclaration(const std::string &s, size_t &i, std::string &outType, std::string &outName,
                            bool &outIsStatic, bool &outIsConst)
{
    outIsStatic = false;
    outIsConst = false;
    SkipWS(s, i);
    const size_t start = i;
    int angle = 0;
    int paren = 0;
    int brace = 0;
    bool inStr = false;
    while (i < s.size())
    {
        char c = s[i];
        if (inStr)
        {
            if (c == '\\' && i + 1 < s.size())
            {
                i += 2;
                continue;
            }
            if (c == '"')
                inStr = false;
            ++i;
            continue;
        }
        if (c == '"')
            inStr = true;
        else if (c == '<')
            ++angle;
        else if (c == '>' && angle > 0)
            --angle;
        else if (c == '(')
            ++paren;
        else if (c == ')' && paren > 0)
            --paren;
        else if (c == '{')
            ++brace;
        else if (c == '}' && brace > 0)
            --brace;
        else if (c == ';' && angle == 0 && paren == 0 && brace == 0)
            break;
        ++i;
    }
    if (i >= s.size() || s[i] != ';')
        return false;

    std::string decl = Trim(s.substr(start, i - start));
    ++i; // consume ';'

    size_t eqPos = std::string::npos;
    angle = paren = brace = 0;
    for (size_t k = 0; k < decl.size(); ++k)
    {
        char c = decl[k];
        if (c == '<')
            ++angle;
        else if (c == '>' && angle > 0)
            --angle;
        else if (c == '(')
            ++paren;
        else if (c == ')' && paren > 0)
            --paren;
        else if (c == '{')
        {
            if (angle == 0 && paren == 0 && brace == 0)
            {
                eqPos = k;
                break;
            }
            ++brace;
        }
        else if (c == '}' && brace > 0)
            --brace;
        else if (c == '=' && angle == 0 && paren == 0 && brace == 0)
        {
            eqPos = k;
            break;
        }
    }
    if (eqPos != std::string::npos)
        decl = Trim(decl.substr(0, eqPos));
    if (decl.empty())
        return false;

    size_t nameEnd = decl.size();
    while (nameEnd > 0 && std::isspace(static_cast<unsigned char>(decl[nameEnd - 1])))
        --nameEnd;
    size_t nameStart = nameEnd;
    while (nameStart > 0 && IsIdentChar(decl[nameStart - 1]))
        --nameStart;
    if (nameStart == nameEnd)
        return false;

    outName = decl.substr(nameStart, nameEnd - nameStart);
    outType = Trim(decl.substr(0, nameStart));

    // Token-aware leading qualifier stripping (handles static, inline, constexpr, const, mutable in any order)
    while (true)
    {
        if (MatchKeyword(outType, 0, "static"))
        {
            outIsStatic = true;
            outType = Trim(outType.substr(6));
        }
        else if (MatchKeyword(outType, 0, "inline"))
        {
            outType = Trim(outType.substr(6));
        }
        else if (MatchKeyword(outType, 0, "constexpr"))
        {
            outIsConst = true;
            outType = Trim(outType.substr(9));
        }
        else if (MatchKeyword(outType, 0, "const"))
        {
            outIsConst = true;
            outType = Trim(outType.substr(5));
        }
        else if (MatchKeyword(outType, 0, "mutable"))
        {
            outType = Trim(outType.substr(7));
        }
        else
        {
            break;
        }
    }
    return !outType.empty() && !outName.empty();
}

std::string ReadParentClassName(const std::string &src, size_t &i, const std::string &derivedName)
{
    const size_t n = src.size();
    if (i >= n || src[i] != ':')
        return "";
    ++i;

    std::string chosenParent;
    while (i < n && src[i] != '{' && src[i] != ';')
    {
        SkipWS(src, i);
        std::string tok = ReadIdent(src, i);
        if (tok == "public" || tok == "protected" || tok == "private" || tok == "virtual")
            continue;
        if (tok.empty())
        {
            ++i;
            continue;
        }

        // Handle template base classes generically: skip CRTP helpers like Base<Derived>.
        SkipWS(src, i);
        bool isCrtpTemplate = false;
        if (i < n && src[i] == '<')
        {
            const size_t argStart = i + 1;
            int angle = 1;
            ++i;
            while (i < n && angle > 0)
            {
                if (src[i] == '<')
                    ++angle;
                else if (src[i] == '>')
                    --angle;
                ++i;
            }
            const std::string tplArgs = Trim(src.substr(argStart, (i - 1) - argStart));
            if (tplArgs == derivedName)
                isCrtpTemplate = true;
        }

        if (!isCrtpTemplate && chosenParent.empty())
            chosenParent = tok;

        // Move past current base clause
        SkipWS(src, i);
        if (i < n && src[i] == ',')
            ++i;
    }
    return chosenParent;
}
} // namespace

bool ContentMightContainReflection(const std::string &rawSrc)
{
    return rawSrc.find("TE_CLASS") != std::string::npos || rawSrc.find("TE_STRUCT") != std::string::npos ||
           rawSrc.find("TE_ENUM") != std::string::npos;
}

bool ParseFunctionDeclaration(const std::string &src, size_t &i, ReflectedFunction &fn)
{
    SkipWS(src, i);
    const size_t n = src.size();
    size_t start = i;
    int angle = 0;
    while (i < n)
    {
        char c = src[i];
        if (c == '<')
            ++angle;
        else if (c == '>' && angle > 0)
            --angle;
        else if (c == '(' && angle == 0)
            break;
        else if ((c == ';' || c == '{' || c == '}') && angle == 0)
            return false;
        ++i;
    }
    if (i >= n || src[i] != '(')
        return false;

    std::string prefix = Trim(src.substr(start, i - start));
    if (ContainsStandaloneKeyword(prefix, "static"))
        fn.IsStatic = true;

    // Extract function identifier immediately before '('
    size_t nameEnd = prefix.size();
    while (nameEnd > 0 && std::isspace(static_cast<unsigned char>(prefix[nameEnd - 1])))
        --nameEnd;
    size_t nameStart = nameEnd;
    while (nameStart > 0 && IsIdentChar(prefix[nameStart - 1]))
        --nameStart;
    fn.Name = prefix.substr(nameStart, nameEnd - nameStart);

    // Inspect parameter list (...) to track zero-arg functions for validators (e.g. CallInEditor)
    const std::string paramArgs = Trim(ReadParenArgs(src, i));
    fn.HasParams = !paramArgs.empty() && paramArgs != "void";

    // Inspect trailing qualifiers before ';' or '{' (detect trailing const)
    const size_t qualStart = i;
    while (i < n)
    {
        if (src[i] == ';')
        {
            std::string trailing = src.substr(qualStart, i - qualStart);
            if (ContainsStandaloneKeyword(trailing, "const"))
                fn.IsConst = true;
            ++i;
            break;
        }
        if (src[i] == '{')
        {
            std::string trailing = src.substr(qualStart, i - qualStart);
            if (ContainsStandaloneKeyword(trailing, "const"))
                fn.IsConst = true;
            int bodyDepth = 1;
            ++i;
            while (i < n && bodyDepth > 0)
            {
                if (src[i] == '{')
                    ++bodyDepth;
                else if (src[i] == '}')
                    --bodyDepth;
                ++i;
            }
            break;
        }
        ++i;
    }

    return !fn.Name.empty();
}

HeaderReflectionUnit ParseHeader(const std::string &rawSrc, const std::string &headerInclude,
                                 const std::string &relativeOutputPath)
{
    HeaderReflectionUnit unit;
    unit.HeaderInclude = headerInclude;
    unit.RelativeOutputPath = relativeOutputPath;

    if (!ContentMightContainReflection(rawSrc))
        return unit;

    const std::string src = StripComments(rawSrc);
    size_t i = 0;
    const size_t n = src.size();

    while (i < n)
    {
        if (MatchKeyword(src, i, "TE_CLASS") || MatchKeyword(src, i, "TE_STRUCT"))
        {
            const bool isStruct = MatchKeyword(src, i, "TE_STRUCT");
            i += isStruct ? 9 : 8;
            const std::string classMetaArgs = ReadParenArgs(src, i);
            SkipWS(src, i);

            std::string kw = ReadIdent(src, i);
            if (kw != "class" && kw != "struct")
                continue;

            std::string name = ReadIdent(src, i);
            // Skip export macro token (e.g. TE_API / FOO_API) generically before class identifier
            SkipWS(src, i);
            if (i < n && IsIdentStart(src[i]))
            {
                std::string maybeName = ReadIdent(src, i);
                if (!maybeName.empty())
                    name = maybeName;
            }
            if (name.empty())
                continue;

            SkipWS(src, i);
            if (i < n && src[i] == ';')
            {
                ++i;
                continue;
            }

            std::string parentName = ReadParentClassName(src, i, name);

            while (i < n && src[i] != '{' && src[i] != ';')
                ++i;
            if (i >= n || src[i] != '{')
                continue;

            ++i;
            int depth = 1;
            bool isPublic = isStruct;

            ReflectedClass cls;
            cls.Name = name;
            cls.ParentName = parentName;
            cls.IsStruct = isStruct;
            if (!isStruct && !classMetaArgs.empty())
                ParseClassMetadata(classMetaArgs, cls);

            while (i < n && depth > 0)
            {
                if (depth == 1)
                {
                    if (MatchKeyword(src, i, "public"))
                    {
                        size_t j = i + 6;
                        SkipWS(src, j);
                        if (j < n && src[j] == ':')
                        {
                            isPublic = true;
                            i = j + 1;
                            continue;
                        }
                    }
                    else if (MatchKeyword(src, i, "protected") || MatchKeyword(src, i, "private"))
                    {
                        const bool isProt = MatchKeyword(src, i, "protected");
                        size_t j = i + (isProt ? 9 : 7);
                        SkipWS(src, j);
                        if (j < n && src[j] == ':')
                        {
                            isPublic = false;
                            i = j + 1;
                            continue;
                        }
                    }
                    else if (MatchKeyword(src, i, "GENERATED_BODY"))
                    {
                        i += 14;
                        if (Trim(ReadParenArgs(src, i)) == name)
                            cls.HasGeneratedBody = true;
                        continue;
                    }
                    else if (MatchKeyword(src, i, "TE_PROPERTY"))
                    {
                        const int macroLine = CountLineNumber(src, i);
                        i += 11;
                        std::string propArgs = ReadParenArgs(src, i);
                        auto topArgs = SplitTopLevelArgs(propArgs);
                        ReflectedProperty prop;
                        prop.Line = macroLine;
                        if (!isPublic)
                        {
                            unit.Diagnostics.push_back(
                                {headerInclude, macroLine,
                                 "syntax error: TE_PROPERTY cannot be declared in a private or protected section "
                                 "(True-ECS requires reflected members to be public)"});
                        }
                        ParseAndValidatePropertyArgs(topArgs, prop, headerInclude, macroLine, unit.Diagnostics);
                        std::string mType, mName;
                        bool isStatic = false, isConst = false;
                        if (ParseMemberDeclaration(src, i, mType, mName, isStatic, isConst))
                        {
                            prop.Type = mType;
                            prop.Name = mName;
                            prop.IsStatic = isStatic;
                            prop.IsConst = isConst;
                            ValidatePropertyFinal(prop, headerInclude, macroLine, unit.Diagnostics);
                            if (isPublic)
                                cls.Properties.push_back(prop);
                        }
                        continue;
                    }
                    else if (MatchKeyword(src, i, "TE_FUNCTION"))
                    {
                        const int macroLine = CountLineNumber(src, i);
                        i += 11;
                        std::string fnArgs = ReadParenArgs(src, i);
                        auto topArgs = SplitTopLevelArgs(fnArgs);
                        ReflectedFunction fn;
                        fn.Line = macroLine;
                        if (!isPublic)
                        {
                            unit.Diagnostics.push_back(
                                {headerInclude, macroLine,
                                 "syntax error: TE_FUNCTION cannot be declared in a private or protected section "
                                 "(True-ECS requires reflected members to be public)"});
                        }
                        ParseAndValidateFunctionArgs(topArgs, fn, headerInclude, macroLine, unit.Diagnostics);
                        if (ParseFunctionDeclaration(src, i, fn))
                        {
                            ValidateFunctionFinal(fn, headerInclude, macroLine, unit.Diagnostics);
                            if (isPublic)
                                cls.Functions.push_back(fn);
                        }
                        continue;
                    }
                }

                if (src[i] == '{')
                    ++depth;
                else if (src[i] == '}')
                    --depth;
                ++i;
            }

            if (cls.HasGeneratedBody || (!cls.Properties.empty() && isStruct) || !cls.Functions.empty())
            {
                unit.Classes.push_back(cls);
            }
            continue;
        }
        else if (MatchKeyword(src, i, "TE_ENUM"))
        {
            i += 7;
            std::string args = ReadParenArgs(src, i);
            const bool isBitmask = (args.find("Bitmask") != std::string::npos);
            SkipWS(src, i);
            if (ReadIdent(src, i) != "enum")
                continue;
            SkipWS(src, i);
            std::string name = ReadIdent(src, i);
            if (name == "class" || name == "struct")
                name = ReadIdent(src, i);
            if (name.empty())
                continue;
            while (i < n && src[i] != '{' && src[i] != ';')
                ++i;
            if (i >= n || src[i] != '{')
                continue;
            ++i;
            ReflectedEnum en;
            en.Name = name;
            en.IsBitmask = isBitmask;
            int depth = 1;
            std::string body;
            while (i < n && depth > 0)
            {
                if (src[i] == '{')
                    ++depth;
                else if (src[i] == '}')
                {
                    --depth;
                    if (depth == 0)
                    {
                        ++i;
                        break;
                    }
                }
                body.push_back(src[i]);
                ++i;
            }
            for (const auto &rawEntry : SplitTopLevelArgs(body))
            {
                std::string e = Trim(rawEntry);
                size_t eq = e.find('=');
                if (eq != std::string::npos)
                    e = Trim(e.substr(0, eq));
                if (!e.empty() && IsIdentStart(e[0]))
                    en.Values.push_back({e});
            }
            if (!en.Values.empty())
                unit.Enums.push_back(en);
            continue;
        }
        ++i;
    }

    return unit;
}
} // namespace TEHT
