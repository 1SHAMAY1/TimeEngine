#pragma once

#include "PreRequisites.h"
#include "TScriptAST.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "TScriptValue.hpp"

// Handle-backed TScript asset object (decoupled from OOP Asset base).
// Parsed AST lives in the payload object tracked in AssetWorld via AssetPayloadRef<TScriptAsset>.
TE_CLASS()
class TE_API TScriptAsset
{
public:
    GENERATED_BODY(TScriptAsset)

    TScriptAsset() = default;
    explicit TScriptAsset(TEString sourceText);

    TEString SourceText;
    TERef<const TScriptProgram> GetSharedAST() const { return m_SharedAST; }
    TEMap<TEString, TScriptValue> DefaultVariables;
    bool ASTValid = false;
    TEString CompileError;
    TScriptDiagnostic Diagnostic;
    TEString CompileSuggestion;
    int32 ErrorLine = 0;
    int32 ErrorColumn = 0;

    void Recompile();

    static void ParseVariablesSection(const TEString &sourceText, TEMap<TEString, TScriptValue> &outVars);
    static TEString StripEditorSections(const TEString &sourceText);

    bool LoadFromFile(const TEString &path);
    bool SaveToFile(const TEString &path);

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }
    const TEString &GetSourcePath() const { return m_SourcePath; }
    TEString GetGeneratedHeaderPath() const;

private:
    TERef<const TScriptProgram> m_SharedAST;
    TEString m_Name = "New Script";
    TEString m_SourcePath;
};
