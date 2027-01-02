#include "PreRequisites.h"
#include "TScriptParser.hpp"

TScriptParser::TScriptParser(TEArray<TScriptToken> tokens, TScriptParseOptions options)
    : m_Tokens(TEMove(tokens)), m_Options(options)
{
}

const TScriptToken &TScriptParser::Peek() const
{
    if (m_Current >= m_Tokens.size())
        return m_Tokens.back();
    return m_Tokens[m_Current];
}

const TScriptToken &TScriptParser::Previous() const
{
    if (m_Current == 0)
        return m_Tokens[0];
    return m_Tokens[m_Current - 1];
}

bool TScriptParser::IsAtEnd() const { return Peek().type == TScriptTokenType::EndOfFile; }

TScriptToken TScriptParser::Advance()
{
    if (!IsAtEnd())
        m_Current++;
    return Previous();
}

bool TScriptParser::Check(TScriptTokenType type) const
{
    if (IsAtEnd())
        return false;
    return Peek().type == type;
}

bool TScriptParser::Match(TScriptTokenType type)
{
    if (Check(type))
    {
        Advance();
        return true;
    }
    return false;
}

bool TScriptParser::MatchAny(std::initializer_list<TScriptTokenType> types)
{
    for (auto t : types)
    {
        if (Check(t))
        {
            Advance();
            return true;
        }
    }
    return false;
}

void TScriptParser::SetError(const TEString &message, const TEString &suggestion)
{
    if (HasError())
        return;

    const auto &tok = Peek();
    m_Diagnostic.line = tok.line;
    m_Diagnostic.column = tok.column;
    m_Diagnostic.length = (int)tok.lexeme.length();
    if (m_Diagnostic.length <= 0)
        m_Diagnostic.length = 1;
    m_Diagnostic.message = message;
    m_Diagnostic.suggestion = suggestion;

    TEString fullMsg = "Line " + TEString::FromInt(tok.line) + ":" + TEString::FromInt(tok.column) + ": " + message;
    if (!tok.lexeme.empty())
        fullMsg += " (got '" + tok.lexeme + "')";
    if (!suggestion.empty())
        fullMsg += " [Suggestion: " + suggestion + "]";
    m_Error = fullMsg;
}

TScriptToken TScriptParser::Consume(TScriptTokenType type, const TEString &message, const TEString &suggestion)
{
    if (Check(type))
        return Advance();

    TEString sug = suggestion;
    if (sug.empty())
    {
        if (type == TScriptTokenType::RParen)
            sug = "Add closing parenthesis ')'";
        else if (type == TScriptTokenType::RBrace)
            sug = "Add closing brace '}' to close block";
        else if (type == TScriptTokenType::LBrace)
            sug = "Add opening brace '{' to start block";
        else if (type == TScriptTokenType::Identifier)
            sug = "Provide a valid identifier";
        else if (type == TScriptTokenType::Colon)
            sug = "Add colon ':'";
        else if (type == TScriptTokenType::Semicolon)
            sug = "Add semicolon ';'";
    }

    SetError(message, sug);
    return Peek();
}

void TScriptParser::SkipNewlinesAndSemicolons()
{
    while (Match(TScriptTokenType::Newline) || Match(TScriptTokenType::Semicolon))
    {
    }
}

TScriptProgram TScriptParser::ParseProgram()
{
    TScriptProgram program;
    SkipNewlinesAndSemicolons();

    while (!IsAtEnd() && !HasError())
    {
        if (Check(TScriptTokenType::ClassKw))
        {
            if (!m_Options.AllowClassDecl)
            {
                SetError("Class declarations are not allowed in this asset script",
                         "Use the Parent Class Picker in the toolbar instead of writing 'class ... : ...'");
                break;
            }
            ParseClassDecl(program);
        }
        else if (Check(TScriptTokenType::Identifier) && Peek().lexeme == "struct")
        {
            ParseStructDecl(program);
        }
        else if (Check(TScriptTokenType::Identifier) && Peek().lexeme == "bitmask" && m_Current + 1 < m_Tokens.Num() &&
                 m_Tokens[m_Current + 1].type == TScriptTokenType::Identifier &&
                 m_Tokens[m_Current + 1].lexeme == "enum")
        {
            Advance(); // 'bitmask'
            ParseEnumDecl(program, true);
        }
        else if (Check(TScriptTokenType::Identifier) && Peek().lexeme == "enum")
        {
            ParseEnumDecl(program, false);
        }
        else if (Check(TScriptTokenType::Hash))
        {
            TEFunctionSpec spec;
            bool explicitRel = false;
            if (!ParseFunctionSpecAttribute(spec, explicitRel))
                break;
            SkipNewlinesAndSemicolons();
            bool isStatic = Match(TScriptTokenType::StaticKw);
            TEString retType;
            if ((Check(TScriptTokenType::Identifier) || Check(TScriptTokenType::FloatKw) ||
                 Check(TScriptTokenType::IntKw) || Check(TScriptTokenType::StringKw) ||
                 Check(TScriptTokenType::BoolKw) || Check(TScriptTokenType::Vec2Kw) || Check(TScriptTokenType::Var)) &&
                m_Current + 2 < m_Tokens.size() && m_Tokens[m_Current + 1].type == TScriptTokenType::Identifier &&
                m_Tokens[m_Current + 2].type == TScriptTokenType::LParen)
            {
                retType = Advance().lexeme;
            }
            StmtNode fn = ParseEventFunc(retType);
            if (fn && fn->type == ASTNodeType::EventFunc)
            {
                auto evt = StaticCastRef<EventFuncNode>(fn);
                evt->isStatic = isStatic;
                evt->spec = spec;
                TEMemberModifiers mods(TEAccessLevel::Public, isStatic);
                TEString err;
                if (explicitRel && !spec.Net.HasCallWire())
                    SetError(
                        "syntax error: Reliable/Unreliable requires an RPC Call Wire (Server, Client, or Multicast)");
                else if (!TEValidateFunctionSpec(spec, mods, &err))
                    SetError("syntax error: " + err);
                program.topLevel.push_back(fn);
            }
        }
        else if (Check(TScriptTokenType::StaticKw))
        {
            Advance(); // 'static'
            if ((Check(TScriptTokenType::Identifier) || Check(TScriptTokenType::FloatKw) ||
                 Check(TScriptTokenType::IntKw) || Check(TScriptTokenType::StringKw) ||
                 Check(TScriptTokenType::BoolKw) || Check(TScriptTokenType::Vec2Kw) || Check(TScriptTokenType::Var)) &&
                m_Current + 2 < m_Tokens.size() && m_Tokens[m_Current + 1].type == TScriptTokenType::Identifier &&
                m_Tokens[m_Current + 2].type == TScriptTokenType::LParen)
            {
                TEString retType = Advance().lexeme;
                StmtNode fn = ParseEventFunc(retType);
                if (fn && fn->type == ASTNodeType::EventFunc)
                {
                    StaticCastRef<EventFuncNode>(fn)->isStatic = true;
                    program.topLevel.push_back(fn);
                }
            }
            else if (Check(TScriptTokenType::Identifier) && m_Current + 1 < m_Tokens.size() &&
                     m_Tokens[m_Current + 1].type == TScriptTokenType::LParen)
            {
                StmtNode fn = ParseEventFunc();
                if (fn && fn->type == ASTNodeType::EventFunc)
                {
                    StaticCastRef<EventFuncNode>(fn)->isStatic = true;
                    program.topLevel.push_back(fn);
                }
            }
            else
            {
                StmtNode varStmt = ParseVarDecl();
                if (varStmt && varStmt->type == ASTNodeType::VarDecl)
                {
                    StaticCastRef<VarDeclNode>(varStmt)->isStatic = true;
                    program.topLevel.push_back(varStmt);
                }
            }
        }
        else if (Check(TScriptTokenType::Identifier) && (Peek().lexeme == "private" || Peek().lexeme == "protected") &&
                 m_Current + 1 < m_Tokens.size() && m_Tokens[m_Current + 1].type == TScriptTokenType::Colon)
        {
            SetError("Access modifiers 'private:' and 'protected:' are not allowed in True-ECS TScript",
                     "Reflected TScript members are public data; use function Local Variables for internal state");
            break;
        }
        else if (Check(TScriptTokenType::OnReady) || Check(TScriptTokenType::OnUpdate) ||
                 Check(TScriptTokenType::OnCollision) || Check(TScriptTokenType::OnInput) ||
                 Check(TScriptTokenType::OnTimer) || Check(TScriptTokenType::OnDestroy) ||
                 (Check(TScriptTokenType::Identifier) && Peek().lexeme.find("on_") == 0) ||
                 (Check(TScriptTokenType::Identifier) && m_Current + 1 < m_Tokens.size() &&
                  m_Tokens[m_Current + 1].type == TScriptTokenType::LParen))
        {
            StmtNode fn = ParseEventFunc();
            if (fn)
                program.topLevel.push_back(fn);
        }
        else if ((Check(TScriptTokenType::Identifier) || Check(TScriptTokenType::FloatKw) ||
                  Check(TScriptTokenType::IntKw) || Check(TScriptTokenType::StringKw) ||
                  Check(TScriptTokenType::BoolKw) || Check(TScriptTokenType::Vec2Kw) || Check(TScriptTokenType::Var)) &&
                 m_Current + 2 < m_Tokens.size() && m_Tokens[m_Current + 1].type == TScriptTokenType::Identifier &&
                 m_Tokens[m_Current + 2].type == TScriptTokenType::LParen)
        {
            TEString retType = Advance().lexeme;
            StmtNode fn = ParseEventFunc(retType);
            if (fn)
                program.topLevel.push_back(fn);
        }
        else if (!m_Options.AllowTopLevelVar && (Check(TScriptTokenType::Var) || Check(TScriptTokenType::FloatKw) ||
                                                 Check(TScriptTokenType::IntKw) || Check(TScriptTokenType::StringKw) ||
                                                 Check(TScriptTokenType::BoolKw) || Check(TScriptTokenType::Vec2Kw)))
        {
            SetError("Top-level variable declarations are disabled in this asset",
                     "Declare member variables in the Variable Container panel instead");
            break;
        }
        else
        {
            StmtNode stmt = ParseStatement();
            if (stmt)
                program.topLevel.push_back(stmt);
        }
        SkipNewlinesAndSemicolons();
    }
    return program;
}

void TScriptParser::ParseClassDecl(TScriptProgram &program)
{
    Consume(TScriptTokenType::ClassKw, "Expected 'class'");
    TScriptToken classNameToken = Consume(TScriptTokenType::Identifier, "Expected class name");

    TEArray<TEString> baseClasses;
    if (Match(TScriptTokenType::Colon))
    {
        do
        {
            TScriptToken baseToken = Consume(TScriptTokenType::Identifier, "Expected base class or interface name");
            baseClasses.push_back(baseToken.lexeme);
        } while (Match(TScriptTokenType::Comma));
    }

    auto classNode = CreateRef<ClassDeclNode>(classNameToken.lexeme, baseClasses);
    SkipNewlinesAndSemicolons();

    while (!IsAtEnd() && !Check(TScriptTokenType::ClassKw) &&
           !(Check(TScriptTokenType::Identifier) && (Peek().lexeme == "struct" || Peek().lexeme == "enum")) &&
           !HasError())
    {
        StmtNode member = ParseMemberDecl();
        if (member)
            classNode->members.push_back(member);
        SkipNewlinesAndSemicolons();
    }

    program.classes.push_back(classNode);
}

void TScriptParser::ParseStructDecl(TScriptProgram &program)
{
    Advance(); // 'struct'
    TScriptToken nameTok = Consume(TScriptTokenType::Identifier, "Expected struct name");
    TEString parentName;
    if (Match(TScriptTokenType::Colon))
    {
        TScriptToken baseTok = Consume(TScriptTokenType::Identifier, "Expected parent struct name");
        parentName = baseTok.lexeme;
    }

    auto stNode = CreateRef<StructDeclNode>(nameTok.lexeme, parentName);
    SkipNewlinesAndSemicolons();

    bool hasBraces = Match(TScriptTokenType::LBrace);
    SkipNewlinesAndSemicolons();

    while (!IsAtEnd() && !HasError())
    {
        if (hasBraces && Check(TScriptTokenType::RBrace))
        {
            Advance();
            break;
        }
        if (!hasBraces &&
            (Check(TScriptTokenType::ClassKw) ||
             (Check(TScriptTokenType::Identifier) && (Peek().lexeme == "struct" || Peek().lexeme == "enum"))))
        {
            break;
        }

        // Supports: "var name: Type" or "Type name"
        StructFieldDecl field;
        if (Check(TScriptTokenType::Identifier) && Peek().lexeme == "var")
        {
            Advance();
            TScriptToken fName = Consume(TScriptTokenType::Identifier, "Expected field name");
            field.name = fName.lexeme;
            if (Match(TScriptTokenType::Colon))
            {
                TScriptToken fType = Consume(TScriptTokenType::Identifier, "Expected field type");
                field.type = fType.lexeme;
                if (Match(TScriptTokenType::LBracket))
                {
                    Consume(TScriptTokenType::RBracket, "Expected ']' after array marker");
                    field.container = TEContainerKind::Array;
                }
            }
            else
            {
                field.type = "Float";
            }
        }
        else if (Check(TScriptTokenType::Identifier))
        {
            TScriptToken fType = Advance();
            field.type = fType.lexeme;
            if (Match(TScriptTokenType::LBracket))
            {
                Consume(TScriptTokenType::RBracket, "Expected ']' after array marker");
                field.container = TEContainerKind::Array;
            }
            TScriptToken fName = Consume(TScriptTokenType::Identifier, "Expected field name");
            field.name = fName.lexeme;
        }
        else
        {
            Advance();
            SkipNewlinesAndSemicolons();
            continue;
        }

        if (Match(TScriptTokenType::Assign))
        {
            if (!IsAtEnd() && !Check(TScriptTokenType::Newline) && !Check(TScriptTokenType::Semicolon) &&
                !Check(TScriptTokenType::RBrace))
            {
                field.defaultValue = Advance().lexeme;
            }
        }

        stNode->fields.Add(field);
        Match(TScriptTokenType::Comma);
        SkipNewlinesAndSemicolons();
    }

    program.structs.Add(stNode);
}

void TScriptParser::ParseEnumDecl(TScriptProgram &program, bool isBitmask)
{
    Advance(); // 'enum'
    TScriptToken nameTok = Consume(TScriptTokenType::Identifier, "Expected enum name");
    auto enNode = CreateRef<EnumDeclNode>(nameTok.lexeme);
    enNode->isBitmask = isBitmask;
    SkipNewlinesAndSemicolons();

    bool hasBraces = Match(TScriptTokenType::LBrace);
    SkipNewlinesAndSemicolons();

    int64_t nextVal = isBitmask ? 1 : 0;
    while (!IsAtEnd() && !HasError())
    {
        if (hasBraces && Check(TScriptTokenType::RBrace))
        {
            Advance();
            break;
        }
        if (!hasBraces && (Check(TScriptTokenType::ClassKw) ||
                           (Check(TScriptTokenType::Identifier) &&
                            (Peek().lexeme == "struct" || Peek().lexeme == "enum" || Peek().lexeme == "bitmask"))))
        {
            break;
        }

        if (Check(TScriptTokenType::Identifier))
        {
            TScriptToken eName = Advance();
            int64_t val = nextVal;
            if (Match(TScriptTokenType::Assign))
            {
                TScriptToken numTok = Advance();
                val = numTok.lexeme.ToInt64();
            }
            EnumEntryDecl entry;
            entry.name = eName.lexeme;
            entry.value = val;
            enNode->entries.Add(entry);
            nextVal = isBitmask ? ((val <= 0) ? 1 : (val << 1)) : (val + 1);
        }
        else
        {
            Advance();
        }
        Match(TScriptTokenType::Comma);
        SkipNewlinesAndSemicolons();
    }

    program.enums.Add(enNode);
}

bool TScriptParser::ParseFunctionSpecAttribute(TEFunctionSpec &outSpec, bool &outExplicitReliability)
{
    outExplicitReliability = false;
    Consume(TScriptTokenType::Hash, "Expected '#'");
    Consume(TScriptTokenType::LBracket, "Expected '[' after '#'");
    if (HasError())
        return false;

    uint32_t seenMask = 0;
    constexpr uint32_t kDisplayName = 1u << 0;
    constexpr uint32_t kTooltip = 1u << 1;
    constexpr uint32_t kCategory = 1u << 2;
    constexpr uint32_t kPure = 1u << 3;
    constexpr uint32_t kMultiOut = 1u << 4;
    constexpr uint32_t kAsync = 1u << 5;
    constexpr uint32_t kCallWire = 1u << 6;
    constexpr uint32_t kReliability = 1u << 7;
    constexpr uint32_t kAuthorityGuard = 1u << 8;

    while (!IsAtEnd() && !Check(TScriptTokenType::RBracket) && !HasError())
    {
        TScriptToken keyTok = Advance();
        const TEString &key = keyTok.lexeme;

        if (key == "Public" || key == "Protected" || key == "Private" || key == "Static" ||
            keyTok.type == TScriptTokenType::PublicKw || keyTok.type == TScriptTokenType::StaticKw)
        {
            SetError("syntax error: '" + key +
                     "' is inferred from TScript declaration syntax and cannot be specified in #[...]");
            return false;
        }

        if (key == "DisplayName" || key == "Tooltip" || key == "Category")
        {
            Consume(TScriptTokenType::Assign, "Expected '=' after '" + key + "'");
            TScriptToken valTok = Consume(TScriptTokenType::String, "Expected string literal for '" + key + "'");
            if (HasError())
                return false;
            if (key == "DisplayName")
            {
                if (seenMask & kDisplayName)
                {
                    SetError("syntax error: duplicate DisplayName specifier");
                    return false;
                }
                seenMask |= kDisplayName;
                outSpec.DisplayName = valTok.lexeme;
            }
            else if (key == "Tooltip")
            {
                if (seenMask & kTooltip)
                {
                    SetError("syntax error: duplicate Tooltip specifier");
                    return false;
                }
                seenMask |= kTooltip;
                outSpec.Tooltip = valTok.lexeme;
            }
            else
            {
                if (seenMask & kCategory)
                {
                    SetError("syntax error: duplicate Category specifier");
                    return false;
                }
                seenMask |= kCategory;
                outSpec.Category = valTok.lexeme;
            }
        }
        else if (key == "Pure")
        {
            if (seenMask & kPure)
            {
                SetError("syntax error: duplicate Pure specifier");
                return false;
            }
            seenMask |= kPure;
            outSpec.ExecFlags |= TEFuncExec_Pure;
        }
        else if (key == "MultiOut")
        {
            if (seenMask & kMultiOut)
            {
                SetError("syntax error: duplicate MultiOut specifier");
                return false;
            }
            seenMask |= kMultiOut;
            outSpec.ExecFlags |= TEFuncExec_MultiOut;
        }
        else if (key == "Async")
        {
            if (seenMask & kAsync)
            {
                SetError("syntax error: duplicate Async specifier");
                return false;
            }
            seenMask |= kAsync;
            outSpec.ExecFlags |= TEFuncExec_Async;
        }
        else if (key == "Server" || key == "Client" || key == "Multicast")
        {
            if (seenMask & kCallWire)
            {
                SetError("syntax error: conflicting or duplicate RPC Call Wire (Server / Client / Multicast)");
                return false;
            }
            seenMask |= kCallWire;
            if (key == "Server")
                outSpec.Net.SetCallWire(TEFunctionCallWire::Server);
            else if (key == "Client")
                outSpec.Net.SetCallWire(TEFunctionCallWire::Client);
            else
                outSpec.Net.SetCallWire(TEFunctionCallWire::Multicast);
        }
        else if (key == "Reliable" || key == "Unreliable")
        {
            if (seenMask & kReliability)
            {
                SetError("syntax error: conflicting or duplicate Reliability specifier (Reliable vs Unreliable)");
                return false;
            }
            seenMask |= kReliability;
            outExplicitReliability = true;
            outSpec.Net.SetReliability(key == "Unreliable" ? TENetReliability::Unreliable : TENetReliability::Reliable);
        }
        else if (key == "ServerOnly" || key == "LocalOnly")
        {
            if (seenMask & kAuthorityGuard)
            {
                SetError("syntax error: conflicting or duplicate Authority Guard (ServerOnly vs LocalOnly)");
                return false;
            }
            seenMask |= kAuthorityGuard;
            outSpec.Net.SetAuthorityGuard(key == "ServerOnly" ? TEFunctionAuthorityGuard::ServerOnly
                                                              : TEFunctionAuthorityGuard::LocalOnly);
        }
        else
        {
            SetError("syntax error: unknown function specifier '" + key + "' in #[...]");
            return false;
        }

        if (!Match(TScriptTokenType::Comma))
            break;
    }

    Consume(TScriptTokenType::RBracket, "Expected ']' to close function specifier attribute");
    return !HasError();
}

StmtNode TScriptParser::ParseMemberDecl()
{
    if (Match(TScriptTokenType::PublicKw))
    {
        Match(TScriptTokenType::Colon);
        return nullptr;
    }
    if (Check(TScriptTokenType::Identifier) && (Peek().lexeme == "private" || Peek().lexeme == "protected"))
    {
        SetError("Access modifiers 'private:' and 'protected:' are not allowed in True-ECS TScript",
                 "Reflected TScript members are public data; use function Local Variables for internal state");
        return nullptr;
    }

    bool hasFuncAttr = false;
    TEFunctionSpec funcSpec;
    bool explicitRel = false;
    if (Check(TScriptTokenType::Hash))
    {
        hasFuncAttr = true;
        if (!ParseFunctionSpecAttribute(funcSpec, explicitRel))
            return nullptr;
        SkipNewlinesAndSemicolons();
    }

    const bool isStatic = Match(TScriptTokenType::StaticKw);

    if (Check(TScriptTokenType::TEPropertyKw))
    {
        if (hasFuncAttr)
        {
            SetError("syntax error: #[...] attribute is only valid on functions; configure variable metadata in the "
                     "Variable Container");
            return nullptr;
        }
        StmtNode propStmt = ParsePropertyDecl();
        if (propStmt && propStmt->type == ASTNodeType::PropertyDecl)
            StaticCastRef<PropertyDeclNode>(propStmt)->isStatic = isStatic;
        return propStmt;
    }

    auto finishFunc = [&](StmtNode fn) -> StmtNode
    {
        if (fn && fn->type == ASTNodeType::EventFunc)
        {
            auto evt = StaticCastRef<EventFuncNode>(fn);
            evt->isStatic = isStatic;
            evt->spec = funcSpec;
            TEMemberModifiers mods = TEMemberModifiers::Public(isStatic);
            TEString err;
            if (explicitRel && !funcSpec.Net.HasCallWire())
                SetError("syntax error: Reliable/Unreliable requires an RPC Call Wire (Server, Client, or Multicast)");
            else if (!TEValidateFunctionSpec(funcSpec, mods, &err))
                SetError("syntax error: " + err);
        }
        return fn;
    };

    if (Check(TScriptTokenType::OnReady) || Check(TScriptTokenType::OnUpdate) || Check(TScriptTokenType::OnCollision) ||
        Check(TScriptTokenType::OnInput) || Check(TScriptTokenType::OnTimer) || Check(TScriptTokenType::OnDestroy) ||
        (Check(TScriptTokenType::Identifier) && Peek().lexeme.find("on_") == 0) ||
        (Check(TScriptTokenType::Identifier) && m_Current + 1 < m_Tokens.size() &&
         m_Tokens[m_Current + 1].type == TScriptTokenType::LParen))
    {
        return finishFunc(ParseEventFunc());
    }

    // Typed function/method declaration: e.g. void my_func() { ... } or float Check() { ... }
    if ((Check(TScriptTokenType::Identifier) || Check(TScriptTokenType::FloatKw) || Check(TScriptTokenType::IntKw) ||
         Check(TScriptTokenType::StringKw) || Check(TScriptTokenType::BoolKw) || Check(TScriptTokenType::Vec2Kw) ||
         Check(TScriptTokenType::Var)) &&
        m_Current + 2 < m_Tokens.size() && m_Tokens[m_Current + 1].type == TScriptTokenType::Identifier &&
        m_Tokens[m_Current + 2].type == TScriptTokenType::LParen)
    {
        TEString retType = Advance().lexeme;
        return finishFunc(ParseEventFunc(retType));
    }

    if (hasFuncAttr)
    {
        SetError("syntax error: #[...] function attribute must be placed directly above a function declaration");
        return nullptr;
    }

    if (Check(TScriptTokenType::Var) || Check(TScriptTokenType::FloatKw) || Check(TScriptTokenType::IntKw) ||
        Check(TScriptTokenType::StringKw) || Check(TScriptTokenType::BoolKw) || Check(TScriptTokenType::Vec2Kw))
    {
        if (!m_Options.AllowTopLevelVar)
        {
            SetError("Class-level variable declarations are disabled in this asset",
                     "Declare member variables in the Variable Container panel instead");
            return nullptr;
        }
        StmtNode varStmt = ParseVarDecl();
        if (varStmt && varStmt->type == ASTNodeType::VarDecl)
            StaticCastRef<VarDeclNode>(varStmt)->isStatic = isStatic;
        return varStmt;
    }

    // Typed member variable declaration: e.g. TEVector velocity = ...
    if (Check(TScriptTokenType::Identifier) && m_Current + 1 < m_Tokens.size() &&
        m_Tokens[m_Current + 1].type == TScriptTokenType::Identifier)
    {
        StmtNode varStmt = ParseVarDecl();
        if (varStmt && varStmt->type == ASTNodeType::VarDecl)
            StaticCastRef<VarDeclNode>(varStmt)->isStatic = isStatic;
        return varStmt;
    }

    SetError("Unexpected token in class body; expected property, variable, or method declaration",
             "Declare a variable (e.g. float speed = 5.0) or method (e.g. void my_func() { ... })");
    Advance();
    return nullptr;
}

StmtNode TScriptParser::ParsePropertyDecl()
{
    Consume(TScriptTokenType::TEPropertyKw, "Expected TE_PROPERTY");
    Consume(TScriptTokenType::LParen, "Expected '(' after TE_PROPERTY");

    TScriptToken typeTok = Advance();
    Consume(TScriptTokenType::Comma, "Expected ','");
    TScriptToken nameTok = Consume(TScriptTokenType::Identifier, "Expected property name");
    Consume(TScriptTokenType::Comma, "Expected ','");

    TScriptValue defVal = TScriptValue::Nil();
    if (Check(TScriptTokenType::Number))
    {
        defVal = TScriptValue::Number(Advance().lexeme.ToDouble());
    }
    else if (Check(TScriptTokenType::String))
    {
        defVal = TScriptValue::String(Advance().lexeme);
    }
    else if (Check(TScriptTokenType::True) || Check(TScriptTokenType::False))
    {
        defVal = TScriptValue::Bool(Advance().type == TScriptTokenType::True);
    }
    else if (Match(TScriptTokenType::Vec2Kw) || Match(TScriptTokenType::LBrace))
    {
        if (Previous().type == TScriptTokenType::Vec2Kw)
            Consume(TScriptTokenType::LBrace, "Expected '{'");
        double x = Consume(TScriptTokenType::Number, "Expected X value").lexeme.ToDouble();
        Consume(TScriptTokenType::Comma, "Expected ','");
        double y = Consume(TScriptTokenType::Number, "Expected Y value").lexeme.ToDouble();
        Consume(TScriptTokenType::RBrace, "Expected '}'");
        defVal = TScriptValue::Vec2(TEVector2{static_cast<float>(x), static_cast<float>(y)});
    }

    Consume(TScriptTokenType::RParen, "Expected ')'");
    return CreateRef<PropertyDeclNode>(typeTok.lexeme, nameTok.lexeme, defVal);
}

StmtNode TScriptParser::ParseVarDecl()
{
    TScriptToken typeTok = Advance(); // var, float, int, string, etc.
    TScriptToken nameTok = Consume(TScriptTokenType::Identifier, "Expected variable name");

    ExprNode init = nullptr;
    if (Match(TScriptTokenType::Assign))
    {
        init = ParseExpression();
    }

    return CreateRef<VarDeclNode>(typeTok.lexeme, nameTok.lexeme, init);
}

StmtNode TScriptParser::ParseEventFunc(TEString returnType)
{
    TScriptToken nameTok = Advance();
    TEArray<ScriptParam> params;

    Consume(TScriptTokenType::LParen, "Expected '(' after event name");
    if (!Check(TScriptTokenType::RParen))
    {
        do
        {
            TScriptToken firstTok = Advance();

            // Check if there is a second identifier (e.g. "float dt" or "InputActionBinding[] bindings")
            if (Check(TScriptTokenType::LBracket))
            {
                // Array type: Type[] name
                Match(TScriptTokenType::LBracket);
                Consume(TScriptTokenType::RBracket, "Expected ']'");
                TScriptToken paramNameTok = Consume(TScriptTokenType::Identifier, "Expected parameter name");
                params.push_back(ScriptParam{firstTok.lexeme + "[]", paramNameTok.lexeme});
            }
            else if (Check(TScriptTokenType::Identifier))
            {
                // Typed parameter: Type name
                TScriptToken paramNameTok = Advance();
                params.push_back(ScriptParam{firstTok.lexeme, paramNameTok.lexeme});
            }
            else
            {
                // Untyped parameter: name (default type is "var")
                params.push_back(ScriptParam{"var", firstTok.lexeme});
            }
        } while (Match(TScriptTokenType::Comma));
    }
    Consume(TScriptTokenType::RParen, "Expected ')'");

    TERef<BlockNode> body = ParseBlock();
    return CreateRef<EventFuncNode>(nameTok.lexeme, params, body, returnType);
}

TERef<BlockNode> TScriptParser::ParseBlock()
{
    if (m_ParseDepth >= kMaxParseDepth)
    {
        SetError("Block nesting depth exceeded", "Flatten deeply nested blocks or move logic into helper functions");
        return CreateRef<BlockNode>(TEArray<StmtNode>{});
    }
    struct ParseDepthGuard
    {
        int &D;
        explicit ParseDepthGuard(int &d) : D(d) { ++D; }
        ~ParseDepthGuard() { --D; }
    } depthGuard(m_ParseDepth);

    SkipNewlinesAndSemicolons();
    Consume(TScriptTokenType::LBrace, "Expected '{' to start block");
    SkipNewlinesAndSemicolons();

    TEArray<StmtNode> stmts;
    while (!Check(TScriptTokenType::RBrace) && !IsAtEnd() && !HasError())
    {
        StmtNode stmt = ParseStatement();
        if (stmt)
            stmts.push_back(stmt);
        SkipNewlinesAndSemicolons();
    }

    Consume(TScriptTokenType::RBrace, "Expected '}' to close block");
    return CreateRef<BlockNode>(stmts);
}

TERef<BlockNode> TScriptParser::ParseBlockOrStatement()
{
    SkipNewlinesAndSemicolons();
    if (Check(TScriptTokenType::LBrace))
    {
        return ParseBlock();
    }

    StmtNode stmt = ParseStatement();
    if (!stmt)
        return CreateRef<BlockNode>(TEArray<StmtNode>{});
    return CreateRef<BlockNode>(TEArray<StmtNode>{stmt});
}

StmtNode TScriptParser::ParseStatement()
{
    const int32_t startLine = Peek().line;
    StmtNode stmt;
    if (Check(TScriptTokenType::If))
        stmt = ParseIfStatement();
    else if (Check(TScriptTokenType::Switch))
        stmt = ParseSwitchStatement();
    else if (Check(TScriptTokenType::Break))
        stmt = ParseBreakStatement();
    else if (Check(TScriptTokenType::Parallel))
        stmt = ParseParallelStatement();
    else if (Check(TScriptTokenType::While))
        stmt = ParseWhileStatement();
    else if (Check(TScriptTokenType::For))
        stmt = ParseForStatement();
    else if (Check(TScriptTokenType::Return))
        stmt = ParseReturnStatement();
    else if (Check(TScriptTokenType::LBrace))
        stmt = ParseBlock();
    else if (Check(TScriptTokenType::Var) || Check(TScriptTokenType::FloatKw) || Check(TScriptTokenType::IntKw) ||
             Check(TScriptTokenType::StringKw) || Check(TScriptTokenType::BoolKw) || Check(TScriptTokenType::Vec2Kw))
    {
        stmt = ParseVarDecl();
    }
    else
    {
        stmt = ParseExpressionStatement();
    }

    if (stmt && stmt->line <= 0)
        stmt->line = startLine;
    return stmt;
}

StmtNode TScriptParser::ParseIfStatement()
{
    Consume(TScriptTokenType::If, "Expected 'if'");
    Consume(TScriptTokenType::LParen, "Expected '('", "Wrap condition in parentheses '(' and ')'");
    ExprNode condition = ParseExpression();
    Consume(TScriptTokenType::RParen, "Expected ')'", "Close condition parentheses ')'");

    TERef<BlockNode> thenBlock = ParseBlockOrStatement();
    TERef<BlockNode> elseBlock = nullptr;

    SkipNewlinesAndSemicolons();
    if (Match(TScriptTokenType::Else))
    {
        if (Check(TScriptTokenType::If))
        {
            auto nestedIf = ParseIfStatement();
            elseBlock = CreateRef<BlockNode>(TEArray<StmtNode>{nestedIf});
        }
        else
        {
            elseBlock = ParseBlockOrStatement();
        }
    }

    return CreateRef<IfNode>(condition, thenBlock, elseBlock);
}

static TEString MakeCaseLiteralKey(const ExprNode &expr)
{
    if (!expr)
        return "";
    if (expr->type == ASTNodeType::Literal)
    {
        auto lit = StaticCastRef<LiteralNode>(expr);
        switch (lit->value.type)
        {
        case EScriptValueType::Number:
            return "N:" + TEString::FromDouble(lit->value.numberVal);
        case EScriptValueType::String:
            return "S:" + lit->value.AsStringRef();
        case EScriptValueType::Bool:
            return lit->value.boolVal ? "B:1" : "B:0";
        case EScriptValueType::Nil:
            return "NIL";
        default:
            break;
        }
    }
    return "";
}

StmtNode TScriptParser::ParseSwitchStatement()
{
    Consume(TScriptTokenType::Switch, "Expected 'switch'");
    Consume(TScriptTokenType::LParen, "Expected '('", "Wrap switch expression in '(' and ')'");
    ExprNode expr = ParseExpression();
    Consume(TScriptTokenType::RParen, "Expected ')'", "Close switch expression ')'");
    SkipNewlinesAndSemicolons();
    Consume(TScriptTokenType::LBrace, "Expected '{' to start switch body");
    SkipNewlinesAndSemicolons();

    TEArray<SwitchCaseDecl> cases;
    TESet<TEString> seenLiterals;
    bool hasDefault = false;

    m_BreakableDepth++;
    while (!Check(TScriptTokenType::RBrace) && !IsAtEnd() && !HasError())
    {
        if (Check(TScriptTokenType::Case))
        {
            SwitchCaseDecl decl;
            // Support stacked case labels: case A: case B: { ... }
            while (Match(TScriptTokenType::Case) && !HasError())
            {
                ExprNode caseVal = ParseExpression();
                Consume(TScriptTokenType::Colon, "Expected ':' after case value", "Add ':' after the case expression");
                TEString key = MakeCaseLiteralKey(caseVal);
                if (!key.IsEmpty())
                {
                    if (seenLiterals.Contains(key))
                    {
                        SetError("Duplicate case value in switch statement", "Ensure each case label is unique");
                        break;
                    }
                    seenLiterals.Add(key);
                }
                decl.values.Add(caseVal);
                SkipNewlinesAndSemicolons();
            }

            if (HasError())
                break;

            TEArray<StmtNode> bodyStmts;
            while (!Check(TScriptTokenType::Case) && !Check(TScriptTokenType::Default) &&
                   !Check(TScriptTokenType::RBrace) && !IsAtEnd() && !HasError())
            {
                StmtNode stmt = ParseStatement();
                if (stmt)
                    bodyStmts.Add(stmt);
                SkipNewlinesAndSemicolons();
            }
            decl.body = CreateRef<BlockNode>(bodyStmts);
            cases.Add(decl);
        }
        else if (Match(TScriptTokenType::Default))
        {
            if (hasDefault)
            {
                SetError("Multiple 'default' labels in switch statement", "Keep only one 'default:' label per switch");
                break;
            }
            hasDefault = true;
            Consume(TScriptTokenType::Colon, "Expected ':' after 'default'", "Add ':' after 'default'");
            SkipNewlinesAndSemicolons();

            SwitchCaseDecl decl;
            decl.isDefault = true;
            TEArray<StmtNode> bodyStmts;
            while (!Check(TScriptTokenType::Case) && !Check(TScriptTokenType::Default) &&
                   !Check(TScriptTokenType::RBrace) && !IsAtEnd() && !HasError())
            {
                StmtNode stmt = ParseStatement();
                if (stmt)
                    bodyStmts.Add(stmt);
                SkipNewlinesAndSemicolons();
            }
            decl.body = CreateRef<BlockNode>(bodyStmts);
            cases.Add(decl);
        }
        else
        {
            SetError("Expected 'case' or 'default' inside switch block",
                     "Use 'case <value>:' or 'default:' inside switch { ... }");
            break;
        }
        SkipNewlinesAndSemicolons();
    }
    m_BreakableDepth--;

    Consume(TScriptTokenType::RBrace, "Expected '}' to close switch block");
    return CreateRef<SwitchNode>(expr, cases);
}

StmtNode TScriptParser::ParseBreakStatement()
{
    TScriptToken tok = Consume(TScriptTokenType::Break, "Expected 'break'");
    if (m_BreakableDepth <= 0)
    {
        m_Diagnostic.line = tok.line;
        m_Diagnostic.column = tok.column;
        m_Diagnostic.length = (int)tok.lexeme.Length() > 0 ? (int)tok.lexeme.Length() : 5;
        m_Diagnostic.message = "'break' is only valid inside a loop or switch statement";
        m_Diagnostic.suggestion = "Move 'break' inside while, for, or switch, or remove it";
        m_Error = "Line " + TEString::FromInt(tok.line) + ":" + TEString::FromInt(tok.column) + ": " +
                  m_Diagnostic.message + " [Suggestion: " + m_Diagnostic.suggestion + "]";
    }
    return CreateRef<BreakNode>();
}

StmtNode TScriptParser::ParseParallelStatement()
{
    Consume(TScriptTokenType::Parallel, "Expected 'parallel'");
    SkipNewlinesAndSemicolons();
    Consume(TScriptTokenType::LBrace, "Expected '{' to start parallel block");
    SkipNewlinesAndSemicolons();

    TEArray<TERef<BlockNode>> branches;
    while (!Check(TScriptTokenType::RBrace) && !IsAtEnd() && !HasError())
    {
        if (Match(TScriptTokenType::Branch))
        {
            SkipNewlinesAndSemicolons();
            TERef<BlockNode> body = ParseBlockOrStatement();
            if (body)
                branches.Add(body);
        }
        else if (Check(TScriptTokenType::LBrace))
        {
            TERef<BlockNode> body = ParseBlock();
            if (body)
                branches.Add(body);
        }
        else
        {
            SetError("Expected 'branch { ... }' or '{ ... }' inside parallel block",
                     "Wrap each concurrent task in 'branch { ... }'");
            break;
        }
        SkipNewlinesAndSemicolons();
    }

    Consume(TScriptTokenType::RBrace, "Expected '}' to close parallel block");
    return CreateRef<ParallelNode>(branches);
}

StmtNode TScriptParser::ParseWhileStatement()
{
    Consume(TScriptTokenType::While, "Expected 'while'");
    Consume(TScriptTokenType::LParen, "Expected '('", "Wrap loop condition in '(' and ')'");
    ExprNode condition = ParseExpression();
    Consume(TScriptTokenType::RParen, "Expected ')'", "Close loop condition ')'");

    m_BreakableDepth++;
    TERef<BlockNode> body = ParseBlockOrStatement();
    m_BreakableDepth--;
    return CreateRef<WhileNode>(condition, body);
}

StmtNode TScriptParser::ParseForStatement()
{
    Consume(TScriptTokenType::For, "Expected 'for'");
    Consume(TScriptTokenType::LParen, "Expected '('", "Wrap loop header in '(' and ')'");

    // Check for range-for: for (var item : collection)
    if ((Check(TScriptTokenType::Var) || Check(TScriptTokenType::FloatKw) || Check(TScriptTokenType::IntKw)) &&
        m_Current + 2 < m_Tokens.size() && m_Tokens[m_Current + 2].type == TScriptTokenType::Colon)
    {
        Advance(); // type
        TScriptToken varTok = Consume(TScriptTokenType::Identifier, "Expected variable name");
        Consume(TScriptTokenType::Colon, "Expected ':'");
        ExprNode coll = ParseExpression();
        Consume(TScriptTokenType::RParen, "Expected ')'");
        m_BreakableDepth++;
        TERef<BlockNode> body = ParseBlockOrStatement();
        m_BreakableDepth--;
        return CreateRef<ForRangeNode>(varTok.lexeme, coll, body);
    }

    // Classic C-style for: for (int i = 0; i < 10; i++)
    StmtNode init = nullptr;
    if (!Match(TScriptTokenType::Semicolon))
    {
        init = ParseStatement();
        Match(TScriptTokenType::Semicolon);
    }
    ExprNode cond = nullptr;
    if (!Check(TScriptTokenType::Semicolon))
    {
        cond = ParseExpression();
    }
    Consume(TScriptTokenType::Semicolon, "Expected ';'");
    StmtNode step = nullptr;
    if (!Check(TScriptTokenType::RParen))
    {
        step = ParseExpressionStatement();
    }
    Consume(TScriptTokenType::RParen, "Expected ')'");

    m_BreakableDepth++;
    TERef<BlockNode> body = ParseBlockOrStatement();
    m_BreakableDepth--;
    return CreateRef<ForCStyleNode>(init, cond, step, body);
}

StmtNode TScriptParser::ParseReturnStatement()
{
    Consume(TScriptTokenType::Return, "Expected 'return'");
    ExprNode val = nullptr;
    if (!Check(TScriptTokenType::Newline) && !Check(TScriptTokenType::Semicolon) && !Check(TScriptTokenType::RBrace))
    {
        val = ParseExpression();
    }
    return CreateRef<ReturnNode>(val);
}

StmtNode TScriptParser::ParseExpressionStatement()
{
    TScriptToken startTok = Peek();
    ExprNode expr = ParseExpression();
    if (expr && expr->type == ASTNodeType::Variable && !HasError())
    {
        auto varNode = StaticCastRef<VariableNode>(expr);
        m_Diagnostic.line = startTok.line;
        m_Diagnostic.column = startTok.column;
        m_Diagnostic.length = (int)startTok.lexeme.length() > 0 ? (int)startTok.lexeme.length() : 1;
        m_Diagnostic.message = "Unexpected standalone identifier '" + varNode->name + "'";
        m_Diagnostic.suggestion =
            "Did you mean a function call (e.g. " + varNode->name + "()), assignment, or variable declaration?";
        m_Error = "Line " + TEString::FromInt(startTok.line) + ":" + TEString::FromInt(startTok.column) + ": " +
                  m_Diagnostic.message + " [Suggestion: " + m_Diagnostic.suggestion + "]";
        return nullptr;
    }
    return expr;
}

ExprNode TScriptParser::ParseExpression()
{
    if (HasError())
        return CreateRef<LiteralNode>(TScriptValue::Nil());
    if (m_ParseDepth >= kMaxParseDepth)
    {
        SetError("Expression nesting depth exceeded", "Simplify deeply nested parentheses or expressions");
        return CreateRef<LiteralNode>(TScriptValue::Nil());
    }
    struct ParseDepthGuard
    {
        int &D;
        explicit ParseDepthGuard(int &d) : D(d) { ++D; }
        ~ParseDepthGuard() { --D; }
    } depthGuard(m_ParseDepth);
    return ParseAssignment();
}

ExprNode TScriptParser::ParseAssignment()
{
    ExprNode expr = ParseLogicOr();
    if (!expr)
        return CreateRef<LiteralNode>(TScriptValue::Nil());
    if (HasError())
        return expr;

    if (MatchAny({TScriptTokenType::Assign, TScriptTokenType::PlusEq, TScriptTokenType::MinusEq,
                  TScriptTokenType::StarEq, TScriptTokenType::SlashEq}))
    {
        TScriptToken opTok = Previous();
        ExprNode val = ParseAssignment();

        if (expr->type == ASTNodeType::Variable)
        {
            auto varNode = StaticCastRef<VariableNode>(expr);
            return CreateRef<AssignNode>(varNode->name, opTok.lexeme, val);
        }
        else if (expr->type == ASTNodeType::PropertyAccess)
        {
            auto propNode = StaticCastRef<PropertyAccessNode>(expr);
            return CreateRef<PropertySetNode>(propNode->object, propNode->field, opTok.lexeme, val);
        }
        m_Error = "Invalid assignment target.";
    }

    return expr;
}

ExprNode TScriptParser::ParseLogicOr()
{
    ExprNode expr = ParseLogicAnd();

    while (MatchAny({TScriptTokenType::PipePipe, TScriptTokenType::Or}))
    {
        TEString op = Previous().lexeme;
        ExprNode right = ParseLogicAnd();
        expr = CreateRef<BinaryOpNode>(op, expr, right);
    }
    return expr;
}

ExprNode TScriptParser::ParseLogicAnd()
{
    ExprNode expr = ParseEquality();

    while (MatchAny({TScriptTokenType::AndAnd, TScriptTokenType::And}))
    {
        TEString op = Previous().lexeme;
        ExprNode right = ParseEquality();
        expr = CreateRef<BinaryOpNode>(op, expr, right);
    }
    return expr;
}

ExprNode TScriptParser::ParseEquality()
{
    ExprNode expr = ParseComparison();

    while (MatchAny({TScriptTokenType::Eq, TScriptTokenType::Neq}))
    {
        TEString op = Previous().lexeme;
        ExprNode right = ParseComparison();
        expr = CreateRef<BinaryOpNode>(op, expr, right);
    }
    return expr;
}

ExprNode TScriptParser::ParseComparison()
{
    ExprNode expr = ParseTerm();

    while (MatchAny({TScriptTokenType::Lt, TScriptTokenType::Gt, TScriptTokenType::Leq, TScriptTokenType::Geq}))
    {
        TEString op = Previous().lexeme;
        ExprNode right = ParseTerm();
        expr = CreateRef<BinaryOpNode>(op, expr, right);
    }
    return expr;
}

ExprNode TScriptParser::ParseTerm()
{
    ExprNode expr = ParseFactor();

    while (MatchAny({TScriptTokenType::Plus, TScriptTokenType::Minus}))
    {
        TEString op = Previous().lexeme;
        ExprNode right = ParseFactor();
        expr = CreateRef<BinaryOpNode>(op, expr, right);
    }
    return expr;
}

ExprNode TScriptParser::ParseFactor()
{
    ExprNode expr = ParsePower();

    while (MatchAny({TScriptTokenType::Star, TScriptTokenType::Slash, TScriptTokenType::Percent}))
    {
        TEString op = Previous().lexeme;
        ExprNode right = ParsePower();
        expr = CreateRef<BinaryOpNode>(op, expr, right);
    }
    return expr;
}

ExprNode TScriptParser::ParsePower()
{
    ExprNode expr = ParseUnary();

    while (Match(TScriptTokenType::StarStar))
    {
        TEString op = Previous().lexeme;
        ExprNode right = ParseUnary();
        expr = CreateRef<BinaryOpNode>(op, expr, right);
    }
    return expr;
}

ExprNode TScriptParser::ParseUnary()
{
    if (MatchAny({TScriptTokenType::Bang, TScriptTokenType::Not, TScriptTokenType::Minus}))
    {
        TEString op = Previous().lexeme;
        ExprNode operand = ParseUnary();
        return CreateRef<UnaryOpNode>(op, operand);
    }
    return ParseCallOrAccess();
}

ExprNode TScriptParser::ParseCallOrAccess()
{
    ExprNode expr = ParsePrimary();

    while (true)
    {
        if (Match(TScriptTokenType::Dot))
        {
            TScriptToken nameTok = Consume(TScriptTokenType::Identifier, "Expected property or method name after '.'");
            if (Match(TScriptTokenType::LParen))
            {
                // Member method call: obj.method(arg1, arg2)
                TEArray<ExprNode> args;
                if (!Check(TScriptTokenType::RParen))
                {
                    do
                    {
                        args.push_back(ParseExpression());
                    } while (Match(TScriptTokenType::Comma));
                }
                Consume(TScriptTokenType::RParen, "Expected ')' after arguments");
                expr = CreateRef<CallNode>(nameTok.lexeme, args, expr);
            }
            else
            {
                expr = CreateRef<PropertyAccessNode>(expr, nameTok.lexeme);
            }
        }
        else if (Match(TScriptTokenType::LParen))
        {
            // Function call: func(arg1, arg2)
            if (expr->type == ASTNodeType::Variable)
            {
                TEString funcName = StaticCastRef<VariableNode>(expr)->name;
                TEArray<ExprNode> args;
                if (!Check(TScriptTokenType::RParen))
                {
                    do
                    {
                        args.push_back(ParseExpression());
                    } while (Match(TScriptTokenType::Comma));
                }
                Consume(TScriptTokenType::RParen, "Expected ')' after arguments");
                expr = CreateRef<CallNode>(funcName, args);
            }
            else
            {
                m_Error = "Invalid call expression target.";
                break;
            }
        }
        else
        {
            break;
        }
    }

    return expr;
}

ExprNode TScriptParser::ParsePrimary()
{
    if (Match(TScriptTokenType::Number))
    {
        return CreateRef<LiteralNode>(TScriptValue::Number(Previous().lexeme.ToDouble()));
    }
    if (Match(TScriptTokenType::String))
    {
        return CreateRef<LiteralNode>(TScriptValue::String(Previous().lexeme));
    }
    if (Match(TScriptTokenType::True))
    {
        return CreateRef<LiteralNode>(TScriptValue::Bool(true));
    }
    if (Match(TScriptTokenType::False))
    {
        return CreateRef<LiteralNode>(TScriptValue::Bool(false));
    }
    if (Match(TScriptTokenType::Nil))
    {
        return CreateRef<LiteralNode>(TScriptValue::Nil());
    }

    if (Match(TScriptTokenType::Identifier))
    {
        return CreateRef<VariableNode>(Previous().lexeme);
    }

    if (Match(TScriptTokenType::LParen))
    {
        ExprNode expr = ParseExpression();
        Consume(TScriptTokenType::RParen, "Expected ')' after expression");
        return expr;
    }

    if (HasError())
        return CreateRef<LiteralNode>(TScriptValue::Nil());
    m_Error = "Unexpected token '" + Peek().lexeme + "'";
    return CreateRef<LiteralNode>(TScriptValue::Nil());
}

bool TScriptParser::ValidateSource(const TEString &source, TScriptDiagnostic *outDiagnostic, TScriptProgram *outProgram,
                                   TScriptParseOptions options)
{
    TScriptLexer lexer(source);
    TEArray<TScriptToken> tokens = lexer.Tokenize();

    TScriptParser parser(TEMove(tokens), options);
    TScriptProgram program = parser.ParseProgram();
    if (outProgram)
    {
        *outProgram = TEMove(program);
    }

    if (parser.HasError())
    {
        if (outDiagnostic)
        {
            *outDiagnostic = parser.GetDiagnostic();
            if (outDiagnostic->message.IsEmpty())
            {
                outDiagnostic->message = parser.GetError();
            }
        }
        return false;
    }

    if (outDiagnostic)
    {
        *outDiagnostic = TScriptDiagnostic{};
    }
    return true;
}
