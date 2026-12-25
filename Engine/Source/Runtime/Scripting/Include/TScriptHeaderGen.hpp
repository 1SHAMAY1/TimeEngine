#pragma once

#include "TScriptAST.hpp"
#include "Reflection/TEReflection.hpp"

// Generates lightweight C++ wrapper headers (.generated.hpp) using pure TimeEngine types
// so C++ code gets compile-time types, safe casting, and IDE autocomplete for TScript and
// Editor-created classes, structs, and enums (solving the UE5 BP->C++ blind spot).
// Writes to disk ONLY when the content hash actually changed.
class TE_API TScriptHeaderGen
{
public:
    static bool GenerateForProgram(const TScriptProgram &program, const TEString &outputHeaderPath);
    static bool GenerateForEnum(const TEReflectedEnum &en, const TEString &outputHeaderPath);
    static bool GenerateForStruct(const TEStruct &st, const TEString &outputHeaderPath);
    static bool GenerateIndexHeader(const TEArray<TEString> &generatedHeaderNames, const TEString &indexHeaderPath);
    static bool GenerateForDirectory(const TEString &scriptsDir, const TEString &outputDir,
                                     TEArray<TEString> *outGeneratedHeaders = nullptr);

    static TEString MapTypeToCpp(const TEString &typeName, TEContainerKind container = TEContainerKind::Single);
    static uint64_t HashContent(const TEString &content);

private:
    static bool WriteIfChanged(const TEString &path, const TEString &content);
};
