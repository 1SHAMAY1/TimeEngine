#pragma once

#include "Core.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Widgets/UICodeEdit.hpp"

struct TE_API DSLBlock
{
    TEString Keyword;
    TEString Label;
    TEString Name;
    int Line = 1;
    TEMap<TEString, TEString> Properties;
    TEArray<DSLBlock> Children;
};

class TE_API DualViewDSLParser
{
public:
    static bool ParseDSL(const TEString &script, DSLBlock &outRoot, TEString &outError);

    static bool ParseFloatArray(const TEString &value, TEArray<float> &outValues);
    static TEString Unquote(const TEString &value);

    static TEArray<CodeHighlightToken> HighlightLine(const TEString &lineText);
    static void RegisterWithUICodeEdit();
};
