#pragma once

#include "TScriptLexer.hpp"
#include "TScriptAST.hpp"

struct TScriptDiagnostic
{
    TEString message;
    TEString suggestion;
    int line = 1;
    int column = 1;
    int length = 1;
};

struct TScriptParseOptions
{
    bool AllowClassDecl = true;
    bool AllowTopLevelVar = true;
};

class TE_API TScriptParser
{
public:
    TScriptParser(TEArray<TScriptToken> tokens, TScriptParseOptions options = {});

    TScriptProgram ParseProgram();
    static bool ValidateSource(const TEString &source, TScriptDiagnostic *outDiagnostic = nullptr,
                               TScriptProgram *outProgram = nullptr, TScriptParseOptions options = {});
    bool HasError() const { return !m_Error.empty(); }
    const TEString &GetError() const { return m_Error; }
    const TScriptDiagnostic &GetDiagnostic() const { return m_Diagnostic; }
    const TEString &GetSuggestion() const { return m_Diagnostic.suggestion; }
    int GetErrorLine() const { return m_Diagnostic.line; }
    int GetErrorColumn() const { return m_Diagnostic.column; }

    void SetError(const TEString &message, const TEString &suggestion = "");

private:
    const TScriptToken &Peek() const;
    const TScriptToken &Previous() const;
    bool IsAtEnd() const;
    TScriptToken Advance();
    bool Check(TScriptTokenType type) const;
    bool Match(TScriptTokenType type);
    bool MatchAny(std::initializer_list<TScriptTokenType> types);
    TScriptToken Consume(TScriptTokenType type, const TEString &message, const TEString &suggestion = "");
    void SkipNewlinesAndSemicolons();

    void ParseClassDecl(TScriptProgram &program);
    void ParseStructDecl(TScriptProgram &program);
    void ParseEnumDecl(TScriptProgram &program, bool isBitmask = false);
    bool ParseFunctionSpecAttribute(TEFunctionSpec &outSpec, bool &outExplicitReliability);
    StmtNode ParseMemberDecl();
    StmtNode ParseVarDecl();
    StmtNode ParsePropertyDecl();
    StmtNode ParseEventFunc(TEString returnType = "");
    TERef<BlockNode> ParseBlock();
    TERef<BlockNode> ParseBlockOrStatement();

    StmtNode ParseStatement();
    StmtNode ParseIfStatement();
    StmtNode ParseSwitchStatement();
    StmtNode ParseBreakStatement();
    StmtNode ParseParallelStatement();
    StmtNode ParseWhileStatement();
    StmtNode ParseForStatement();
    StmtNode ParseReturnStatement();
    StmtNode ParseExpressionStatement();

    ExprNode ParseExpression();
    ExprNode ParseAssignment();
    ExprNode ParseLogicOr();
    ExprNode ParseLogicAnd();
    ExprNode ParseEquality();
    ExprNode ParseComparison();
    ExprNode ParseTerm();
    ExprNode ParseFactor();
    ExprNode ParsePower();
    ExprNode ParseUnary();
    ExprNode ParseCallOrAccess();
    ExprNode ParsePrimary();

    TEArray<TScriptToken> m_Tokens;
    TScriptParseOptions m_Options;
    size_t m_Current = 0;
    int m_BreakableDepth = 0;
    int m_ParseDepth = 0;
    static constexpr int kMaxParseDepth = 32;
    TEString m_Error;
    TScriptDiagnostic m_Diagnostic;
};
