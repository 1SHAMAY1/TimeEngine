#pragma once

#include "Core.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "Widgets/UICodeEdit.hpp"

enum class TScriptCompletionKind
{
    Keyword,
    Type,
    Hook,
    Function,
    Property,
    Global,
    Snippet
};

struct TScriptCompletionItem
{
    TEString Label;
    TEString InsertText;
    TEString Detail;
    TScriptCompletionKind Kind = TScriptCompletionKind::Keyword;
};

class TE_API TScriptAutoComplete
{
public:
    using CompletionSourceFn = TEFunction<void(const TEString &contextWord, const TEString &linePrefix,
                                               const TEString &scriptSource, TEArray<TScriptCompletionItem> &outItems)>;

    static void RegisterCompletionSourceFn(const TEString &sourceId, CompletionSourceFn fn);
    static void UnregisterCompletionSourceFn(const TEString &sourceId);

    static TEArray<TScriptCompletionItem> GetCompletions(const TEString &contextWord, const TEString &linePrefix,
                                                         const TEString &scriptSource = "");
    static TEArray<CodeCompletionItem> GetCodeCompletions(const TEString &contextWord, const TEString &linePrefix,
                                                          const TEString &scriptSource = "");
    static TEArray<CodeDiagnostic> ValidateTScript(const TEString &source, bool allowClassDecl = true,
                                                   bool allowTopLevelVar = true);
    static void RegisterWithUICodeEdit();
    static const TEArray<TScriptCompletionItem> &GetAllBuiltins();
};
