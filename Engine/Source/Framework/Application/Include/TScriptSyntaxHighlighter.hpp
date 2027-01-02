#pragma once

#include "Core.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "TimeGUI.hpp"
#include "Widgets/UICodeEdit.hpp"

enum class TScriptSyntaxTokenType
{
    Default,
    ControlKeyword,
    DeclarationKeyword,
    BoolNilConstant,
    Type,
    FunctionCall,
    Hook,
    PropertyField,
    GlobalAPI,
    Macro,
    Number,
    String,
    Comment,
    Operator,
    Punctuation,
    Error
};

struct TScriptHighlightedToken
{
    TScriptSyntaxTokenType type = TScriptSyntaxTokenType::Default;
    TEString text;
    unsigned int color = 0xFFDCDCDC;
    int line = 1;
    int column = 1;
};

class TE_API TScriptSyntaxHighlighter
{
public:
    static TEArray<TScriptHighlightedToken> Highlight(const TEString &source);
    static TEArray<CodeHighlightToken> HighlightLine(const TEString &lineText);
    static unsigned int GetColorForTokenType(TScriptSyntaxTokenType type);
    static bool IsKeyword(const TEString &word);
    static bool IsType(const TEString &word);
    static bool IsHook(const TEString &word);
    static bool IsGlobalAPI(const TEString &word);
    static bool IsMacro(const TEString &word);
};
