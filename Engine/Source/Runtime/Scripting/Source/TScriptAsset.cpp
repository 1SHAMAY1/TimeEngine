#include "PreRequisites.h"
#include "TScriptAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "TScriptHeaderGen.hpp"
#include "TScriptReflectionSync.hpp"
#include "Utils/TEFileSystem.hpp"

TScriptAsset::TScriptAsset(TEString sourceText) : SourceText(TEMove(sourceText)) { Recompile(); }

TEString TScriptAsset::GetGeneratedHeaderPath() const
{
    if (m_SourcePath.IsEmpty())
        return "";
    TEString dir = m_SourcePath.GetParentPath();
    TEString stem = m_SourcePath.GetStem();
    return dir.IsEmpty() ? (stem + ".generated.hpp") : (dir / (stem + ".generated.hpp"));
}

bool TScriptAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;
    m_SourcePath = path;
    SourceText = TEFileSystem::ReadAllText(path);
    Recompile();
    return ASTValid;
}

bool TScriptAsset::SaveToFile(const TEString &path)
{
    m_SourcePath = path;
    bool ok = TEFileSystem::WriteAllText(path, SourceText);
    Recompile();
    if (ok && ASTValid && (!CachedAST.classes.IsEmpty() || !CachedAST.structs.IsEmpty() || !CachedAST.enums.IsEmpty()))
    {
        TEString genPath = GetGeneratedHeaderPath();
        if (!genPath.IsEmpty())
            TScriptHeaderGen::GenerateForProgram(CachedAST, genPath);
    }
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
        if (!CachedAST.classes.IsEmpty() || !CachedAST.structs.IsEmpty() || !CachedAST.enums.IsEmpty())
            TScriptReflectionSync::RegisterProgram(CachedAST, m_SourcePath);
    }
}

static AssetTypeDescriptor MakeTScriptAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "TScript";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<TScriptAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Scripting/TScriptIcon.png";
    desc.DefaultHoverDescription = "TimeEngine Script Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto script = CreateRef<TScriptAsset>();
        script->SetName(path.GetStem());
        if (!script->LoadFromFile(path))
            return false;
        w.SetPayloadRef<TScriptAsset>(h, script);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto script = w.GetPayloadRef<TScriptAsset>(h);
        return script && script->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcScript = w.GetPayloadRef<TScriptAsset>(src);
        if (!srcScript)
            return false;
        auto clone = CreateRef<TScriptAsset>(srcScript->SourceText);
        clone->SetName(srcScript->GetName());
        w.SetPayloadRef<TScriptAsset>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto script = CreateRef<TScriptAsset>();
        script->SetName(name.IsEmpty() ? "New Script" : name);
        w.SetPayloadRef<TScriptAsset>(h, script);
        return true;
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(TScript, MakeTScriptAssetDescriptor())
