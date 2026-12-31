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
    if (ok && ASTValid && m_SharedAST &&
        (!m_SharedAST->classes.IsEmpty() || !m_SharedAST->structs.IsEmpty() || !m_SharedAST->enums.IsEmpty()))
    {
        TEString genPath = GetGeneratedHeaderPath();
        if (!genPath.IsEmpty())
            TScriptHeaderGen::GenerateForProgram(*m_SharedAST, genPath);
    }
    return ok;
}

TEString TScriptAsset::StripEditorSections(const TEString &sourceText)
{
    TEString clean = sourceText;
    const int32 scriptSep = clean.Find("---TSCRIPT---");
    if (scriptSep != -1)
    {
        int32 bodyStart = scriptSep + 13;
        if (bodyStart < static_cast<int32>(clean.Length()) && clean[bodyStart] == '\r')
            ++bodyStart;
        if (bodyStart < static_cast<int32>(clean.Length()) && clean[bodyStart] == '\n')
            ++bodyStart;
        clean = clean.Substr(static_cast<size_t>(bodyStart));
    }

    int32 cutIdx = -1;
    const int32 varsSep = clean.Find("---VARIABLES---");
    if (varsSep != -1)
        cutIdx = varsSep;
    const int32 layoutSep = clean.Find("---GRAPH_LAYOUT---");
    if (layoutSep != -1 && (cutIdx == -1 || layoutSep < cutIdx))
        cutIdx = layoutSep;
    if (cutIdx != -1)
        clean = clean.Left(static_cast<size_t>(cutIdx));
    return clean.Trim();
}

void TScriptAsset::ParseVariablesSection(const TEString &sourceText, TEMap<TEString, TScriptValue> &outVars)
{
    outVars.Empty();
    const int32 varsSep = sourceText.Find("---VARIABLES---");
    if (varsSep == -1)
        return;

    TEString section = sourceText.Mid(static_cast<size_t>(varsSep + 15));
    const int32 nextSep = section.Find("---");
    if (nextSep != -1)
        section = section.Left(static_cast<size_t>(nextSep));

    const auto lines = section.Split('\n');
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (!line.StartsWith("Var: "))
            continue;
        const auto parts = line.Substr(5).Trim().Split('|');
        if (parts.Num() < 2)
            continue;
        const TEString name = parts[0].Trim();
        const TEString typeName = parts[1].Trim().ToLower();
        const TEString valStr = parts.Num() >= 3 ? parts[2].Trim() : TEString();
        if (name.IsEmpty())
            continue;

        if (typeName == "bool")
            outVars.Add(name, TScriptValue::Bool(valStr == "true" || valStr == "1"));
        else if (typeName == "int" || typeName == "int32" || typeName == "int64" || typeName == "float" ||
                 typeName == "float32" || typeName == "double" || typeName == "number")
            outVars.Add(name, TScriptValue::Number(valStr.ToDouble()));
        else if (typeName == "string" || typeName == "testring")
            outVars.Add(name, TScriptValue::String(valStr));
        else if (typeName == "vec2" || typeName == "tevector2")
        {
            const auto nums = valStr.Split(',');
            if (nums.Num() >= 2)
                outVars.Add(name, TScriptValue::Vec2(TEVector2(nums[0].Trim().ToFloat(), nums[1].Trim().ToFloat())));
        }
        else if (typeName == "vec3" || typeName == "tevector")
        {
            const auto nums = valStr.Split(',');
            if (nums.Num() >= 3)
                outVars.Add(name, TScriptValue::Vec3(TEVector(nums[0].Trim().ToFloat(), nums[1].Trim().ToFloat(),
                                                              nums[2].Trim().ToFloat())));
        }
        else if (typeName == "vec4" || typeName == "tevector4" || typeName == "color" || typeName == "tecolor")
        {
            const auto nums = valStr.Split(',');
            if (nums.Num() >= 4)
            {
                TEVector4 v4(nums[0].Trim().ToFloat(), nums[1].Trim().ToFloat(), nums[2].Trim().ToFloat(),
                             nums[3].Trim().ToFloat());
                outVars.Add(name, (typeName == "color" || typeName == "tecolor") ? TScriptValue::Color(v4)
                                                                                 : TScriptValue::Vec4(v4));
            }
        }
        else
        {
            outVars.Add(name, TScriptValue::Number(valStr.ToDouble()));
        }
    }
}

void TScriptAsset::Recompile()
{
    ASTValid = false;
    CompileError = "";
    CompileSuggestion = "";
    ErrorLine = 0;
    ErrorColumn = 0;

    ParseVariablesSection(SourceText, DefaultVariables);
    const TEString scriptBody = StripEditorSections(SourceText);

    m_SharedAST.Reset();
    TScriptDiagnostic diag;
    auto parsed = CreateRef<TScriptProgram>();
    if (!TScriptParser::ValidateSource(scriptBody, &diag, parsed.get()))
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
        if (!parsed->classes.IsEmpty() || !parsed->structs.IsEmpty() || !parsed->enums.IsEmpty())
            TScriptReflectionSync::RegisterProgram(*parsed, m_SourcePath);
        m_SharedAST = TEMove(parsed);
    }
}

static AssetTypeDescriptor MakeTScriptAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "TScript";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<TScriptAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/TScriptIcon.png";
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
