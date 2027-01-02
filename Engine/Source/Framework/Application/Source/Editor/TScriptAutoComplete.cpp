#include "PreRequisites.h"
#include "TScriptAutoComplete.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "TScriptSyntaxHighlighter.hpp"
#include "Reflection/TEReflection.hpp"
#include "ComponentRegistry.hpp"
#include "EngineTypes/TEMap.hpp"

static TEMap<TEString, TScriptAutoComplete::CompletionSourceFn> &GetExternalCompletionSources()
{
    static TEMap<TEString, TScriptAutoComplete::CompletionSourceFn> s_Sources;
    return s_Sources;
}

void TScriptAutoComplete::RegisterCompletionSourceFn(const TEString &sourceId, CompletionSourceFn fn)
{
    if (sourceId.IsEmpty() || !fn)
        return;
    GetExternalCompletionSources()[sourceId] = TEMove(fn);
}

void TScriptAutoComplete::UnregisterCompletionSourceFn(const TEString &sourceId)
{
    GetExternalCompletionSources().Remove(sourceId);
}

const TEArray<TScriptCompletionItem> &TScriptAutoComplete::GetAllBuiltins()
{
    static TEArray<TScriptCompletionItem> builtins = {
        // Globals & Namespaces
        {"Scene", "Scene", "Engine scene management global", TScriptCompletionKind::Global},
        {"Math", "Math", "Standard math utility functions", TScriptCompletionKind::Global},
        {"transform", "transform", "Current entity transform component", TScriptCompletionKind::Global},
        {"Input", "Input", "Input manager subsystem", TScriptCompletionKind::Global},
        {"Audio", "Audio", "Audio playback subsystem", TScriptCompletionKind::Global},
        // Engine Logging Macros / Helpers
        {"TE_CORE_INFO", "TE_CORE_INFO(\"${1:Message}\")", "Log info message to engine console",
         TScriptCompletionKind::Function},
        {"TE_CORE_WARN", "TE_CORE_WARN(\"${1:Warning}\")", "Log warning message to engine console",
         TScriptCompletionKind::Function},
        {"TE_CORE_ERROR", "TE_CORE_ERROR(\"${1:Error}\")", "Log error message to engine console",
         TScriptCompletionKind::Function},
        {"Log", "Log(\"${1:Message}\");", "Print message to output log", TScriptCompletionKind::Function},
        {"Print", "Print(\"${1:Message}\");", "Print message to console", TScriptCompletionKind::Function},
        {"Assert", "Assert(${1:condition});", "Assert condition at runtime", TScriptCompletionKind::Function},

        // Scene Methods
        {"Scene.FindEntityByTag", "Scene.FindEntityByTag(\"${1:Tag}\")", "Find entity by tag name -> Entity",
         TScriptCompletionKind::Function},
        {"Scene.CreateEntity", "Scene.CreateEntity(\"${1:Name}\")", "Create new entity -> Entity",
         TScriptCompletionKind::Function},
        {"Scene.DestroyEntity", "Scene.DestroyEntity(${1:entity})", "Destroy target entity",
         TScriptCompletionKind::Function},

        // Math Methods
        {"Math.Clamp", "Math.Clamp(${1:value}, ${2:min}, ${3:max})", "Clamp value between min and max",
         TScriptCompletionKind::Function},
        {"Math.Lerp", "Math.Lerp(${1:a}, ${2:b}, ${3:t})", "Linear interpolation between a and b",
         TScriptCompletionKind::Function},
        {"Math.Sin", "Math.Sin(${1:rad})", "Sine of angle in radians", TScriptCompletionKind::Function},
        {"Math.Cos", "Math.Cos(${1:rad})", "Cosine of angle in radians", TScriptCompletionKind::Function},
        {"Math.Abs", "Math.Abs(${1:val})", "Absolute value", TScriptCompletionKind::Function},
        {"Math.Min", "Math.Min(${1:a}, ${2:b})", "Minimum of two values", TScriptCompletionKind::Function},
        {"Math.Max", "Math.Max(${1:a}, ${2:b})", "Maximum of two values", TScriptCompletionKind::Function},

        // Transform properties
        {"transform.position", "transform.position", "Entity position (x, y)", TScriptCompletionKind::Property},
        {"transform.position.x", "transform.position.x", "Entity X position", TScriptCompletionKind::Property},
        {"transform.position.y", "transform.position.y", "Entity Y position", TScriptCompletionKind::Property},
        {"transform.rotation", "transform.rotation", "Entity rotation angle", TScriptCompletionKind::Property},
        {"transform.scale", "transform.scale", "Entity scale (x, y)", TScriptCompletionKind::Property},

        // Engine Lifecycle Hooks (TScriptParser native)
        {"on_ready", "on_ready() {\n    ${1}\n}", "Called when entity is ready", TScriptCompletionKind::Hook},
        {"on_update", "on_update(float dt) {\n    ${1}\n}", "Called every frame with delta time",
         TScriptCompletionKind::Hook},
        {"on_collision", "on_collision(uint64 otherId) {\n    ${1}\n}", "Called on physics collision",
         TScriptCompletionKind::Hook},
        {"on_input", "on_input(string action) {\n    ${1}\n}", "Called on mapped input action",
         TScriptCompletionKind::Hook},
        {"on_timer", "on_timer() {\n    ${1}\n}", "Called when script timer fires", TScriptCompletionKind::Hook},
        {"on_destroy", "on_destroy() {\n    ${1}\n}", "Called when entity is destroyed", TScriptCompletionKind::Hook},

        // Input Helpers
        {"Input.IsKeyPressed", "Input.IsKeyPressed(Key::${1:Space})", "Check if key is currently down -> bool",
         TScriptCompletionKind::Function},
        {"Input.IsMouseButtonPressed", "Input.IsMouseButtonPressed(Mouse::${1:ButtonLeft})",
         "Check if mouse button is held -> bool", TScriptCompletionKind::Function},
        {"Input.GetMousePosition", "Input.GetMousePosition()", "Get mouse coordinates -> vec2",
         TScriptCompletionKind::Function},

        // Common Snippets
        {"for", "for (int ${1:i} = 0; ${1:i} < ${2:count}; ++${1:i})\n{\n    ${3}\n}", "Standard for loop",
         TScriptCompletionKind::Snippet},
        {"if", "if (${1:condition})\n{\n    ${2}\n}", "If condition statement", TScriptCompletionKind::Snippet},
        {"ifelse", "if (${1:condition})\n{\n    ${2}\n}\nelse\n{\n    ${3}\n}", "If-else branch",
         TScriptCompletionKind::Snippet},
        {"switch", "switch (${1:value})\n{\n    case ${2:1}:\n        ${3}\n    default:\n        ${4}\n}",
         "Switch-case branch statement", TScriptCompletionKind::Snippet},
        {"parallel", "parallel\n{\n    branch {\n        ${1}\n    }\n    branch {\n        ${2}\n    }\n}",
         "Execute independent task branches concurrently", TScriptCompletionKind::Snippet},
        {"break", "break;", "Exit current loop or switch case", TScriptCompletionKind::Keyword},
        {"while", "while (${1:condition})\n{\n    ${2}\n}", "While loop", TScriptCompletionKind::Snippet},

        // Language Keywords & Property Macro
        {"var", "var ${1:name} = ${2:value}", "Variable declaration", TScriptCompletionKind::Keyword},
        {"const", "const ", "Constant qualifier", TScriptCompletionKind::Keyword},
        {"return", "return ${1};", "Return statement", TScriptCompletionKind::Keyword},
        {"public:", "public:\n    ", "Public class member access section", TScriptCompletionKind::Keyword},
        {"TE_PROPERTY", "TE_PROPERTY(${1:DisplayName = \"Name\"})", "Expose property to inspector",
         TScriptCompletionKind::Snippet},

        // Types
        {"void", "void", "No return value type", TScriptCompletionKind::Type},
        {"float", "float", "32-bit floating point type", TScriptCompletionKind::Type},
        {"double", "double", "64-bit floating point type", TScriptCompletionKind::Type},
        {"int", "int", "32-bit integer type", TScriptCompletionKind::Type},
        {"uint64", "uint64", "64-bit unsigned integer / Entity ID", TScriptCompletionKind::Type},
        {"string", "string", "String literal type", TScriptCompletionKind::Type},
        {"bool", "bool", "Boolean type (true / false)", TScriptCompletionKind::Type},
        {"vec2", "vec2", "2D vector type (x, y)", TScriptCompletionKind::Type}};
    return builtins;
}

static bool StartsWithIgnoreCase(const TEString &str, const TEString &prefix)
{
    if (prefix.IsEmpty())
        return true;
    if (prefix.Length() > str.Length())
        return false;
    for (size_t i = 0; i < prefix.Length(); i++)
    {
        char c1 = str.c_str()[i];
        char c2 = prefix.c_str()[i];
        if (c1 >= 'A' && c1 <= 'Z')
            c1 += 32;
        if (c2 >= 'A' && c2 <= 'Z')
            c2 += 32;
        if (c1 != c2)
            return false;
    }
    return true;
}

TEArray<TScriptCompletionItem> TScriptAutoComplete::GetCompletions(const TEString &contextWord,
                                                                   const TEString &linePrefix,
                                                                   const TEString &scriptSource)
{
    TEArray<TScriptCompletionItem> results;
    const auto &all = GetAllBuiltins();

    // Check if linePrefix ends with "Scene." or "Math." or "transform."
    bool isSceneDot = (linePrefix.Find("Scene.") != TEString::npos || linePrefix.Find("Scene") != TEString::npos);
    bool isMathDot = (linePrefix.Find("Math.") != TEString::npos || linePrefix.Find("Math") != TEString::npos);
    bool isTransformDot =
        (linePrefix.Find("transform.") != TEString::npos || linePrefix.Find("transform") != TEString::npos);

    TESet<TEString> addedLabels;

    // Extract local functions, parameters & variables from the active script
    if (!scriptSource.IsEmpty())
    {
        auto IsTypeToken = [](const TScriptToken &t) -> bool
        {
            return t.type == TScriptTokenType::Var || t.type == TScriptTokenType::FloatKw ||
                   t.type == TScriptTokenType::IntKw || t.type == TScriptTokenType::StringKw ||
                   t.type == TScriptTokenType::BoolKw || t.type == TScriptTokenType::Vec2Kw || t.lexeme == "void" ||
                   t.lexeme == "uint64" || t.lexeme == "double";
        };

        TScriptLexer lexer(scriptSource);
        TEArray<TScriptToken> tokens = lexer.Tokenize();
        for (size_t i = 0; i < tokens.size(); ++i)
        {
            const auto &tok = tokens[i];
            bool isTypeTok = IsTypeToken(tok);

            // Pattern 1: Identifier followed by '(' and matching ')' then '{' (multi-line safe)
            if (tok.type == TScriptTokenType::Identifier && i + 1 < tokens.size() &&
                tokens[i + 1].type == TScriptTokenType::LParen)
            {
                int parenDepth = 1;
                size_t j = i + 2;
                while (j < tokens.size() && parenDepth > 0)
                {
                    if (tokens[j].type == TScriptTokenType::LParen)
                        parenDepth++;
                    else if (tokens[j].type == TScriptTokenType::RParen)
                        parenDepth--;
                    j++;
                }

                // Skip newlines between ')' and '{'
                size_t k = j;
                while (k < tokens.size() && tokens[k].type == TScriptTokenType::Newline)
                    k++;

                bool hasBody = (parenDepth == 0 && k < tokens.size() && tokens[k].type == TScriptTokenType::LBrace);
                if (hasBody)
                {
                    if (!addedLabels.Contains(tok.lexeme) &&
                        (contextWord.IsEmpty() || StartsWithIgnoreCase(tok.lexeme, contextWord)))
                    {
                        addedLabels.Add(tok.lexeme);
                        results.Add({tok.lexeme, tok.lexeme + "()", "Local function in script",
                                     TScriptCompletionKind::Function});
                    }

                    // Extract parameters inside (...)
                    for (size_t p = i + 2; p + 1 < j; ++p)
                    {
                        if (IsTypeToken(tokens[p]) && tokens[p + 1].type == TScriptTokenType::Identifier)
                        {
                            const TEString &paramName = tokens[p + 1].lexeme;
                            if (!addedLabels.Contains(paramName) &&
                                (contextWord.IsEmpty() || StartsWithIgnoreCase(paramName, contextWord)))
                            {
                                addedLabels.Add(paramName);
                                results.Add({paramName, paramName, "Parameter (" + tokens[p].lexeme + ")",
                                             TScriptCompletionKind::Property});
                            }
                        }
                    }
                }
            }
            // Pattern 2: Variable declaration (<type> name)
            else if (isTypeTok && i + 1 < tokens.size() && tokens[i + 1].type == TScriptTokenType::Identifier)
            {
                bool isFn = (i + 2 < tokens.size() && tokens[i + 2].type == TScriptTokenType::LParen);
                const TEString &varName = tokens[i + 1].lexeme;
                if (!isFn && !addedLabels.Contains(varName))
                {
                    if (contextWord.IsEmpty() || StartsWithIgnoreCase(varName, contextWord))
                    {
                        addedLabels.Add(varName);
                        results.Add({varName, varName, "Script variable (" + tok.lexeme + ")",
                                     TScriptCompletionKind::Property});
                    }
                }
            }
        }
    }

    // Wire TEReflectionRegistry functions (including dotted namespaces e.g. Camera2D.*, TimeGUI.*)
    TESet<TEString> reflectedNamespaces;
    TEReflectionRegistry::Get().GetAllFunctionIds().ForEach(
        [&](const TEString &fnName, const TEFuncId &)
        {
            const TEFunctionDesc *fnDesc = TEReflectionRegistry::Get().FindFunction(fnName);
            if (!fnDesc)
                return;

            int dotIdx = fnName.Find(".");
            if (dotIdx > 0)
            {
                TEString ns = fnName.Left((size_t)dotIdx);
                if (!reflectedNamespaces.Contains(ns) && !addedLabels.Contains(ns))
                {
                    reflectedNamespaces.Add(ns);
                    if (contextWord.IsEmpty() || StartsWithIgnoreCase(ns, contextWord))
                    {
                        addedLabels.Add(ns);
                        results.Add({ns, ns, "Engine API Namespace", TScriptCompletionKind::Global});
                    }
                }
            }

            if (!addedLabels.Contains(fnName))
            {
                bool matchesNamespaceDot =
                    (dotIdx > 0 && linePrefix.Find(fnName.Left((size_t)dotIdx + 1)) != TEString::npos);
                if (contextWord.IsEmpty() || StartsWithIgnoreCase(fnName, contextWord) ||
                    (dotIdx > 0 && StartsWithIgnoreCase(fnName.Mid((size_t)dotIdx + 1), contextWord)) ||
                    matchesNamespaceDot)
                {
                    addedLabels.Add(fnName);
                    results.Add(
                        {fnName, fnName + "(${1})", "Reflected Engine Function", TScriptCompletionKind::Function});
                }
            }
        });

    // Wire ComponentRegistry components and properties
    ComponentRegistry::Get().GetComponents().ForEach(
        [&](const TEString &compName, const ComponentMetadata &meta)
        {
            if (!addedLabels.Contains(compName) &&
                (contextWord.IsEmpty() || StartsWithIgnoreCase(compName, contextWord)))
            {
                addedLabels.Add(compName);
                TEString detail = meta.DisplayName.IsEmpty() ? "Engine Component" : "Component: " + meta.DisplayName;
                results.Add({compName, compName, detail, TScriptCompletionKind::Type});
            }

            bool compDot = (linePrefix.Find(compName + ".") != TEString::npos ||
                            StartsWithIgnoreCase(contextWord, compName + "."));
            if (compDot)
            {
                for (const auto &prop : meta.Properties)
                {
                    TEString fullProp = compName + "." + prop.Name;
                    if (!addedLabels.Contains(fullProp) &&
                        (contextWord.IsEmpty() || StartsWithIgnoreCase(fullProp, contextWord) ||
                         StartsWithIgnoreCase(prop.Name, contextWord)))
                    {
                        addedLabels.Add(fullProp);
                        results.Add(
                            {fullProp, fullProp, "Property (" + compName + ")", TScriptCompletionKind::Property});
                    }
                }
            }
        });

    // Wire TEReflectionRegistry classes (reflected properties are always public in True-ECS)
    TEReflectionRegistry::Get().GetAllClasses().ForEach(
        [&](const TEString &clsName, const TEClass &cls)
        {
            if (!addedLabels.Contains(clsName) && (contextWord.IsEmpty() || StartsWithIgnoreCase(clsName, contextWord)))
            {
                addedLabels.Add(clsName);
                results.Add({clsName, clsName, "Reflected Engine Class", TScriptCompletionKind::Type});
            }

            bool clsDot =
                (linePrefix.Find(clsName + ".") != TEString::npos || StartsWithIgnoreCase(contextWord, clsName + "."));
            if (clsDot)
            {
                for (const auto &prop : cls.GetProperties())
                {
                    TEString fullProp = clsName + "." + prop.GetName();
                    if (!addedLabels.Contains(fullProp) &&
                        (contextWord.IsEmpty() || StartsWithIgnoreCase(fullProp, contextWord) ||
                         StartsWithIgnoreCase(prop.GetName(), contextWord)))
                    {
                        addedLabels.Add(fullProp);
                        TEString detail =
                            prop.GetTooltip().IsEmpty() ? ("Property (" + clsName + ")") : prop.GetTooltip();
                        results.Add({fullProp, fullProp, detail, TScriptCompletionKind::Property});
                    }
                }
            }
        });

    // Decentralized completion sources registered by owning engine modules & plugins
    {
        auto &sources = GetExternalCompletionSources();
        sources.ForEach(
            [&](const TEString &, const CompletionSourceFn &fn)
            {
                if (!fn)
                    return;
                TEArray<TScriptCompletionItem> ext;
                fn(contextWord, linePrefix, scriptSource, ext);
                for (const auto &item : ext)
                {
                    if (item.Label.IsEmpty() || addedLabels.Contains(item.Label))
                        continue;
                    if (contextWord.IsEmpty() || StartsWithIgnoreCase(item.Label, contextWord) ||
                        StartsWithIgnoreCase(item.InsertText, contextWord))
                    {
                        addedLabels.Add(item.Label);
                        results.Add(item);
                    }
                }
            });
    }

    for (const auto &item : all)
    {
        if (addedLabels.Contains(item.Label))
            continue;
        if (contextWord.IsEmpty())
        {
            results.Add(item);
            continue;
        }

        if (StartsWithIgnoreCase(item.Label, contextWord) || StartsWithIgnoreCase(item.InsertText, contextWord))
        {
            results.Add(item);
        }
        else if (isSceneDot && item.Label.Find("Scene.") != TEString::npos)
        {
            results.Add(item);
        }
        else if (isMathDot && item.Label.Find("Math.") != TEString::npos)
        {
            results.Add(item);
        }
        else if (isTransformDot && item.Label.Find("transform.") != TEString::npos)
        {
            results.Add(item);
        }
    }

    if (!contextWord.IsEmpty())
    {
        TEArray<TScriptCompletionItem> exactOrPrefix;
        TEArray<TScriptCompletionItem> rest;
        for (const auto &r : results)
        {
            if (r.Label.Equals(contextWord, ESearchCase::IgnoreCase))
            {
                exactOrPrefix.Insert(0, r);
            }
            else if (StartsWithIgnoreCase(r.Label, contextWord))
            {
                exactOrPrefix.Add(r);
            }
            else
            {
                rest.Add(r);
            }
        }
        results = exactOrPrefix;
        for (const auto &r : rest)
        {
            results.Add(r);
        }
    }

    return results;
}

TEArray<CodeCompletionItem> TScriptAutoComplete::GetCodeCompletions(const TEString &contextWord,
                                                                    const TEString &linePrefix,
                                                                    const TEString &scriptSource)
{
    TEArray<TScriptCompletionItem> raw = GetCompletions(contextWord, linePrefix, scriptSource);
    TEArray<CodeCompletionItem> out;
    out.Reserve(raw.Num());
    for (const auto &r : raw)
    {
        CodeCompletionItem item;
        item.Label = r.Label;
        item.InsertText = r.InsertText;
        item.Detail = r.Detail;
        switch (r.Kind)
        {
        case TScriptCompletionKind::Keyword:
            item.Kind = ECodeCompletionKind::Keyword;
            break;
        case TScriptCompletionKind::Type:
            item.Kind = ECodeCompletionKind::Type;
            break;
        case TScriptCompletionKind::Hook:
            item.Kind = ECodeCompletionKind::Hook;
            break;
        case TScriptCompletionKind::Function:
            item.Kind = ECodeCompletionKind::Function;
            break;
        case TScriptCompletionKind::Property:
            item.Kind = ECodeCompletionKind::Property;
            break;
        case TScriptCompletionKind::Global:
            item.Kind = ECodeCompletionKind::Global;
            break;
        case TScriptCompletionKind::Snippet:
            item.Kind = ECodeCompletionKind::Snippet;
            break;
        }
        out.Add(item);
    }
    return out;
}

TEArray<CodeDiagnostic> TScriptAutoComplete::ValidateTScript(const TEString &source, bool allowClassDecl,
                                                             bool allowTopLevelVar)
{
    TEArray<CodeDiagnostic> diagnostics;
    if (source.IsEmpty())
        return diagnostics;

    TScriptParseOptions opts;
    opts.AllowClassDecl = allowClassDecl;
    opts.AllowTopLevelVar = allowTopLevelVar;

    TScriptDiagnostic d;
    if (!TScriptParser::ValidateSource(source, &d, nullptr, opts))
    {
        CodeDiagnostic diag;
        diag.Line = d.line > 0 ? d.line : 1;
        diag.Column = d.column > 0 ? d.column : 1;
        diag.Length = d.length > 0 ? d.length : 1;
        diag.Message = d.message;
        diag.Suggestion = d.suggestion;
        diag.IsWarning = false;
        diagnostics.Add(diag);
    }

    return diagnostics;
}

void TScriptAutoComplete::RegisterWithUICodeEdit()
{
    UICodeEdit::RegisterDefaultSyntaxHighlighter(ECodeLanguage::TScript,
                                                 [](const TEString &lineText) -> TEArray<CodeHighlightToken>
                                                 { return TScriptSyntaxHighlighter::HighlightLine(lineText); });

    UICodeEdit::RegisterDefaultCompletionProvider(
        ECodeLanguage::TScript,
        [](const TEString &prefix, const TEString &linePrefix,
           const TEString &fullSource) -> TEArray<CodeCompletionItem>
        { return TScriptAutoComplete::GetCodeCompletions(prefix, linePrefix, fullSource); });
}

struct TScriptUICodeEditAutoRegistrar
{
    TScriptUICodeEditAutoRegistrar() { TScriptAutoComplete::RegisterWithUICodeEdit(); }
};
static TScriptUICodeEditAutoRegistrar s_TScriptUICodeEditAutoRegistrar;
