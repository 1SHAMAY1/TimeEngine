#include "PreRequisites.h"
#include "TScriptAsset.hpp"
#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(TScriptAsset)

TScriptAsset::TScriptAsset(TEString sourceText) : SourceText(TEMove(sourceText)) { Recompile(); }

bool TScriptAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;
    SourceText = TEFileSystem::ReadAllText(path);
    Recompile();
    return ASTValid;
}

bool TScriptAsset::SaveToFile(const TEString &path)
{
    bool ok = TEFileSystem::WriteAllText(path, SourceText);
    Recompile();
    return ok;
}

void TScriptAsset::Recompile()
{
    ASTValid = false;
    CompileError = "";
    CompileSuggestion = "";
    ErrorLine = 0;
    ErrorColumn = 0;

    TScriptDiagnostic diag;
    if (!TScriptParser::ValidateSource(SourceText, &diag, &CachedAST))
    {
        Diagnostic = diag;
        CompileSuggestion = diag.suggestion;
        ErrorLine = diag.line;
        ErrorColumn = diag.column;
        CompileError =
            "Line " + TEString::FromInt(diag.line) + ":" + TEString::FromInt(diag.column) + ": " + diag.message;
        if (!diag.suggestion.IsEmpty())
        {
            CompileError += " [Suggestion: " + diag.suggestion + "]";
        }
        ASTValid = false;
    }
    else
    {
        ASTValid = true;
    }
}
