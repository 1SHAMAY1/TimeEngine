// ==============================================================================
// TEHT - Lean TimeEngine Header Tool
// Ultra-fast incremental reflection scanner emitting per-module .gen.cpp files.
// Zero .NET / Clang / .generated.h bloat.
// ==============================================================================

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

namespace
{
struct CacheEntry
{
    uint64_t MTimeTicks = 0;
    uint64_t FileSize = 0;
    uint64_t ContentHash = 0;
    bool HasReflection = false;
};

struct ReflectedProperty
{
    std::string Name;
    std::string Type;
    std::string DisplayName;
    std::string Category;
    bool Replicated = false;
    bool ReadOnly = false;
    bool IsPublic = false;
};

struct ReflectedEnumValue
{
    std::string Name;
};

struct ReflectedClass
{
    std::string Name;
    std::string ParentName;
    std::string HeaderInclude;
    bool HasGeneratedBody = false;
    bool IsStruct = false;
    std::vector<ReflectedProperty> Properties;
};

struct ReflectedEnum
{
    std::string Name;
    std::string HeaderInclude;
    bool IsBitmask = false;
    std::vector<ReflectedEnumValue> Values;
};

uint64_t Fnv1a64(const std::string &data)
{
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : data)
    {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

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

bool IsIdentStart(char c)
{
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

bool IsIdentChar(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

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

void ParsePropertyMetadata(const std::string &metaArgs, ReflectedProperty &prop)
{
    auto parts = SplitTopLevelArgs(metaArgs);
    for (const auto &raw : parts)
    {
        std::string p = Trim(raw);
        if (p == "Replicated")
            prop.Replicated = true;
        else if (p == "ReadOnly")
            prop.ReadOnly = true;
        else if (p.rfind("DisplayName", 0) == 0)
        {
            size_t eq = p.find('=');
            if (eq != std::string::npos)
                prop.DisplayName = Unquote(p.substr(eq + 1));
        }
        else if (p.rfind("Category", 0) == 0)
        {
            size_t eq = p.find('=');
            if (eq != std::string::npos)
                prop.Category = Unquote(p.substr(eq + 1));
        }
    }
}

bool ParseMemberDeclaration(const std::string &s, size_t &i, std::string &outType, std::string &outName)
{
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

    // Strip initializer (= ... or { ... })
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

    // Strip trailing array or qualifiers if any
    if (decl.empty())
        return false;

    // Extract identifier from right end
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
    // Strip leading static/mutable/const/constexpr if present
    while (true)
    {
        if (outType.rfind("mutable ", 0) == 0)
            outType = Trim(outType.substr(8));
        else if (outType.rfind("const ", 0) == 0)
            outType = Trim(outType.substr(6));
        else
            break;
    }
    return !outType.empty() && !outName.empty();
}

void ParseHeaderContent(const std::string &rawSrc, const std::string &headerInclude,
                        std::vector<ReflectedClass> &outClasses, std::vector<ReflectedEnum> &outEnums)
{
    // Fast pre-check before stripping comments
    if (rawSrc.find("TE_CLASS") == std::string::npos && rawSrc.find("TE_STRUCT") == std::string::npos &&
        rawSrc.find("TE_ENUM") == std::string::npos)
        return;

    const std::string src = StripComments(rawSrc);
    size_t i = 0;
    const size_t n = src.size();

    while (i < n)
    {
        if (MatchKeyword(src, i, "TE_CLASS") || MatchKeyword(src, i, "TE_STRUCT"))
        {
            const bool isStruct = MatchKeyword(src, i, "TE_STRUCT");
            i += isStruct ? 9 : 8;
            (void)ReadParenArgs(src, i);
            SkipWS(src, i);

            std::string kw = ReadIdent(src, i);
            if (kw != "class" && kw != "struct")
                continue;

            std::string name = ReadIdent(src, i);
            if (name == "TE_API")
                name = ReadIdent(src, i);
            if (name.empty())
                continue;

            SkipWS(src, i);
            // Skip forward declarations like "class Foo;"
            if (i < n && src[i] == ';')
            {
                ++i;
                continue;
            }

            std::string parentName;
            if (i < n && src[i] == ':')
            {
                ++i;
                while (i < n && src[i] != '{' && src[i] != ';')
                {
                    std::string tok = ReadIdent(src, i);
                    if (tok == "public" || tok == "protected" || tok == "private" || tok == "virtual")
                        continue;
                    if (!tok.empty() && parentName.empty())
                    {
                        parentName = tok;
                        // Skip template arguments on parent if any (e.g. TEEnableSharedFromThis<UIWidget>)
                        SkipWS(src, i);
                        if (i < n && src[i] == '<')
                        {
                            int a = 1;
                            ++i;
                            while (i < n && a > 0)
                            {
                                if (src[i] == '<')
                                    ++a;
                                else if (src[i] == '>')
                                    --a;
                                ++i;
                            }
                            // Only treat real widget/object base classes as parent, not CRTP helpers
                            if (parentName == "TEEnableSharedFromThis")
                                parentName.clear();
                        }
                        break;
                    }
                    ++i;
                }
            }

            while (i < n && src[i] != '{' && src[i] != ';')
                ++i;
            if (i >= n || src[i] != '{')
                continue;

            ++i; // enter class body
            int depth = 1;
            bool isPublic = isStruct;

            ReflectedClass cls;
            cls.Name = name;
            cls.ParentName = parentName;
            cls.HeaderInclude = headerInclude;
            cls.IsStruct = isStruct;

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
                        bool isProt = MatchKeyword(src, i, "protected");
                        size_t j = i + (isProt ? 9 : 7);
                        SkipWS(src, j);
                        if (j < n && src[j] == ':')
                        {
                            isPublic = false;
                            i = j + 1;
                            continue;
                        }
                    }
                    else if (MatchKeyword(src, i, "GENERATED_BODY") || MatchKeyword(src, i, "GENERATED_STRUCT_BODY"))
                    {
                        bool isSB = MatchKeyword(src, i, "GENERATED_STRUCT_BODY");
                        i += isSB ? 21 : 14;
                        std::string gbArg = Trim(ReadParenArgs(src, i));
                        if (gbArg == name)
                            cls.HasGeneratedBody = true;
                        continue;
                    }
                    else if (MatchKeyword(src, i, "TE_PROPERTY"))
                    {
                        i += 11;
                        std::string propArgs = ReadParenArgs(src, i);
                        auto topArgs = SplitTopLevelArgs(propArgs);
                        ReflectedProperty prop;
                        prop.IsPublic = isPublic;
                        if (topArgs.size() >= 4)
                        {
                            // Declaration macro form: TE_PROPERTY(Type, Var, "DisplayName", Default[, ...])
                            prop.Type = topArgs[0];
                            prop.Name = topArgs[1];
                            prop.DisplayName = Unquote(topArgs[2]);
                            if (!prop.Type.empty() && !prop.Name.empty())
                                cls.Properties.push_back(prop);
                        }
                        else
                        {
                            ParsePropertyMetadata(propArgs, prop);
                            std::string mType, mName;
                            if (ParseMemberDeclaration(src, i, mType, mName))
                            {
                                prop.Type = mType;
                                prop.Name = mName;
                                cls.Properties.push_back(prop);
                            }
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

            if (cls.HasGeneratedBody || (!cls.Properties.empty() && isStruct))
            {
                // Only emit classes where every reflected property is accessible
                bool allAccessible = cls.HasGeneratedBody;
                if (!allAccessible)
                {
                    allAccessible = true;
                    for (const auto &p : cls.Properties)
                    {
                        if (!p.IsPublic)
                        {
                            allAccessible = false;
                            break;
                        }
                    }
                }
                if (allAccessible)
                    outClasses.push_back(cls);
            }
            continue;
        }
        else if (MatchKeyword(src, i, "TE_ENUM"))
        {
            i += 7;
            std::string args = ReadParenArgs(src, i);
            bool isBitmask = (args.find("Bitmask") != std::string::npos);
            SkipWS(src, i);
            std::string kw = ReadIdent(src, i);
            if (kw != "enum")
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
            en.HeaderInclude = headerInclude;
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
            auto entries = SplitTopLevelArgs(body);
            for (const auto &rawEntry : entries)
            {
                std::string e = Trim(rawEntry);
                size_t eq = e.find('=');
                if (eq != std::string::npos)
                    e = Trim(e.substr(0, eq));
                if (!e.empty() && IsIdentStart(e[0]))
                    en.Values.push_back({e});
            }
            if (!en.Values.empty())
                outEnums.push_back(en);
            continue;
        }
        ++i;
    }
}

bool LoadCache(const fs::path &cachePath, std::unordered_map<std::string, CacheEntry> &cache)
{
    std::ifstream in(cachePath);
    if (!in.is_open())
        return false;
    std::string line;
    if (!std::getline(in, line) || line != "TEHT_CACHE_V1")
        return false;
    while (std::getline(in, line))
    {
        if (line.rfind("FILE\t", 0) != 0)
            continue;
        std::istringstream iss(line);
        std::string tag, mtimeStr, sizeStr, hashStr, hasReflStr, relPath;
        if (std::getline(iss, tag, '\t') && std::getline(iss, mtimeStr, '\t') && std::getline(iss, sizeStr, '\t') &&
            std::getline(iss, hashStr, '\t') && std::getline(iss, hasReflStr, '\t') && std::getline(iss, relPath))
        {
            CacheEntry entry;
            entry.MTimeTicks = std::stoull(mtimeStr);
            entry.FileSize = std::stoull(sizeStr);
            entry.ContentHash = std::stoull(hashStr);
            entry.HasReflection = (hasReflStr == "1");
            cache[relPath] = entry;
        }
    }
    return true;
}

void SaveCache(const fs::path &cachePath, const std::unordered_map<std::string, CacheEntry> &cache)
{
    fs::create_directories(cachePath.parent_path());
    std::ofstream out(cachePath, std::ios::trunc);
    if (!out.is_open())
        return;
    out << "TEHT_CACHE_V1\n";
    for (const auto &[path, entry] : cache)
    {
        out << "FILE\t" << entry.MTimeTicks << '\t' << entry.FileSize << '\t' << entry.ContentHash << '\t'
            << (entry.HasReflection ? '1' : '0') << '\t' << path << '\n';
    }
}

std::string ReadWholeFile(const fs::path &p)
{
    std::ifstream in(p, std::ios::binary);
    if (!in.is_open())
        return "";
    std::ostringstream oss;
    oss << in.rdbuf();
    return oss.str();
}

std::string NormalizeSlashes(const std::string &s)
{
    std::string out = s;
    std::replace(out.begin(), out.end(), '\\', '/');
    return out;
}

std::string GenerateCpp(const std::vector<ReflectedClass> &classes, const std::vector<ReflectedEnum> &enums)
{
    std::ostringstream out;
    out << "// Auto-generated by TEHT (TimeEngine Header Tool). Do not edit manually.\n";
    out << "#include \"PreRequisites.h\"\n";
    out << "#include \"Reflection/TEReflection.hpp\"\n\n";

    std::unordered_set<std::string> included;
    for (const auto &c : classes)
    {
        if (included.insert(c.HeaderInclude).second)
            out << "#include \"" << c.HeaderInclude << "\"\n";
    }
    for (const auto &e : enums)
    {
        if (included.insert(e.HeaderInclude).second)
            out << "#include \"" << e.HeaderInclude << "\"\n";
    }
    out << "\n";

    // Emit reflector structs matching friend struct TEHT_<Name>_Reflector inside GENERATED_BODY(<Name>)
    for (const auto &c : classes)
    {
        if (c.IsStruct)
        {
            out << "struct TEHT_" << c.Name << "_Reflector\n{\n";
            out << "    TEHT_" << c.Name << "_Reflector()\n    {\n";
            out << "        TEStruct st(\"" << c.Name << "\", \"" << c.ParentName << "\", sizeof(" << c.Name
                << "), TETypeSource::Native);\n";
            for (const auto &p : c.Properties)
            {
                out << "        {\n";
                out << "            TEProperty prop(\"" << p.Name << "\", \"" << p.Type << "\", offsetof(" << c.Name
                    << ", " << p.Name << "), sizeof(" << p.Type << "),\n";
                out << "                            [](const void *inst) -> TEString {\n";
                out << "                                return TEPropertyStringCodec<" << p.Type
                    << ">::ToString(reinterpret_cast<const " << c.Name << " *>(inst)->" << p.Name << ");\n";
                out << "                            },\n";
                out << "                            [](void *inst, const TEString &str) -> bool {\n";
                out << "                                return TEPropertyStringCodec<" << p.Type
                    << ">::FromString(reinterpret_cast<" << c.Name << " *>(inst)->" << p.Name << ", str);\n";
                out << "                            });\n";
                if (!p.DisplayName.empty())
                    out << "            prop.SetDisplayName(\"" << p.DisplayName << "\");\n";
                if (!p.Category.empty())
                    out << "            prop.SetCategory(\"" << p.Category << "\");\n";
                out << "            prop.SetTypeId(TEReflectionRegistry::Get().InternTypeId(\"" << p.Type << "\"));\n";
                out << "            st.AddProperty(prop);\n";
                out << "        }\n";
            }
            out << "        TEReflectionRegistry::Get().RegisterStruct(st);\n";
            out << "    }\n};\n";
            out << "static TEHT_" << c.Name << "_Reflector s_TEHT_" << c.Name << "_Instance;\n\n";
        }
        else
        {
            out << "struct TEHT_" << c.Name << "_Reflector\n{\n";
            out << "    TEHT_" << c.Name << "_Reflector()\n    {\n";
            out << "        TEClass cls(\"" << c.Name << "\", \"" << c.ParentName << "\", sizeof(" << c.Name
                << "), nullptr);\n";
            for (const auto &p : c.Properties)
            {
                out << "        {\n";
                out << "            TEProperty prop(\"" << p.Name << "\", \"" << p.Type << "\", offsetof(" << c.Name
                    << ", " << p.Name << "), sizeof(" << p.Type << "),\n";
                out << "                            [](const void *inst) -> TEString {\n";
                out << "                                return TEPropertyStringCodec<" << p.Type
                    << ">::ToString(reinterpret_cast<const " << c.Name << " *>(inst)->" << p.Name << ");\n";
                out << "                            },\n";
                out << "                            [](void *inst, const TEString &str) -> bool {\n";
                out << "                                return TEPropertyStringCodec<" << p.Type
                    << ">::FromString(reinterpret_cast<" << c.Name << " *>(inst)->" << p.Name << ", str);\n";
                out << "                            });\n";
                if (!p.DisplayName.empty())
                    out << "            prop.SetDisplayName(\"" << p.DisplayName << "\");\n";
                if (!p.Category.empty())
                    out << "            prop.SetCategory(\"" << p.Category << "\");\n";
                out << "            prop.SetTypeId(TEReflectionRegistry::Get().InternTypeId(\"" << p.Type << "\"));\n";
                out << "            cls.AddProperty(prop);\n";
                out << "        }\n";
            }
            out << "        TEReflectionRegistry::Get().RegisterType(cls);\n";
            out << "    }\n};\n";
            out << "static TEHT_" << c.Name << "_Reflector s_TEHT_" << c.Name << "_Instance;\n\n";
        }
    }

    for (const auto &e : enums)
    {
        out << "struct TEHT_" << e.Name << "_EnumReflector\n{\n";
        out << "    TEHT_" << e.Name << "_EnumReflector()\n    {\n";
        out << "        TEReflectedEnum en(\"" << e.Name << "\", TETypeSource::Native);\n";
        if (e.IsBitmask)
            out << "        en.IsBitmask = true;\n";
        for (const auto &v : e.Values)
        {
            out << "        en.AddEntry(\"" << v.Name << "\", static_cast<int64_t>(" << e.Name << "::" << v.Name
                << "), \"" << v.Name << "\");\n";
        }
        out << "        TEReflectionRegistry::Get().RegisterEnum(en);\n";
        out << "    }\n};\n";
        out << "static TEHT_" << e.Name << "_EnumReflector s_TEHT_" << e.Name << "_Instance;\n\n";
    }

    return out.str();
}
} // namespace

int main(int argc, char **argv)
{
    fs::path root = fs::current_path();
    std::vector<fs::path> scanDirs;
    fs::path outPath;
    fs::path cachePath;
    bool quiet = false;

    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--root" && i + 1 < argc)
            root = fs::path(argv[++i]);
        else if (arg == "--scan" && i + 1 < argc)
            scanDirs.push_back(fs::path(argv[++i]));
        else if (arg == "--out" && i + 1 < argc)
            outPath = fs::path(argv[++i]);
        else if (arg == "--cache" && i + 1 < argc)
            cachePath = fs::path(argv[++i]);
        else if (arg == "--quiet")
            quiet = true;
    }

    if (scanDirs.empty())
    {
        scanDirs.push_back(root / "Engine" / "Source" / "Runtime");
        scanDirs.push_back(root / "Engine" / "Source" / "Framework");
    }
    if (outPath.empty())
        outPath = root / "Artifacts" / "Generated" / "Reflection" / "Engine.gen.cpp";
    if (cachePath.empty())
        cachePath = root / "Artifacts" / "Intermediate" / "TEHT" / ".teht_cache";

    std::unordered_map<std::string, CacheEntry> prevCache;
    LoadCache(cachePath, prevCache);
    std::unordered_map<std::string, CacheEntry> newCache;

    std::vector<fs::path> headers;
    std::error_code ec;
    for (const auto &dir : scanDirs)
    {
        if (!fs::exists(dir, ec))
            continue;
        for (const auto &entry : fs::recursive_directory_iterator(dir, ec))
        {
            if (!entry.is_regular_file(ec))
                continue;
            const auto ext = entry.path().extension().string();
            if (ext == ".hpp" || ext == ".h")
                headers.push_back(entry.path());
        }
    }
    std::sort(headers.begin(), headers.end());

    const fs::path engineSourceRoot = root / "Engine" / "Source";
    bool reflectionInputChanged = !fs::exists(outPath, ec);
    bool cacheChanged = false;

    for (const auto &hp : headers)
    {
        std::string rel = NormalizeSlashes(fs::relative(hp, engineSourceRoot, ec).string());
        if (ec)
            rel = NormalizeSlashes(hp.string());

        const auto ftime = fs::last_write_time(hp, ec);
        const uint64_t mtimeTicks = static_cast<uint64_t>(ftime.time_since_epoch().count());
        const uint64_t fsize = static_cast<uint64_t>(fs::file_size(hp, ec));

        auto it = prevCache.find(rel);
        if (it != prevCache.end() && it->second.MTimeTicks == mtimeTicks && it->second.FileSize == fsize)
        {
            newCache[rel] = it->second;
            continue;
        }

        const std::string content = ReadWholeFile(hp);
        const uint64_t hash = Fnv1a64(content);
        bool hasRefl = (content.find("TE_CLASS") != std::string::npos ||
                        content.find("TE_STRUCT") != std::string::npos ||
                        content.find("TE_ENUM") != std::string::npos);

        newCache[rel] = {mtimeTicks, fsize, hash, hasRefl};
        cacheChanged = true;

        if (it == prevCache.end() || it->second.ContentHash != hash || it->second.HasReflection != hasRefl)
        {
            if (hasRefl || (it != prevCache.end() && it->second.HasReflection))
                reflectionInputChanged = true;
        }
    }

    if (prevCache.size() != newCache.size())
    {
        for (const auto &[k, v] : prevCache)
        {
            if (newCache.find(k) == newCache.end() && v.HasReflection)
                reflectionInputChanged = true;
        }
        cacheChanged = true;
    }

    if (!reflectionInputChanged)
    {
        if (cacheChanged)
            SaveCache(cachePath, newCache);
        if (!quiet)
            std::cout << "[TEHT] Up to date (" << headers.size() << " headers checked).\n";
        return 0;
    }

    std::vector<ReflectedClass> classes;
    std::vector<ReflectedEnum> enums;

    for (const auto &hp : headers)
    {
        std::string rel = NormalizeSlashes(fs::relative(hp, engineSourceRoot, ec).string());
        if (ec)
            rel = NormalizeSlashes(hp.string());

        auto it = newCache.find(rel);
        if (it == newCache.end() || !it->second.HasReflection)
            continue;

        const std::string content = ReadWholeFile(hp);
        ParseHeaderContent(content, rel, classes, enums);
    }

    const std::string generated = GenerateCpp(classes, enums);
    const std::string existing = fs::exists(outPath, ec) ? ReadWholeFile(outPath) : "";
    if (generated != existing)
    {
        fs::create_directories(outPath.parent_path());
        std::ofstream out(outPath, std::ios::trunc | std::ios::binary);
        out << generated;
    }

    SaveCache(cachePath, newCache);
    if (!quiet)
    {
        std::cout << "[TEHT] Generated " << outPath.filename().string() << ": " << classes.size() << " classes/structs, "
                  << enums.size() << " enums (" << headers.size() << " headers scanned).\n";
    }
    return 0;
}
